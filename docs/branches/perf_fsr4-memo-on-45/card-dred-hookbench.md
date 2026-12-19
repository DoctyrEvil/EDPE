# Card — dred-hookbench: quantified perf diagnostics

**Branch:** `perf/fsr4-memo-on-45` · **Ref:** `origin/feat/hookbench@96f9142` (tool); archives by sha.
**Scope:** offline hookbench sweeps → in-game confirmations → preservation snapshot. No product code.
**Plan:** `C:\Users\maros\.opencode\plan\dred-hookbench.md` (blocker-clean r12/r13/r14, nits fixed
through r14). **Evidence:** harness repo
`GPU_Performance_Analysis` commits `96eccc5`/`7b222ad`/`3ce1008`; branch doc
`docs/branches/perf_fsr4-memo-on-45/flip-revert-rearm.md`.

## Goal

Numbers for three claims: (1) build-vs-build EDPE CPU hook cost across `a4a8b59`→`db72d53`→`486fefc`;
(2) DEV=1 + `edpe_debug.dll` cost, offline and in-game; (3) the known-good flip-off file set is
snapshotted, hash-pinned, and reproducible.

## Principles (same numbering as plan)

1. Offline tier-1 only; any `-DrawHooks`/`-Tier2` in a command = scope violation.
2. Overhead = proxy − system; system baseline re-run per build.
3. Delta significance = round spread (median + max−min, `summarize.py`).
4. DEV A/B one binary; in-game activation log-proven, offline handshake UNMEASURED until T2 checks it.
5. In-game tests user-launched only; never start ED.
6. Every hookbench invocation `--preset day` (preset-less crashes 0xC0000005 on this driver);
   `-Preset ''` banned (run.ps1 forwards empty, `:566`/`:809`).
7. Preservation snapshot before any further deploy; V0 audits Deploy's ini writes first.

## Steps

| ✔ | # | File or Step | Line | What changes | Sev | Gate (proof done) |
|---|---|---|---|---|---|---|
| ☐ | T0 | `work\edpe-test\builds\GOOD-20261219-flipoff\` | | Copy live `dxgi.dll`, `edpe.ini`, `edpe_debug.ini`, `edpe_debug.dll`, `D3D12\D3D12Core.dll`, `amd_fidelityfx_*.dll` from game dir + write `hashes.txt` (sha256+size) | M | every hashes.txt line re-matches live game folder; D3D12Core == pin `9e47f236fd...c25bb9` |
| ☐ | V0 | `git show fork/tools/edpe-debug:tools/edpe_debug/edpe-test.ps1` | | ANSWERED (findings F6): Deploy writes DEV/EnableProfiler/Upscaler/FrameGeneration keys only, no `[Latency]` write — regression risk to `D3D11FlipModel=0` = NO; row kept as verification record | M | findings F6 lines cited (L529-533, L541-547; 0 Latency hits) |
| ☐ | T1 | worktree at `origin/feat/hookbench@96f9142` | | `cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release -DEDPE_BUILD_PROBES=ON` then `cmake --build build-ninja --target hookbench` | M | `hookbench.exe --version` exit 0; T2 arm(b) shows `"proxy":true` (gate note: no duplicate run) |
| ☐ | T2a | bench dir, NO run-dir dxgi.dll | | `hookbench.exe --preset day` → system32 fallback baseline; record medians | M | exit 0; medians recorded |
| ☐ | T2b | bench dir + deployed dxgi.dll + `edpe_debug.dll` beside it + hand-staged ini DEV=1 (exact keys per plan T2; `DepthStencilTracking=0` vs template default 1) | | `hookbench.exe --preset day --require-edpe 1`; check edpe.log (beside `--out`, exe dir if in-place) for exact line "EDPE debug: edpe_debug.dll loaded (developer test build)" (`fork/tools/edpe-debug:...debug_hook.cpp:174`) | M | exit 0 + `"proxy":true`; load yes/no recorded → sets T4 mode (real vs no-op control) |
| ☐ | T3 | `run.ps1 -Builds a4a8b59,db72d53,486fefc -Rounds 3 -SwitchBuilds @() -Jitter 0` | | Tier-1 sweep, default phases `mixed,draw,map,sampler,rt`, system baseline per build; explicit `-SwitchBuilds` skips the auto fp split (`run.ps1:367`); `-Jitter 0` because jitter-1 rounds exit 5 on these archives (export check hb-cpp L1326-1332, failures.txt only; baseline configs sweep jitter 0 regardless, `run.ps1:549`); game CLOSED (measured behavior: run.ps1 refuses while Elite runs, `run.ps1:207`) | M | `summarize.py` table: per-build proxy−system overhead + spread, baseline present |
| ☐ | T4 | manual per-config runs (run.ps1 writes DEV=0 into every build-staged ini, `:348`) | | arm1 ini DEV=1 / arm2 ini DEV=0, same dxgi.dll + edpe_debug.dll beside it, `--preset day --require-edpe 1 --jitter 0` x3 rounds each; if T2b showed no load, run once as recorded no-op control | M | dxgi.dll hash identical both arms + `"proxy":true` every run; per-arm medians+spread; DEV delta vs spread stated |
| ☐ | T5 | `python tools\results_add.py add` (harness repo) | | One row for Sweep A, one for Sweep B: medians, spread, verdict vs principle 3 | M | `git log` shows both commits; results.csv line count +2 |
| ☐ | T6 | `bisect-run.ps1 -Metric <phase> -Threshold <median+spread>` | | ONLY if a T3/T4 delta > spread; bisect between bounding shas | C | bisect log names first-bad commit or declares no candidate |
| ☐ | U1 | game folder, user launches | | `-NoDev` deploy of same 486fefc; user settles same scene as the banked `20261219-112648-perf_fsr4-memo-on-45@486fefc` capture; manual Capture button; Collect | U | U1 capture: flip 100% + unshown <5% (chosen bound; banked = 0.0%); med/cadCV delta vs banked capture stated; GOOD snapshot restored after |
| ☐ | U2 | game folder, user launches | | GOOD-snapshot set, 60+ min flight + FS toggles; Collect; log triage | U | Gate: 0 PRES-01/revert lines AND reconstruction alive to exit AND camera commits advancing (pid-2088 signature); WARN/ERROR count reported, not gated |
| ☐ | U3 | game folder, user launches (optional) | | Captures at FsrVelocityFactor 0.50 vs 1.00, same scene | O | paired capture folders banked or row marked skipped-by-choice |
| ☐ | V1 | build + ctest (hookbench worktree) | | `cmake --build build-ninja` then `ctest --test-dir build-ninja --output-on-failure`; ctest is an AGENTS.md-prescribed addition beyond plan T1 | M | build exit 0; ctest either reports >0 tests run with exit 0, or "no tests were found" recorded (vacuous case documented, not passed silently) |
| ☐ | V2 | harness repo commit | | results rows + analysis outputs committed (append-only csv via results_add.py only) | M | `git status` clean; commit sha recorded |

Sev: M = mandatory, C = conditional, U = user-launched, O = optional-by-choice.

## Engine sketch

None — no product code changes; tool built from existing branch source.

## Reuse vs add-new

- **Reuse:** hookbench tool as-is (`run.ps1`, `summarize.py`, `bisect-run.ps1`); archives
  `builds\{a4a8b59,db72d53,486fefc}` — dxgi.dll sha256 pins: a4a8b59=`c6aa4e0c...`,
  db72d53=`584b6208...`, 486fefc=`2b475515...` (== deployed, hash-verified today);
  `edpe-test.ps1` Deploy/Collect/Restore;
  `analyze_capture.py --timeline`; `present_mode_timeline.py`; `results_add.py`.
- **Add-new:** GOOD snapshot dir + hashes.txt; T4 manual arm staging (run.ps1 cannot do DEV=1);
  banked hookbench rows.

## Open

Per plan §Open questions: per-phase overhead numbers; db72d53−a4a8b59 delta vs spread;
DEV cost offline+in-game; spread floor; ~~Deploy `[Latency]` behavior~~ ANSWERED (V0/F6: no);
`-NoDev` file delta (U1 pre-check); whether "much better" survives quantification (U2).

## Gates/rules

- Never launch Elite; game must be CLOSED for T1–T4 (measured refusal, `run.ps1:207`; see T3 row).
- Never hand-edit results.csv (append-only hook); always `results_add.py add`.
- No push anywhere without explicit request.
- `--preset day` on every invocation (principle 6).
- Any `-DrawHooks`/`-Tier2` appearing in a command line = stop, scope violation (principle 1).
- After U1: restore from GOOD snapshot before ending the session.
