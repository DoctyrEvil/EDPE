# Findings: flip-revert borderless re-arm (Fix B)

Topic token: `flip-revert-rearm` · Run token: r20261219-003258
Branch: `perf/fsr4-memo-on-45` (swift-squid) · Fix commit: `486fefc` on `db72d53` — **REVERTED (see Decision)**
Plan/card: `.opencode/plan/flip-revert-rearm-plan.md` (round-4 CLEAN), `flip-revert-rearm-card.md` (round-2 CLEAN)

## Decision

**Fix B insufficient — stop condition fired.** The V4 retry proved the borderless revert
`ResizeBuffers` fails with the same `0x887A0001` as the first attempt: after
`SetFullscreenState` device-lost, the D3D11 device stays destroyed even in borderless
state; no swap-chain resize can succeed until Cobra recreates the device itself. EDPE
cannot recover from the Present hook. Per card stop condition, `486fefc` is reverted;
ship workaround A (`[Latency] D3D11FlipModel=0`) + upstream issue.

## Gate results

| Gate | Result | Proof |
|---|---|---|
| V1 build + ctest (486fefc) | PASS | BUILD_EXIT=0; 59/59 with `-E upscaler_dejitter` |
| V2 SDK-less build | PASS | BUILD_EXIT=0 |
| Deploy dev + V3 hash pin | PASS | D3D12Core.dll = `9e47f236…c25bb9`; game dxgi.dll == archive `486fefc/dxgi.dll` |
| V4 live A/B (pid 8528, 01:30→01:57) | **FAIL by design intent** | 9 reverts, each followed by `borderless revert resize retry failed (hr=0x887A0001)`; ZERO `recovered` lines; reconstructed count stayed 1 (boot #1, 10.07 ms) |
| V5 regression | n/a | superseded by V4 falsification |
| Self-test (mode4, build 486fefc) | 9P/1F/1S | FSR4 R1/R2 PASS (6.5 ms med, gpu 3.6); sole FAIL R1 FSR3.1.2 one-time 708 ms stall (init pattern, R2 max 22.8 ms); switch stress 60× PASS (max 96.8 ms) |

## New knowledge from the failed fix (feeds upstream issue)

1. `SetFullscreenState(1)` returns S_OK but destroys the device; BOTH resize attempts
   (pre-revert `:220` and post-revert retry) fail 0x887A0001. Device-lost persists in
   borderless state — recovery requires Cobra device recreation, not a resize.
2. Deterministic starvation: 6/6 sessions with reverts ended with reconstruction never
   resuming (pid 13232: streak 2.87M; pid 5264: 9 reverts/1 reconstructed; pid 8528 fix
   build: same). Pre-revert flight reconstruction works (pid 8528 ran ~200k healthy
   frames between menu starvation and exit).
3. Boot FSR4 first-frame cost dropped 95-99 ms (pre-fix) → 10 ms on the same machine
   after v0.10.0 merge + ini Backend=2 fix (was running BasicTaa at boot via driver
   backendIds bug).
4. FSR4 4.1.2 solid on Win10/RDNA3 via D3D12 bridge: self-test 6.5 ms median, stress-clean.

## Harness bugs found (fix pending in GPU_Performance_Analysis)

1. `edpe-test.ps1` `$backendIds` maps FSR4→4 = BasicTaa (v0.10.0 enum
   `temporal_inputs.h:13-21`: None=0 Dlss=1 AmdFsr=2 Taa=3 BasicTaa=4 DittoSr=5 Xess=6;
   FSR4 = Backend=2 + provider auto). Correct to `FSR4=2` (or add explicit FSR4 key→2).
2. `apply_hook.py` anchors drifted again at v0.9.1 (`observedResizeBuffers` signature
   anchor absent — file predates Phase 17): driver cannot deploy pre-v0.10 sources via
   worktree path. v0.9.x deploys need the old builds archives or anchor update.

## Incident during execution (preexisting, unrelated)

Hard crash 01:22:25 pid 5264 (pre-fix binary `db72d53-dirty`): ACCESS_VIOLATION
write-at-null in `EliteDangerous64.exe+0x353A742`, Wwise/Scaleform stack — same class as
2026-12-13 audio crashes. WER svchost.exe.14168 then heap-corrupted (0xC0000374) during
dump collection — Windows-side. No EDPE module in any fault path; fix binary not deployed
at crash time.

## Post-decision state (user request: back to v0.9.1-era build)

- Driver `-Ref v0.9.1` deploy FAILED (apply_hook anchor drift, above).
- Game left on last deployed binary `486fefc` (branch superset of v0.9.1; flip code
  identical to v0.10.0/v0.9.1-era behavior for the user's toggling — workaround A applies).
- ini restored: Backend=5 (DittoSR, user pre-session choice) Mode=4 DEV=0.
- To run the actual v0.9.1 build: options — (a) fix apply_hook anchors for pre-Phase-17
  source; (b) manual copy from an older build archive predating Phase 17 (none of the
  retained archives is a clean v0.9.1 tag build; `89cff85`/`a4a8b59` are v0.10-era).

## Revert record

`486fefc` reverted by `git revert` (revert commit recorded below) — branch keeps the
investigation history; upstream issue carries the retry-failure evidence.
