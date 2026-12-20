# Plan — flip-exclusive-standdown (PRES-01 stand-down on exclusive fullscreen)

**Ref:** `origin/master@e8702e4` (upstream EDPE master; cited via `git show`, not working tree).
Branch folder: `docs/branches/perf_fsr4-memo-on-45/`. Plan source of truth for card `card-flip-exclusive-standdown.md`.

## Problem

EDPE PRES-01 upgrades Cobra's windowed bitblt swapchain to flip-model, then the game
enters exclusive fullscreen; every mode re-entry ends in EDPE-forced borderless ejection
(user-visible flicker) and permanent flip abandonment. Evidence (all banked, links relative to `%TEMP%\opencode\`):

- E1: `gb2-run.log` — live game, exclusive-FS setting: **7×** (attributed per-log; the
  suppress-run twin `gb2x-v2-run.log` shows **8×**) `PRES-01 post-SetFullscreenState
  ResizeBuffers failed (hr=0x887A0001); reverted to Borderless...`, 1:1 interleaved with
  `SetFullscreenState(fullscreen=0/1)` pairs. The revert is EDPE calling
  `SetFullscreenState(FALSE)` via the original vtable (flicker source; invisible to EDPE's
  own SFS log because it bypasses the hook). Ejection code:
  `src/dxgi_observer.cpp:231-241` (`origSetFs(..., FALSE, ...)` L233; revert log L238-241).
- E2: `gb2x-v2-run.log` — compiled-ON needsResize suppress still fails 8×: second entry
  point (Present → `DXGI_ERROR_INVALID_CALL` → recovery) also reaches the poisoned resize.
  Both doors must be closed; gating one is proven insufficient (live, this rig).
- E3: ladder `hookbench-churn-results.md` — B0/B1 clean, +96d374c reproduces (51×/survivor),
  suppress restores clean in bench ×8; verdict line present. Bench regime (windowed, never
  real exclusive) cannot exercise door #2 — `--keep-exclusive` exists but present-mode in
  true exclusive was never validated.
- E4: zero game-side `ResizeBuffers` ever observed on the tracked chain (all game logs);
  zero second `swapchain created` lines → Cobra never resizes/recreates the chain. Any
  "wait for the game to resize" recovery design is non-viable on Elite (world-2).
- E5: research doc `flip-exclusive-research.md` — MS docs D1–D3 (resize after SFS is
  mandatory for flip chains; flip-in-exclusive legal only when created that way);
  third-party signatures E1–E5 (winit #3124 AMD flip insistence; MS Q&A alt+enter
  Present-INVALID_CALL = door #2 shape; UE5/DLSS-G injected-resize INVALID_CALL with
  AllowTearing; SharpDX ref-leak class).

Symptoms: (S1) mid-play forced borderless transition per alt-tab/menu re-entry;
(S2) doomed resize attempts every cycle (log spam + driver churn); (S3) flip abandoned
for the session in exclusive play.

## Design principles

- P1 — EDPE never originates a display-mode change on a chain it did not create: no
  `origSetFs(swap_chain, FALSE, ...)` from recovery code. Falsifiable: grep fix diff for
  `origSetFs(` with FALSE outside pass-through.
- P2 — A flip chain that observed an exclusive transition is permanently stood down for
  the session: no auto-resize, no recovery attempts, no Present-flag additions premised
  on flip health. Falsifiable: bench `--keep-exclusive` arms show zero recovery logs.
- P3 — Stand-down must not disable flip for players who never enter exclusive: chains
  that stay windowed keep full PRES-01 behavior. Falsifiable: existing bench arms
  (`--cobra-desc 1 --sfs-churn` windowed) keep B2x-clean behavior unchanged.
- P4 — Config pre-skip is advisory only (DisplaySettings.xml can change mid-session);
  runtime detection (P2) is the guarantee, never removed by P4. Falsifiable: code review —
  pre-skip only touches creation, never the stand-down gates.
- P5 — Fail-open preserved: on any uncertainty (config unreadable, hr failure) behavior
  degrades to current upstream logic, never worse than today; no new Present failure paths.
- P6 — Diagnostics invariant: every stand-down decision logs once per swapchain with
  reason (exclusive-entry / config-preskip), visible in `edpe.log`.

## Existing inventory (at base ref, `git show origin/master:<path>`)

Exists:
- HookTable flags block — `src/dxgi_observer.cpp:40-54` (`flipUpgraded:45`, `nativeFlipModel:46`, `needsResizeAfterFullscreen:50`, `resizeGen:52`).
- `observedSetFullscreenState` — `src/dxgi_observer.cpp:253-279`; success branch sets
  `needsResizeAfterFullscreen = true` at **L275** (door #1 trigger); every SFS call logged
  in the hook body (`src/dxgi_observer.cpp:268-270`, swprintf+EdpeLog between L266 call
  and L272 success branch).
- `tryRecoverFlipSwapChainAfterFullscreen` — `src/dxgi_observer.cpp:192-250`; the doomed
  resize L219-220; the forced ejection **L231-241** (`origSetFs(..., FALSE, ...)` L233;
  "reverted to Borderless" log L238-241).
- Present-side door #1 — `src/dxgi_observer.cpp:735-740` (`needsResizeAfterFullscreen` check → recovery).
- Present-side door #2 — `src/dxgi_observer.cpp:759-774` (`DXGI_ERROR_INVALID_CALL` →
  recovery; silent). Tearing-blocked retry L750-758 (unrelated, keep).
- needsResize cleared on any successful observed resize — L322 (`observedResizeBuffers`),
  L357 (`observedResizeBuffers1`).
- SFS hook install — `src/dxgi_observer.cpp:925`; flip env build from ini only —
  `buildFlipEnvForFactory` `src/dxgi_observer.cpp:393-406`.
- Creation-time exclusive skip — `src/d3d11_flip_model.h:121-124` and `:182-186`
  (`Windowed==FALSE` → skipReason). Upgrade writes `outDesc` only; creation call happens
  in the factory hooks after return (`src/dxgi_observer.cpp:446`, `:482` call sites).
- Cobra display-mode config reader — `src/config.h:916-961`: `EliteDisplaySettings{
  fullScreen = -1; // 0=Windowed, 1=Exclusive Fullscreen, 2=Borderless}` parsed from
  `DisplaySettings.xml <FullScreen>`; cached read `readEliteDisplaySettings()` L963+
  (250 ms throttle). Existing consumer pattern: `src/context_census.cpp:1436-1437`
  (`disp.valid && disp.fullScreen == 2`).

Does NOT exist (must be added):
- Any per-chain "saw exclusive" state (no `exclusiveSeen`-style flag in HookTable).
- Any gate that disables recovery after exclusive entry (both doors fire unconditionally).
- Any use of `fullScreen == 1` for flip eligibility (only `== 2` borderless consumer exists).
- Any stand-down log line for exclusive mode.

## Fix surface

Mechanism: **per-chain state flag + two early-return gates in the Present observer and
the SFS observer** (per-frame observer pattern; no new hooks, no creation-path change in
core fix).

- F-A (runtime guarantee, P2): HookTable gains `bool exclusiveSeen`. Set in
  `observedSetFullscreenState` success branch when `fullscreen != FALSE` (chain entered
  exclusive at least once) — and, as a belt, in `resolvePresentFlags` (L616-627, already
  calls `GetFullscreenState` every Present) on observed exclusive state with flag unset.
  The belt closes the P2-completeness holes of SFS-success-only arming: chains created
  already-exclusive (never see a successful hooked SFS), attach paths
  (`d3d11_proxy.cpp:738`), and SFS calls that fail after the mode actually changed. The
  stand-down set also clears `needsResizeAfterFullscreen = false` so no door armed between
  or before events survives. Gates: door #1 check L735 and door #2 check L759 gain
  `&& !tbl->exclusiveSeen`; the trigger at L275 additionally skipped when
  `fullscreen != FALSE` (do not arm a resize into the exclusive transition). Honest
  mechanism note: this does **not** claim Present succeeds post-transition — measured on
  this driver, Present itself can return `DXGI_ERROR_INVALID_CALL` (door #2 fired 8× live,
  E2). The claim is narrower: door #2 stays fully armed for chains without `exclusiveSeen`
  (windowed-only chains keep today's recovery); only the stood-down chain's doors close,
  accepting bitblt-passthrough behavior there instead of the doomed resize + forced
  ejection. Scope note: the L274 trigger gate covers `flipUpgraded || nativeFlipModel`,
  so the trigger-skip also removes post-SFS auto-resize for **native-flip chains** —
  accepted: their recovery path hits the same poisoned resize (research doc E1, AMD flip
  insistence); flag in diff comment. Ejection path L231-241 becomes unreachable via the
  two known callers **for stood-down chains** (windowed-only chains keep it reachable by
  design; grep at base ref verified: `tryRecoverFlipSwapChainAfterFullscreen` call sites
  are exactly L737 and L769); keep the code (defensive) — P1 gate is a **diff** gate on
  added lines only (`git grep` is nonzero pre-fix: L233 ejection + L256 pass-through).
- F-B (config pre-skip, advisory, P4): `buildFlipEnvForFactory` L396 gains
  `&& !eliteExclusivePreferred()` where `eliteExclusivePreferred()` =
  `Config::readEliteDisplaySettings().valid && fullScreen == 1`. Analogous (not identical)
  to the census consumer pattern L1436-1437: census passes `forceXmlRefresh` and checks
  `== 2`; F-B uses the default cached read (`forceRefresh=false`, L963) and checks `== 1`.
  Ordering caveat: creation-time env build precedes first-Present `cfg.load()`, so the xml
  read here happens before ini load — harmless today, but the pre-skip log must print both
  inputs (xml `fullScreen` + ini opt-in). Because the gate routes through `flipOptIn`, it
  also silences the existing `D3D11FlipModel=0` skip line (keys on `flipOptIn`); the
  call-site log printing both inputs keeps the two causes distinguishable. Skip reason
  logged once via existing `skipReason` plumbing (`d3d11_flip_model.h:90-96`,
  `D3d11FlipUpgradeResult.skipReason` field), decided at the single factory-hook call site.
- F-C (diagnostics, P6): one-time log on first stand-down set: `EDPE: PRES-01 stand-down:
  exclusive fullscreen observed; auto-resize/recovery disabled for this swapchain (flicker
  guard)`; one-time log on config pre-skip.

Not in scope (documented follow-ups): native exclusive-flip recreate (research doc §4 fix
shape — "native exclusive-flip creation later, doc-legal per D1–D3"; effort estimate
"weeks", author's, not the doc's); driver matrix testing (AMD versions); ref-discipline
ruling-out for the underlying platform refusal (upstream/driver issue content, not this fix).

## Tasks

- T0 — Repro check on the ship head: build `origin/master@e8702e4` (no fix), live session
  (user-launched), exclusive-FS **manual churn** (~8 alt-tab/menu re-entry cycles, the
  proven gb2-run pattern; no scripted churn — user decision 2026-12-19). Staging via the
  existing kit flow (`edpe-test.ps1` Verify/Restore + game-ab-kit.md steps: remove old
  deployed dll, stage new, hash-verify; GOOD snapshot restore + 8/8 hash check after).
  Log the staged dll sha before launch (guards the G-B2x-style mis-stage failure mode).
  Record ini `D3d11FlipModel=1` (required so the upgrade fires) and the
  `DisplaySettings.xml <FullScreen>` value pre-launch (E1 requires 0 or 2; value 1 would
  make the session test a different code path). Three-way gate: repro signature
  (`post-SetFullscreenState` + `0x887A0001` and/or revert lines) present ⇒ proceed; clean
  AND `SetFullscreenState(fullscreen=1` count ≥4 ⇒ era already fixed, stop + re-plan;
  clean AND exclusive churn <4 ⇒ session invalid (never churned exclusively), redo, do
  NOT stop. Establishes the fix gate on the head we ship against.
- T1 — Implement F-A **on `e8702e4`** (ship target; card line numbers are this head):
  HookTable flag + SFS-hook set/log (also clears `needsResizeAfterFullscreen` on stand-down
  so no armed door survives) + two gate clauses + trigger skip + **belt**: `resolvePresentFlags`
  (L616-627, already calls `GetFullscreenState` per Present) sets the flag on observed
  exclusive state — covers chains created already-exclusive, attach paths
  (`d3d11_proxy.cpp:738`), and SFS-failed-but-mode-changed (SFS-success alone is narrower
  than the P2 promise). Gate: compiles; P1 **diff** gate (`git diff -U0` added-lines only —
  plain `git grep` is nonzero pre-fix: L233 ejection + L256 pass-through): zero added
  `origSetFs(...FALSE...)` lines.
- T2 — Implement F-B + F-C logs (decided forms: single call-site skip log printing xml
  fullScreen + ini opt-in; helper qualification per census L1436 form). Gate: compiles;
  **new ctest** proves the xml mapping (`<FullScreen>1` ⇒ pre-skip; 0/2/missing/invalid ⇒
  no pre-skip) without a game session; skip line appears in the T5a game session when
  DisplaySettings.xml `FullScreen=1` — bench cannot show it (Q3 answered: reader returns
  `{}` outside the Elite process, findings F4).
- T3 — Bench matrix on a fix build at `e8702e4` (`--cobra-desc 1 --sfs-churn 30`):
  pre-fix baseline windowed ×8 at same head first (no bench baseline exists at this head;
  do not compare against the bisect-lineage B2x profile), then fix-build windowed churn
  arms ×8 (P3: no new failures vs that baseline). `--keep-exclusive 1` arms ×8 are a
  **no-regression smoke test only**: the bench regime never reaches real exclusive (banked:
  arm 9 died at `SFS(TRUE)→0x887A0022`), so the SFS-success branch cannot arm
  `exclusiveSeen` — pre-flight count successful `SetFullscreenState(fullscreen=1 ... hr=0)`
  lines; if zero (expected), record the arm as regime-limited smoke (expect 0 recovery/
  revert both sides, vacuous) and P2 proof moves to T5b. One bisect-lineage control arm
  (`bisect/flip-min-repro-b2` + ported fix, windowed churn ×8) vs the known-clean B2x
  profile — cheap, no game needed. Gate: counts logged in results doc.
- T4 — ctest + full build of affected targets (incl. new mapping test). Gate: exit 0
  (pre-existing `upscaler_dejitter` failure on this rig excluded, noted).
- T5 — Live game sessions (user-launched only), fix dll **at `e8702e4`**, ini
  `D3d11FlipModel=1` REQUIRED in both arms (with flip off, zero failures prove nothing),
  manual churn same pattern as T0; record staged sha + ini state + xml fullScreen
  pre-launch. The two logs are mutually exclusive by design:
  - T5a (F-B arm): xml `FullScreen=1` ⇒ gate: F-B skip line present (both inputs printed);
    stand-down line ABSENT by design (no flip chain exists to stand down); zero
    `post-SetFullscreenState`, zero revert; no borderless bounce (user eyes).
  - T5b (F-A arm): xml `FullScreen=0` or `2` ⇒ upgrade fires, game enters exclusive ⇒
    gate: zero `post-SetFullscreenState`, zero revert (vs T0 repro at same head),
    stand-down line exactly once per stood-down chain — count against `swapchain created
    swapchain=%p` lines (one per HookTable lifetime; raw `%p` reuse can carry two flag
    histories via fresh-table-per-install + observeSwapChain early-return); belt fires if
    no successful hooked SFS observed; no borderless bounce (user eyes).
- T6 — Docs: results row + issue-draft section citing fix diff + T3/T5 evidence. Gate:
  committed to branch folder.

## Open questions (measure, not guess)

- Q1 — Does the L275 trigger-skip on `fullscreen != FALSE` change behavior for chains that
  enter exclusive once then live windowed forever (menu-only exclusive flash)? Measure in
  T3 keep-exclusive arms + one windowed-after-exclusive bench variant if needed.
- Q2 — Is `presentTearingBlocked` retry (L750-758) ever entangled with exclusive Present
  INVALID_CALL on this driver? Measure: count its log line in T5 game session (expect 0).
- Q3 — ANSWERED (findings F4): hookbench never reads DisplaySettings.xml
  (`readEliteDisplaySettings()` returns `{}` outside the Elite process, config.h:964);
  F-B is invisible in bench — game session (T5) is its only proof. Cost-safe: census
  already calls the same cached reader on resize paths (context_census.cpp:15804/17146/17187).
- Q4 — Should stand-down also inert `ScopedFlipOmRestore` (L743-746, per-frame OM
  capture/restore on flip chains)? Findings F-open: capture/restore is refcount-only work,
  no GPU stall; default leave active; measure cost in T5 perf overlay before deciding.
