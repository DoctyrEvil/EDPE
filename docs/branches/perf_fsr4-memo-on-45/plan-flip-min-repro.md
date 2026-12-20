# Plan — flip-min-repro: minimal toxic delta from v0.9.1

**Ref:** builds derive from tags/commits in `DoctyrEvil/EDPE` worktree `swift-squid`; pinned shas:
`v0.9.1 = 4d341f1` (annotated tag object `4d341f1`, peel via `v0.9.1^{commit}`),
`fe83017` (flip core), `96d374c` (SFS recovery), HEAD diag = `7093cfb`.
Source citations verified via `git show <sha>:<path>` in that worktree (bounded extraction
to temp copies), not working tree.

## Problem

Bad-era builds (db72d53 era, flip ON) permanently lose flip after Cobra's borderless mode
churn: post-`SetFullscreenState` re-entry `ResizeBuffers` fails `0x887A0001`, EDPE's recovery
dies every cycle, flip is abandoned, reconstruction starves. Evidence:

- `hookbench-churn-results.md` arms 1–26 (mechanism CONFIRMED game-free; platform poison
  reproduces with EDPE absent — arms 12/23; recovery dead-end deterministic — arms 15/24).
- `flip-diff-catalog.md` — mechanism F-5.2+F-5.3, ingredient F-1.1; no open questions.
- Preserved bad-era logs (`fliprearm_edpe-pid5264.log`) — the live signature.

**Gap this plan closes:** causal proof on real builds, not bench patches — starting from the
last known-good tag `v0.9.1` and adding only the leading candidate commits, show the exact
delta that flips churn behavior from clean to poisoned-and-unrecoverable.

## Design principles

1. **Ladder, not matrix**: each build adds exactly one known commit (or none); behavior
   delta between adjacent rungs is attributable to that commit alone.
2. **Diagnostic env gates, opt-in**: any env gate added must leave behavior identical to
   its parent when unset; suppression is opt-in (`=1` enables the suppress), never a
   default-on inversion of upstream behavior.
3. **Offline gates only**: every rung proven with hookbench churn arms (n≥8, exit codes +
   log greps); the game is launched only by the user, only in step U1.
4. **Fail open on surprise**: if a rung contradicts the prediction (e.g. B1 already
   poisons), that IS the result — record it, stop escalating, report; do not re-cut the
   ladder mid-run without noting drift.
5. **No pushes, no upstream contact, no game-folder writes** without explicit user request.
6. **Bank as you climb**: each rung's build hash + arm results committed before the next
   rung starts (resumable).

## Existing inventory

At `v0.9.1` (`4d341f1`) — verified via `git ls-tree v0.9.1 src/`:
- `src/dxgi_observer.cpp`, `src/d3d11_proxy.{cpp,h}`, `src/dxgi_proxy.cpp/.def` exist.
- **No** `src/d3d11_flip_model.h`, **no** `src/max_frame_latency.{cpp,h}` (both created by
  `fe83017`). No flip upgrade, no SFS hook, no recovery, no needsResize.

At `fe83017` (direct child of v0.9.1 — verified: `git log v0.9.1..fe83017` = 1 commit):
- adds flip upgrade (`tryBuildD3d11FlipDesc` L38 / `tryBuildD3d11FlipDesc1` L86, tearing
  flag logic L75/L77 in `d3d11_flip_model.h`), creation rewrite, `observedResizeBuffers`
  sanitize, PLAT-03 (`max_frame_latency.cpp`), `PRES-01` active/skipped logging
  (`dxgi_observer.cpp` L192/L197); touches `dxgi_observer.cpp +210`,
  `d3d11_flip_model.h +247`, `max_frame_latency.cpp +323`, `config.h +15`,
  `d3d11_proxy.cpp/h`, `dxgi_proxy.cpp`, CMakeLists, ini, 2 tests.
- **verified absent at fe83017** (grep of `git show` copies): no `observedSetFullscreenState`
  hook, no `needsResizeAfterFullscreen`, no `tryRecoverFlipSwapChainAfterFullscreen` —
  B1 genuinely cannot produce the recovery-fail signature.

At `96d374c` (6 commits after fe83017):
- adds `observedSetFullscreenState` hook (L251, installed L883), `needsResizeAfterFullscreen`
  (L49; sole set-true site L269–273, guarded), `tryRecoverFlipSwapChainAfterFullscreen` (L190) - the confirmed
  dead-end; plus OM restore, census bypass; touches `dxgi_observer.cpp +239`,
  `d3d11_flip_model.h +11`, `context_census.cpp/h`, 1 test.

Tooling (harness + hb worktree `feat/hookbench-churn @ 45167c9`):
- churn flags exist: `--sfs-churn N --resize-churn N --borderless 1 --bitblt 1
  --keep-exclusive 1 --cobra-resize 1`; replay, presets, JSON output exist.
- **Missing:** `--cobra-desc 1` — create the chain EDPE actually upgrades (bitblt
  `DISCARD/1`, windowed, GDI_COMPATIBLE). Current bench chain is native FLIP_DISCARD/2 →
  creation rewrite never runs on it. This is the only new bench code needed.

Kill-switch that exists on branch `perf/fsr4-memo-on-45` (added at `9925593`, branch head
`7093cfb`; ladder builds do not derive from it): `EDPE_SFS_PRE_NOTIFY` only.
**Missing:** `EDPE_SUPPRESS_AUTO_RESIZE` (opt-in suppress of the needsResize trigger in B2x).

## Fix surface

Not a fix — a **reproduction ladder**. Mechanism per rung: boot-time swapchain creation
rewrite (B1) and post-SFS resize/recovery observer (B2). Surface files:
`src/d3d11_flip_model.h`, `src/dxgi_observer.cpp` (both via cherry-pick, not hand edits).

Build ladder:

| # | Build | Derivation | Prediction if two-mechanism story holds |
|---|---|---|---|
| B0 | v0.9.1 stock `4d341f1` | tag checkout | EDPE present, never resizes post-SFS → behavior matches system-dxgi control: survival dominated by the platform's `0x887A0022` re-entry refusal (banked 1/8, arms 25/26); churn deaths expected regardless of EDPE; `0x887A0001` recovery-fail count 0 (no code path exists) |
| B1 | v0.9.1 + `fe83017` | clean apply (direct child — verified) | upgrade active, **no SFS hook exists at this commit** (verified absent): no recovery spam possible; survival expected ≈ B0 (refusal-dominated). Any churn sensitivity vs B0 = finding, per principle 4 |
| B2 | v0.9.1 + `fe83017` + `96d374c` | cherry-pick `96d374c` onto b1; manual resolve expected (missing `FrameLimiter`/`LatencyManager` symbols at fe83017, findings F1); resolve per T4 rule | per-cycle signature: `post-SetFullscreenState ResizeBuffers failed (hr=0x887A0001)` in every cycle of each survivor run — **minimal toxic pair**. Permanent abandonment NOT claimed at this rung (Q4 contingency) |
| B2x | B2 + suppress-flag commit (see T5; `EDPE_SUPPRESS_AUTO_RESIZE=1` skips needsResize set) | one commit on B2 branch, default behavior identical to B2 | with env=1: back to B1 behavior = **fix candidate validated**, not a kill-switch-build claim |

Delta attribution note (principle 1): B2's delta vs B1 is the cherry-picked `96d374c` diff
only — the 5 intervening commits (`79aadd1`, `64a36e7`, `976e779`, `cd8d9b6`, `1e2822c`)
are deliberately NOT in B2. If the cherry-pick cannot apply without pulling LatencyManager
et al., T4 records that honestly and B2 is re-labeled "96d374c + minimal required context";
the claim then is `96d374c`-centric, not `96d374c`-alone.

Bench arms per rung: `hookbench --cobra-desc 1 --borderless 1 --sfs-churn 30 --frames 300
--warmup 10 --preset day --scene-mrt 1 --jitter 0`, n=8, same work dir
`%TEMP%\opencode\hb-churn`, pinned per-rung `dxgi.dll` hash recorded.
`--resize-churn` deliberately omitted: the mechanism's resize is EDPE-internal (the
recovery's own `ResizeBuffers`), not a bench-side call; banked EDPE-on arms 15/24 used
`--sfs-churn` alone. Survival noise rule (pre-declared): with n=8 per rung, differences of
≤2 survivors between adjacent rungs are recorded as noise, not signal; the decisive metric
is the recovery-fail grep, which is deterministic per survivor.

Endpoints already banked: system-dxgi survival 1/8 (arm 25/26 control), bitblt+churn clean
(arm 8a). New arms fill the EDPE-on rungs.

## Tasks

- T0 — branches + baseline: create `bisect/flip-min-repro-b0` (at `4d341f1`) and
  `bisect/flip-min-repro-b1` (at `fe83017`) in swift-squid (new worktrees or
  checkout-switch; builds isolated per branch dir); record `git rev-parse` of each.
  b2 is created in T4 from b1. Gate: two shas printed, `git status` clean.
- T1 — hookbench `--cobra-desc 1`: swapchain created as bitblt DISCARD/1 windowed +
  GDI_COMPATIBLE (Cobra-shaped); smoke: with stock HEAD dxgi.dll, EDPE log shows the upgrade
  firing on a chain that started DISCARD/1. Gate: bench exit 0 + log grep `PRES-01`
  (active-vs-skipped strings exist at fe83017 L192/L197; field format verified at build
  time, grep is on the `PRES-01 D3D11 Flip Model` prefix only) + a GetDesc evidence line
  from the bench itself (created desc = DISCARD/1/GDI, logged to stderr). Commit on
  `feat/hookbench-churn`.
- T2 — B0 build + arms: NMake Release build of `4d341f1`; dxgi.dll hash banked; 8 arms.
  Gate: exit codes + `0x887A0001` recovery-fail count 0; survival counts recorded.
- T3 — B1 build + arms: build branch `bisect/flip-min-repro-b1` (created in T0; no
  cherry-pick — direct child); 8 arms. Gate: upgrade active in log (`PRES-01` prefix),
  recovery-fail lines expected 0 (no recovery code exists).
- T4 — B2 build + arms: branch from b1, cherry-pick `96d374c`, resolve conflicts (record
  every hunk resolution in findings). Pre-declared resolve rule (findings F1/F3): the SFS
  hook's `FrameLimiter`/`LatencyManager` call sites are the only entangled lines — resolve
  by OMITTING those three call sites (the two calls + `s_resetPacingQpc`) and keeping everything else
  (needsResize, recovery, OM restore, census bypass); B2's claim stays `96d374c`-centric.
  Build; 8 arms. Gate: `post-SetFullscreenState ResizeBuffers failed (hr=0x887A0001)` ≥1
  per survivor run — reproduction on a v0.9.1-derived build.
- T5 — B2x: suppress-flag commit on b2 branch (env `EDPE_SUPPRESS_AUTO_RESIZE`, opt-in:
  unset/0 = identical to B2, `=1` skips the needsResize set); build; 8 arms with env=1.
  Gate: recovery-fail lines = 0 in all env=1 runs; unset-env spot run (n=2) reproduces
  B2's recorded profile — recovery-fail count per survivor and survival count within the
  noise rule above.
- V1 — results table: rung × survival × recovery-fail count × hashes, appended to
  `hookbench-churn-results.md` (arms 27+); verdict line: minimal toxic pair confirmed or
  surprise documented.

## Optional (user-gated)

- U1 — game session on B2x (user launches): flip ON, menu-churn session; gate = no
  `0x887A` PRES-01 lines, reconstruction commits advance after churn. Only with explicit
  user go + GOOD-snapshot restore procedure (F10 hazard).

## Open questions — measure, not guess

- Q1: B1 survival rate under `--cobra-desc` churn — unmeasured (the upgrade-path chain has
  never been churn-tested; all banked churn arms ran on the bench's native FLIP_DISCARD
  chain, which skips the creation rewrite).
- Q2: does `96d374c` cherry-pick onto b1 apply cleanly, and which hunks need manual
  resolve — ANSWERED pre-execution by code read (findings F1): NO. The SFS hook calls
  `FrameLimiter`/`LatencyManager`, absent at `fe83017`; B2 = "`96d374c` + minimal
  required context" per the contingency above. Per-hunk resolutions still recorded in T4.
- Q3: exact survival numbers per rung (n=8 gives coarse CI; state counts, not rates).
- Q4: whether B2 reproduces the *permanent* abandonment (bad-era log shows flip never
  re-arms for rest of session) within 300-frame bench runs — the abandonment may need
  longer runs; measure with one 1200-frame run per rung if 300 is ambiguous.
