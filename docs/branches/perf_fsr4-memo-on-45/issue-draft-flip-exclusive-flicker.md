# Issue draft — v0.10 exclusive-fullscreen flicker (PRES-01 flip graft) + R3 minimize judder

**Target repo:** filispeen/EDPE (upstream). **Fix branch:** `fix/flip-exclusive-standdown`
@ `a321ede` (fork DoctyrRevil/EDPE once pushed; not yet pushed).
**Tested on:** RX 7900 XTX, Win10 19045, driver 32.0.32029.2010, Odyssey 64 (current live build).

## Summary

v0.10 introduced the PRES-01 D3D11 flip-model graft with default-on (`cd8d9b6`).
For players who use **Exclusive Fullscreen**, the graft makes the game's display-mode
changes enter a flicker loop: Cobra's `SetFullscreenState(TRUE)` poisons the grafted
flip chain, every later third-party `ResizeBuffers` is refused by the platform
(`0x887A0001`, DXGI_ERROR_INVALID_CALL), and the post-SFS auto-recovery retried that
refused call on the Present cadence — visible flicker, repeated borderless reverts.
v0.9.1 did not have this path (no graft). Repro 8/8 at `e8702e4` with stock ini.

## Fix (branch commits)

1. `0deeb7b` — **loop suppression** (the flicker fix, measured):
   - F-A: first observed exclusive entry stands the swapchain down permanently
     (`exclusiveSeen` + Present-observer doors): the refused resize never re-runs.
   - F-B: if Elite's `DisplaySettings.xml` says `FullScreen=1`, skip the flip upgrade
     at creation (the chain would be stood down anyway). Complete for exclusive users:
     12 exclusive entries, zero fails/reverts/bounces; 137k-frame daily-use session
     clean. Recommended config: game display mode Exclusive Fullscreen (the ini
     `D3D11FlipModel=1` default is the already-shipped v0.10 default — context only).
   - F-C: one-time controlled ejection at stand-down for flip chains (SFS(FALSE) →
     bitblt ResizeBuffers, bounded deferred retry ×16 at the next real Present, then
     a single abandon line). Partial display-mode-UI recovery.
   - Test: `cfg_display_mode_preskip` ctest (7 assertions). Full ctest 60/61 on this
     rig (sole fail: known name-gated `upscaler_dejitter`).
2. `a321ede` — **A2 build fix**: `hasCachedDlssgOpts` lived inside the
   `EDPE_ENABLE_STREAMLINE` guard but is read unguarded ⇒ SDK-less builds of v0.9.1+
   fail to compile. One-line move; own PR candidate.

## What is NOT fixed (honest state)

- **Exclusive→borderless via the game UI still fails** with F-C active: all SFS calls
  return hr=0 but the game's UI reverts the change itself (live-verified, E6g). R1 is
  softened, not fixed. Root cause A4: the game holds back-buffer refs permanently, so
  no third-party code can satisfy the resize duty. The last untested mechanism
  (`ResizeBuffers1`) is dead: the shipped API is flat-signature (no DESC1 overload in
  any SDK) and cannot change swap-effect class; measured refusal `0x887A0001` on both
  bench arms (X1 = RED). Only a game-side or creation-time solution can fix this fully.
- **R3 — minimize/maximize stutter**: user-reported v0.10-series symptom (attribution
  report-date-only; no A/B against v0.9.1 banked). No dedicated fix shipped. F-B
  (bitblt chain via Exclusive Fullscreen) is the predicted mitigation — prediction,
  not measurement. No pacing instrument shipped; no minimize-cycle session with a
  focus-transition probe was run (X2 probe designed, not implemented).

## Repro (flicker loop)

1. v0.10.x stock (`D3D11FlipModel` default on), game display mode Exclusive Fullscreen.
2. Trigger any display-mode change / alt-tab churn that makes Cobra re-enter exclusive.
3. Watch `edpe.log`: repeated `SetFullscreenState(fullscreen=1)` → `ResizeBuffers
   failed (hr=0x887A0001)` → borderless revert, visible flicker. 8/8 in test sessions.

## Evidence index (banked `%TEMP%\opencode\`)

`e8702e4-repro.log` (loop 8/8) · `e6a/e6c/e6d/e6e/e6f/e6g/e6h-run.log` (fix arms,
R1/R2 state, abandon-line live) · `v1-pc-run.log` + `v1-ke-run.log` (X1 RED bench arms)
· `v4-ctest.txt` (60/61 fresh) · full write-up:
`docs/branches/perf_fsr4-memo-on-45/findings-flip-exclusive-standdown.md`.

## Suggested interim guidance for affected users

Set the game display mode to Exclusive Fullscreen (`FullScreen=1` in
DisplaySettings.xml): EDPE pre-skips the flip upgrade, no grafted chain exists, no
symptoms. Alternatively `[Latency] D3D11FlipModel=0` disables the graft entirely.
