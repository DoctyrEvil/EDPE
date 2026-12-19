# Findings —” dred-hookbench (code read)

**Ref:** `origin/feat/hookbench@96f9142` + `fork/tools/edpe-debug`, read via `git show`, not working tree.
Binary string-probes name their exact files. All reads 2026-12-19.

## F1 —” Debug-module activation is two-stage; DEV=0 means the dll is never loaded

`debug_hook.cpp` (fork/tools/edpe-debug): `EdpeDebugTick(bool devMode)` L216 and
`EdpeDebugFrame` L224 begin with `if (!devMode) return;` (L217/L225); `tryLoad()` is reachable only
from those gated entries (L218/L226). `tryLoad` L124 loads on file existence (exists-check L128,
`LoadLibraryExW` L130) resolving the path beside the host dll (`hostDirectory`, L115-121).
Implication: plan principle 4's original "DEV gates the calls, file-existence loads" framing was
wrong in one direction —” with DEV=0 there is no load cost at all; a "dll removed + DEV=0" arm is
identical to "dll present + DEV=0". Card T4's two-arm design (DEV=1 vs DEV=0, dll present both)
matches the corrected reading.

## F2 —” Deployed binary hosts the debug handshake; module diagnostics come from the module

- Live game `dxgi.dll` == archive `builds\486fefc\dxgi.dll` byte-exact (sha256 `2b475515...`).
  String-probe: contains utf-16 `edpe_debug.dll`, `EdpeDebugInit`, "EDPE debug: edpe_debug.dll
  loaded (developer test build)"; does NOT contain `EdpeDebugTick`/`EDPE debug: frame()`.
- Live `edpe_debug.dll` (sha12 `57d7c01f`) contains "EDPE debug: frame() ImGui context %p
  (menuVisible=%d)" —” source `fork/tools/edpe-debug:tools/edpe_debug/module/edpe_debug.cpp:665`.
- Live `edpe.log` (pid 19564) line 61: "EDPE debug: edpe_debug.dll loaded (developer test build)"
  + per-frame module markers => the module ran in-game with DEV=1 on the deployed binary.
- `EdpeDebugTick/Frame` naming exists only in the `fix/debug-module-QA` lineage
  (`d888974:src/ui.cpp:1706/3821`); `d888974` is NOT an ancestor of HEAD/`486fefc`/`db72d53`.
  Earlier confusion ("log proves a binary we don't have") came from matching log lines against the
  wrong lineage's symbol names.
Implication: plan principle 4 rewritten accordingly; in-game DEV cost is real and measurable (U1);
offline handshake under hookbench remains UNMEASURED until T2b.

## F3 —” `run.ps1` cannot produce a DEV=1 arm (measured staging constraints)

`run.ps1`: staged `edpe.ini` always written with `[Overlay] DEV=0` (L348); dll staging copies only
archive-staged dlls (`Copy-Item (Join-Path $src '*.dll')`, L311); no DEV or debug-dll parameter.
Refuses to run while EliteDangerous64.exe is running (L207, measured behavior). Default phases
`mixed,draw,map,sampler,rt` (L40); `-Preset day` default (L74-76).
Implication: plan T4 must be manual per-config runs outside run.ps1 —” reflected in plan/card.

## F4 —” hookbench target requires EDPE_BUILD_PROBES; tier split is runtime, not build-time

`CMakeLists.txt` (origin/feat/hookbench): comment "Built only with -DEDPE_BUILD_PROBES=ON"; the
`hookbench` executable is inside `if(EDPE_BUILD_PROBES)`. README L61 same. Tier-2 exports
(`EDPE_*ForTest`) "are not on master yet" (README L64-68); run.ps1 probes and fails named when
absent. `replay_parse_test` is "always built and registered" (CMakeLists comment) => ctest in the
hookbench worktree registers >0 tests even with probes ON; also `proxy_smoke`/`proxy_shader_probe`
exist (RUN_SERIAL). V1's ctest gate is therefore non-vacuous as written.
Implication: card V1 gate stands; plan T1 configure line carries the flag.

## F5 —” Present-only harness: no exclusive-FS transition code

`git show origin/feat/hookbench:tools/hookbench/hookbench.cpp`: 0 `SetFullscreenState` hits,
5 `Present(` hits. Falsifiable: any SetFullscreenState hit in that blob refutes it.
Implication: device-lost repro stays out of scope for any hookbench tier (plan principle 1/README
Limits L299-304).

## F6 —” Deploy-script ini audit (V0 answered early, read-only)

`fork/tools/edpe-debug:tools/edpe_debug/edpe-test.ps1` Deploy ini-patching lines:
- L529-533: writes `[Overlay] DEV` and `EnableProfiler`.
- L541: `[Upscaler] Backend=0`; L542-543: `Mode`/`Preset`; L546: `[FrameGeneration] Backend=0`;
  L547: `Multiplier`.
- No write to any `[Latency]` key anywhere in the script (grep `Latency|FlipModel`: 0 hits).
**Verdict: NO regression risk to `D3D11FlipModel=0` from Deploy.** Caveat: `-NoDev` writes
`DEV=0` (L532 path) —” U1's restore-from-GOOD-snapshot step remains required for DEV, not for
Latency.

## F7 —” Capture semantics at the pinned ref (card U1 precondition)

`capture_section.inc` (fork/tools/edpe-debug): `startCapture` L204; refuses when
`isFsr4Available()==0` (L212); saves state `getState` L231; `selectProvider(provider)` L248 with
return value discarded at this ref (newer revisions add a `!= 1` refusal —” different file);
forces FG off for off-windows (L249); restore `setState(savedBackend, savedMode, savedFsr4)` L300.
Manual-trigger capture works from Bypass boot (availability = static conditions OR probe-not-
attempted, `upscaler_backend.cpp` isFsr4Available chain). Live proof this session: two manual
captures ran FG-off on the deployed binary, `capture_end ... state restored`, no fault lines.

## F8 —” Census DEV-gated branch lines (re-verification for plan inventory)

`git show HEAD:src/context_census.cpp` (branch `perf/fsr4-memo-on-45@f9321a5` lineage), re-grepped
2026-12-19: `devMode && wantUpscale` upscale-evaluated fallback at L6119; `s_native_src_log ==
~0ull` native-src logging throttle at L13127. Implication: plan inventory's census citations are
verified against the base ref, matching the plan's evidence rule.

## F9 — Offline execution results (T0–T5, 2026-12-19, card run)

Measured this session (all gates observable in banked artifacts):
- **T0** GOOD snapshot `work\edpe-test\builds\GOOD-20261219-flipoff\` + `hashes.txt`; 8/8 files
  snapshot==live, D3D12Core == pin `9e47f236...c25bb9`.
- **T1** hookbench built from `origin/feat/hookbench@96f9142` worktree, NMake +
  `-DEDPE_BUILD_PROBES=ON`; `--version` exit 0. (Ninja not installed on this rig; NMake per
  AGENTS.md.) `external/imgui` submodule must be initialized.
- **T2a** system baseline (no run-dir dxgi.dll): mixed med 1.339 ms, `"proxy":false`,
  `dxgi=System32/dxgi.dll`. **T2b** deployed dxgi.dll + `--require-edpe 1`: exit 0,
  `"proxy":true`, and the handshake DOES fire under hookbench — edpe.log shows
  "EDPE debug: edpe_debug.dll loaded (developer test build)" + per-second module markers.
  T4 is therefore a REAL A/B, not a no-op control (principle-4 open question resolved).
- **T3** `run.ps1 -Builds a4a8b59,db72d53,486fefc -Rounds 3 -SwitchBuilds @() -Jitter 0`:
  EDPE mixed-frame overhead **0.286 / 0.286 / 0.294 ms** (spread 0.006/0.031/0.023);
  per-call draw ~1.2 ns, map ~100 ns, sampler ~5.4 ns, rt ~74 ns. All build deltas within
  spread → **no first-bad candidate, T6 bisect skipped**. failures.txt absent (jitter pinned 0
  as planned; no exit-5 events).
- **T4** DEV=1 vs DEV=0, same dxgi.dll `2b47551533ef`, edpe_debug.dll present both arms,
  `--require-edpe 1 --jitter 0`, 3 rounds each: mixed delta **−0.008 ms** (DEV=1 not slower),
  within spread at every phase → offline DEV cost below noise floor. In-game DEV cost remains
  U1's question.
- **T5/V2** rows + artifacts banked: harness commit `6f9be37`, csv 444→446 lines.
- **V1** full build exit 0; ctest 38/39 — `upscaler_dejitter` fails (FSR SDK quality check,
  StepEdge span at 128x128; pre-existing on this rig, unrelated to the hookbench tool).

## F10 — U1 in-game DEV=0 capture: no measurable DEV cost (2026-12-19)

`Deploy -Ref 486fefc -NoDev` file delta vs the GOOD snapshot was exactly: `edpe_debug.dll` +
`edpe_debug.ini` removed, `DEV=1→0`; dxgi.dll stayed the pinned `2b475515...` binary, FFX +
D3D12Core pins unchanged. User-launched session (pid 21300), harness Collect ran the self-tests:
**10 passed, 0 failed**; FSR4 steady med **5.72–5.73 ms** vs banked DEV=1 arm **5.68 ms**
(≈1%, within scene variance); settle-after-stress 5.66/6.23 med/p99; 0 WARN/ERROR/revert lines;
skip streaks only in menu (end L1052), camera commits advancing after. Combined with T4
(offline −0.008 ms, within spread): **DEV=1 + edpe_debug.dll costs nothing measurable
offline or in-game.**

Gap recorded honestly: no new PresentMon flip timeline for the DEV=0 session — the Capture
button lives in the debug module (removed by design), so flip evidence for that session is
log-side only (0 reverts, reconstruction alive). The U2 soak on the GOOD set carries the
DEV=1 timeline coverage.

**Restore hazard (measured):** `edpe-test.ps1 Restore` restores the `LATEST.txt` backup
(`20261219-013000` = the bad-era `db72d53` binary + its ini) — it re-deployed the
flip-on-era dll. Recovery: manual copy from `builds\GOOD-20261219-flipoff` (8/8 hashes
re-match, DEV=1, flip=0). Rule for future deploys: after any Deploy/Restore cycle, re-verify
live hashes against the GOOD snapshot before trusting the folder.

## F11 - flip-revert mechanism reproduced game-free (hookbench churn arms, 2026-12-19)

Ten diff-catalog findings eliminated by evidence, the failure chain CONFIRMED offline:
Cobra's borderless mode churn (SetFullscreenState FALSE/TRUE pair) leaves the swapchain in a
state where ResizeBuffers fails 0x887A0001 at the PLATFORM level (reproduces with system dxgi,
EDPE absent). EDPE's flip recovery always calls exactly that resize (needsResizeAfterFullscreen),
always dies, and permanently abandons flip -> reconstruction starvation. Bitblt+churn stays clean
because nothing forces a resize there (workaround A's real mechanism). Sanitize rewrites proven
live and correct. Full evidence: flip-diff-catalog.md + hookbench-churn-results.md (arms 1-24),
same folder. Bench flags committed on hookbench branch feat/hookbench-churn @ 45167c9.

## Plan drift (for owner revision; plan NOT edited here)

1. Principle 4 originally claimed the host loads the debug dll on file existence independent of
   DEV, and that a "dll-removed" arm measures load cost —” refuted by F1 (load happens only behind
   the DEV gate). FIXED in plan during review rounds 4-6; card matches corrected text.
2. Principle 7 / inventory implied Deploy could reintroduce `[Latency]` keys ("can reintroduce") —”
   F6 shows Deploy writes no `[Latency]` key at all; risk is yes/no answered NO. Plan principle 7
   wording ("can reintroduce") overstates; reconcile softens to "audited: does not".
3. T1 originally omitted `-DEDPE_BUILD_PROBES=ON` in the configure line —” F4 confirms it is
   required; fixed during review (plan now spells the full configure line).
4. V1 ctest gate was flagged vacuous-risk by card review r1 —” F4 shows `replay_parse_test` is
   always registered, so the gate is non-vacuous; card's two-branch wording kept anyway (cheap).

## Open

Measured answers:
- Q5 (Deploy `[Latency]` rewrite): **No** —” F6, exact lines recorded.
- Spread floor (Q4): still unmeasured until T3 runs (per plan).

Still open:
- Q1/Q2: per-phase overhead + build delta (T2/T3).
- Q3: DEV cost offline (Q3a: does the handshake even fire under hookbench —” T2b) and in-game (U1).
- Q6: `-NoDev` file delta beyond debug module/ini + DEV=0 (U1 pre-check; F6 shows the DEV write,
  remaining file operations unverified).
- Q7: whether "much better" survives quantification (U2 vs bad-era rows).

