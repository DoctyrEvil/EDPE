# Plan — flip-exclusive-standdown REV1 (revised fix plan)

**Ref:** `origin/master@e8702e4` (ship base; unchanged from run 0). Citations verified
2026-12-20 via `git show e8702e4:src/<file>` single dumps (`plan-dxgi_observer.txt`,
`plan-config_h.txt`; temp-ephemeral, canonical anchors inline in review evidence).
**Supersedes:** `flip-exclusive-standdown.md` (run 0). Run-0 results are evidence, not
plan: run 0 shipped F-A+F-B design; execution falsified parts of it (findings doc
`docs/branches/perf_fsr4-memo-on-45/findings-flip-exclusive-standdown.md`, E1–E6h).

## Problem (immutable core, run 0)

Exclusive-fullscreen users on v0.10.x: PRES-01 flip upgrade + Cobra `SFS(TRUE)` makes
post-SFS `ResizeBuffers` refuse (`0x887A0001`) → eject-recovery flicker loop
(repro 8×/8× on the **unmodified ship base build** — dll `E451AB9DFF05`, built from
`e8702e4` clean, not retained on disk; log `e8702e4-repro.log` is the banked artifact,
rebuild reproduces; "ship head" here means that base-ref build, not the modified ship
worktree), A1. User-reported symptom (first reported 2026-12-20): minimize/maximize
cycles in 0.10 as-released introduce stutter/judder pacing (**R3**; first reported to operator
2026-12-20, same day as run-0 builds — attribution date = report date, not first-occurrence
date; see T5 hash-forensics note). Flip-model benefit
for windowed/borderless is an **expectation, not measured** (E5 shows parity/no-regression
vs baseline; no banked windowed speedup measurement). Exclusive users: **no measured
loss** from auto-off (E6a boot-clean + E6h stability-clean, logs banked
`%TEMP%\opencode\e6a-run.log` / `e6h-run.log`; no perf comparison banked either way).

## What run 0 got wrong (driving this revision)

- P1 ("no EDPE-originated SFS(FALSE)") blocked the necessary ejection; F-C violated it
  under pressure. REV1 amends P1 explicitly. (Formal amendment recorded in card, T5.)
- Run 0 assumed closing flicker doors = sufficient. False: stood-down flip chain breaks
  display-mode settings UI (R1, repro 2/2) and does not restore exclusive→borderless
  commit (E6g). F-C recovers entry only.
- Run 0 assumed ejection resize would succeed at some timing. False: refusal is
  ref-ownership, not timing (A4; 674× + bench controls). Effect-class change APIs
  (`IDXGISwapChain5::ChangeBackBufferDesc`) do not exist.
- Run 0 had no minimize/pacing symptom in scope. R3 added; log has zero focus-change
  instrumentation (E6h blind spot confirmed).

## Design principles (REV1)

- **P1′** No *unconditional* EDPE-originated `SFS(FALSE)`. One exception: F-C ejection —
  once per swapchain, only when `flipUpgraded && exclusiveSeen`, always logged with both
  HRs. Gate check in ship diff: `origSetFs(.*FALSE` hits ≤ 2 **and both hits identified
  by line**: L233 (inside `tryRecoverFlipSwapChainAfterFullscreen`, upstream recovery)
  and the F-C ejection site. A third or unidentified hit fails the gate.
- **P2** Permanent per-chain stand-down after exclusive entry (unchanged; verified for
  arms tested: E6b stand-down survival, E6h F-B arm clean).
- **P3** Windowed/borderless chains keep full PRES-01 behavior (unchanged; E5 parity).
- **P4** F-B pre-skip is the *complete* fix for exclusive-preferring users, not advisory:
  xml `FullScreen=1` ⇒ no chain ⇒ PRES-01 absent ⇒ **behavioral parity with 0.9.1**
  (inference from PRES-01 absence + E6a boot-clean `e6a-run.log`, E6h daily-use clean
  incl. backend roulette; no A/B session **against a v0.9.1 dll** banked — T3/Q-R4 verdicts are
  recorded as behavioral parity, never semantic equivalence). For the R3 minimize symptom
  it is a **predicted** mitigation (bitblt chain has no class problem) — E6h never
  exercised minimize cycles; T3 measures. F-A remains the runtime guarantee for mode
  0/2 → SFS cases.
- **P5** Fail-open, never worse than today (unchanged). Bounded retries ≤ 16 (value
  chosen-by-design at implementation; E6f/E6g confirm the bounded path ran, not the
  constant) + exactly
  one abandon line; no per-retry logging (E6f silent-exhaustion lesson).
- **P6** One-time stand-down log per swapchain (unchanged; F5 held).
- **P7 NEW** No pacing claim without an instrument: R3 gets a focus-change probe before
  any fix or claim; subjective reports are USER-class evidence only.

## Existing inventory at `e8702e4` (verified)

"Door" = a guarded chain in the Present observer whose recovery call is
`tryRecoverFlipSwapChainAfterFullscreen`; run-0 numbering kept: door #1 = armed-resize
path (call L737), door #2 = Present-failure path (chain entry L759 — the
`result == DXGI_ERROR_INVALID_CALL` test itself; conditions to L768, recovery call L769).
Cite door #2 as range L759-769.

- `tryRecoverFlipSwapChainAfterFullscreen` def L192; door #1 arming condition
  `tbl->needsResizeAfterFullscreen && (flipUpgraded || nativeFlipModel) && !(flags &
  DXGI_PRESENT_TEST)` at L735, recovery call L737.
- Upstream ejection `origSetFs(swap_chain, FALSE, nullptr)` L233, inside
  `tryRecoverFlipSwapChainAfterFullscreen` (def L192).
- Trigger `needsResizeAfterFullscreen = true` L275; gate `flipUpgraded || nativeFlipModel`
  L618/L735/L760; `buildFlipEnvForFactory` L393 (first of three sites: L393/L446/L482).
- HookTable slots: `kResizeBuffers`=13 (constexpr L36), `kResizeBuffers1`=39
  (constexpr L37); `observedResizeBuffers1` body L339, installed
  `tbl->methods[kResizeBuffers1] = ...` L931 (file is 1021 lines; earlier "~L524/L1163"
  anchors were from the ship-worktree modified file, NOT base ref — corrected here).
- `Config::readEliteDisplaySettings(bool forceRefresh = false)` config.h L963: throttle
  `(now - s_lastCheckTick) < 250ull` L973, bypassable via `forceRefresh`; reads
  `<FullScreen>` tag. The 5 s/`s_cached` cache belongs to the *warnings* reader
  (`readEliteGraphicsWarnings`, ~L825) — different function, not F-B's path.
- **Already implemented (uncommitted ship worktree, built `0865AFC5A89E`, verified by
  runtime sessions E6g/E6h — not by base-ref citation; the worktree delta itself is the
  artifact under review, see T4):** F-A `exclusiveSeen` + doors + trigger-skip; F-B xml
  pre-skip + `cfg_display_mode_preskip` ctest; F-C ejection + bounded retry +
  abandon-at-bound; A2 SDK-less build fix (`nvidia_sl_fg_backend.cpp`). F-B's boot read
  is the first call in-process ⇒ cold cache, cannot be poisoned by the 250 ms window at
  creation.

## Must add (REV1 delta)

- Nothing to F-A/F-B (verified complete for their class).
- **X1 experiment:** `ResizeBuffers1` flip→bitblt desc attempt inside ejection (slot 39
  semantics; explicit `DXGI_SWAP_EFFECT_DISCARD`, buffer count = creation-time chain
  desc count, clamped ≥2 for DISCARD legality — log which count was used; full desc
  logged). Bench go/no-go first (keep-exclusive arm).
  Green = driver accepts the class change; that is necessary but NOT sufficient for R1/R2
  — E6g shows the game's borderless commit can still fail; R1/R2 are declared dead only
  on T2's live verdict. Red ⇒ A4 hardened permanently, X1 deleted.
- **X2 probe:** focus-change instrumentation — preferred sink:
  `SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART/EVENT_SYSTEM_MINIMIZEEND, WINEVENT_OUTOFCONTEXT)`
  (no WndProc subclass needed; the mechanism is cross-process-capable, EDPE uses it
  in-process — see answer below. `EVENT_SYSTEM_MAXIMIZESTART` does not exist; restore
  transitions arrive as MINIMIZEEND).
  Fallback: census frame-gap detector (existing present cadence in `perf_overlay`/census).
  Rationale for the choice: a WndProc subclass would be a new mechanism absent at
  `e8702e4`; the out-of-context WinEvent sink needs none.
  Answered by review: X2 is **in-process** — the hook installs on a thread that pumps a
  message loop (`WINEVENT_OUTOFCONTEXT` callbacks are delivered via the installing
  thread's message queue; a non-pumping thread, e.g. the DXGI Present path, would
  receive nothing — probe silently silent). Install on the game's UI thread or a
  dedicated pumping thread; `WINEVENT_SKIPOWNPROCESS` must NOT be set, that flag is what
  would suppress own-process delivery. Log once per transition with chain class + present cadence before/
  after 2 s. Event-driven only (P7). Location: `dxgi_observer.cpp` or census.
- **X3 docs:** card rows E6c–E6h + P1′ amendment; findings R3/E6g/E6h entries; issue
  draft (v0.10 regression framing: flicker A1 + minimize R3; F-B the recommendation).
  Session index for the backfiller (all logs banked `%TEMP%\opencode\`): **E6c** = mode-UI
  regression repro on fix config (R1 found; `e6c-modeui-run.log`, GOOD control
  `good-modeui-run.log`); **E6d** = F-C inline partial (borderless→exclusive works,
  minimize stall = R2; `e6d-run.log`); **E6e** = inline-ejection resize refused, 674×
  deferred failures (`e6e-run.log`); **E6f** = bounded-retry session, silent-exhaustion
  path (`e6f-run.log`); **E6g** = abandon-line live + exclusive→borderless commit fails
  (`e6g-run.log`); **E6h** = F-B daily-use stability, backend roulette clean
  (`e6h-run.log`).

## Fix surface (mechanism names)

- F-B: boot one-shot config read at swapchain creation (exists in ship worktree,
  uncommitted; verified E6h).
- F-A: per-frame observer gates on two bools in Present path (exists in ship worktree,
  uncommitted; hot-path cost = 2 loads, accepted).
- F-C: one-shot event handler on SFS(TRUE) detection (exists in ship worktree,
  uncommitted; X1 may complete it).
- X2: `SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART/MINIMIZEEND, WINEVENT_OUTOFCONTEXT)`
  sink (new) / census frame-gap fallback observer (new), one-shot per transition.
- R3 fix itself: **no dedicated minimize fix planned** — deliberately; F-B is the
  predicted mitigation (P4), measured by T3, not assumed. On the X1-green path the
  chain-class change is a side effect that plausibly addresses the R3 class hypothesis.
  Path ownership of the R3 verdict: red path ⇒ T3 validates F-B's prediction; green
  path ⇒ T3 measures the X1 side effect only (chain stays flip, F-A stand-down is
  permanent — P4's bitblt prediction is validated solely by the red-path T3 or a
  dedicated flip-off session). X1 is one candidate mechanism; Q-R3
  lists the others (vsync handshake, DWM path) and X2 exists to discriminate them. If
  X1 red and X2 localizes the stutter outside EDPE's reach, R3 rides on F-B (bitblt
  chain ⇒ no class problem) + upstream issue.

## Tasks (REV1, ordered)

- **T1** Bench X1: add ResizeBuffers1 attempt in eject path (bench build), keep-exclusive
  arm. Pre-X1 positive control first: run the plain-`ResizeBuffers` flip-flag probe
  (tearing flag set) on the bench chain **before** X1 and record hr == S_OK; without a
  banked pre-X1 success the class proof below is vacuous (a failure that already happened
  pre-X1 would pass it). Gate GREEN: `ResizeBuffers1` hr == S_OK **and** class proof by re-QI
  `IDXGISwapChain3` (QI of this interface already exists at base ref: L106/L120/L339 —
  mechanism verified) + post-X1 behavior signature: plain-`ResizeBuffers` with flip-only
  flags (e.g. `DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING`) must now FAIL **with any error**
  (the post-X1 refusal code is unmeasured — A4 measured only the pre-X1 codes
  `0x887A0001`/`0x80070057`; log the actual hr)
  where it succeeded pre-X1 **per the recorded positive control** (GetDesc reports the **creation**
  desc and cannot verify a class change; do not gate on GetDesc). Partial case: hr ==
  S_OK but class proof fails ⇒ RED **and** a reportable driver finding for Q-R1 (resize
  accepted without class change), not a silent revert; all other outcomes = RED, revert
  X1 code. (Bench keep-exclusive exit 10 is the by-design death of the synthetic
  chain — no ref owner to satisfy resize duty, findings A4 — it never decides GREEN/RED.)
- **T2** If X1 GREEN: live session (USER-LAUNCH) exclusive→borderless commit test +
  minimize cycle. Gate: borderless commit visibly works, USER verdict banked.
- **T3** X2 probe: implement minimal focus-transition log (install on a message-loop
  thread per X2 note); bench compile + one live
  session minimize×5 (USER-LAUNCH) with F-B config, piggybacking the Q-R4 check:
  exclusive→borderless commit attempt under F-B (closes the red-path coverage gap —
  E6d only covered borderless→exclusive). Gate: transition lines present,
  frame-gap deltas around them; USER pacing verdict (clean/stutter) recorded.
- **T4** Commit ship diff **in the ship worktree itself** (`ship-e8702e4`, detached at
  e8702e4): create branch `fix/flip-exclusive-standdown` there first, then commit —
  (a) observer fix F-A+F-B+F-C + `tests/cfg_display_mode_preskip_test.cpp` (untracked;
  explicit `git add`) + `CMakeLists.txt`, (b) A2 build fix alone
  (`nvidia_sl_fg_backend.cpp`). Outcome-dependent map: X1-green ⇒ X1 rides its own
  commit (a2) on top of (a) — a T2-negative verdict reverts (a2) before merge, the
  shipped fix in (a) is untouched; X1-red ⇒ X1 reverted, no extra commit. X2 probe ⇒ third commit (c) `probe(focus):`
  — diagnostic, kept only if T3 yields the R3 localization; dropped (not committed) if
  T3 inconclusive and probe stays silent. Stage explicitly, file by file (no
  `git commit -a`; imgui submodule). Gate: ctest all-pass except the known rig failure
  `upscaler_dejitter` (gate on test name, not ordinal — ordinals shift as tests
  register) — run-0 measured
  observation on this rig (recorded in findings A3), re-run at T4, not assumed;
  hash-recorded dll; `git status` clean **in the ship worktree**.
- **T5** Backfill card + findings (E6c–E6h, R3, P1′ formal amendment) + issue draft.
  Findings must carry the hash-forensics note with its evidence: `F2C5903FE3E9` appears
  in no on-disk dll artifact (inventory sweep 2026-12-20 over `%TEMP%\opencode\**` and
  `...\work\edpe-test\builds\**`, recursive, all *.dll: fix-family hashes found were
  6D775460A8DB, 0E5D4D605EAA, AD3BAEBD7DAF, 0865AFC5A89E — banked `%TEMP%\opencode`
  session logs e6g-run.log/e6h-run.log); the string's only pre-sweep occurrence is run-0
  session notes, and R3's attribution to it (Problem section) carries report-date-only,
  never build-date). Issue-draft gate: R3 framed as **user-reported
  v0.10 regression with mitigation only** (F-B recommendation), explicitly "no fix
  shipped for minimize pacing"; flicker **loop suppression** framed as fixed
  (A1/F-A/F-B); exclusive→borderless: X1 chain-class-change path pending T1/T2,
  game-side commit restoration unproven (E6g shows the game's own commit fails; T2's
  USER verdict can be negative even on X1-green).
- **T6** Restore GOOD full snapshot: `C:\Users\maros\Development\GPU_Performance_Analysis\work\edpe-test\builds\GOOD-20261219-flipoff` (literal path verified present 2026-12-20; standalone snapshot root, not a worktree checkout) (8 files incl. `D3D12\D3D12Core.dll`; canonical hash source = its own `hashes.txt`, verified 2026-12-20: dxgi.dll `2B47551533EF…`, edpe.ini `F5128A4CE4C3…`) + xml=1 (user's daily exclusive preference — restoring THEIR display
  setting, not an F-B requirement; GOOD dll is flip-off so pre-skip is irrelevant there).
  Gate: all 8 hashes match `hashes.txt`.
- **T7** Pipeline-artifact placement (this REV1 run): copy final plan text verbatim to
  `docs/branches/perf_fsr4-memo-on-45/plan-flip-exclusive-standdown-rev1.md` and the
  reviewed card to `docs/branches/perf_fsr4-memo-on-45/card-flip-exclusive-standdown-rev1.md`
  (analysis repo `swift-squid`), riding the T5 commit set. `.opencode/plan/` originals are
  gitignored; derived docs preserve reconciled content. Gate: both files byte-equal to
  the final post-T5 text captured at commit time (post-T5 edits count; review-clean
  status carries over only for unedited content).

## Open questions (measure, not guess)

- Q-R1: Does `ResizeBuffers1` accept flip→DISCARD desc on this driver? → T1 measures.
- Q-R2: Does X1-green let exclusive→borderless commit visibly work (T2 USER verdict)? →
  T2 measures (T1-gated; the red path's same question under F-B is Q-R4 via T3).
- Q-R3: Where does minimize stutter live — present cadence, vsync handshake, or DWM
  path? → T3 probe measures (frame-gap + USER verdict; no fix before data).
- Q-R4: Is exclusive→borderless clean under F-B (predicted yes, 0.9.1 semantics)? →
  explicit commit-attempt check piggybacked on the T3 session (both X1 branches covered:
  green path = T2, red path = T3).
- Q-R5: `readEliteDisplaySettings` 250 ms throttle (config.h L973, verified via
  `git show e8702e4:src/config.h` dump; worktree config.h carries no delta)
  — boot read is cold-cache first call, cannot miss pre-skip; remaining question: does
  an in-session mode change + immediate settings re-read (no relaunch — a relaunch is a
  new process with fresh statics, always cold) inside 250 ms matter? Premise check:
  pre-skip is decided at swapchain creation and no post-creation consumer of
  `readEliteDisplaySettings` is named at base ref ⇒ nothing can miss; the question is
  vacuous until a post-creation consumer exists, not a hypothesis to measure.
  Measure only if such a consumer is added or found.
