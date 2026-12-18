# V1/V2/V3 record (run r20261218-114644)

## V1 — full-gate build (`build-merge-full`)
- Staged `external/ffx-sdk` (robocopy from deploy worktree; header present gate True). Agility already present.
- Configure: `cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DEDPE_REQUIRE_FSR4=ON` → exit 0. In-run proof lines: `-- FSR 4: enabled (FidelityFX upscaler headers and signed upscaler DLL found)`; cache `EDPE_REQUIRE_FSR4:BOOL=ON`; `EDPE_ENABLE_FFX_FG=1` appears 102× in build.ninja.
- First build exit 0 (188/188) but version baked as `"dev"` — merged CMakeLists reads `$CACHE{EDPE_VERSION}` with no default (F1 note). Reconfigured `-DEDPE_VERSION=0.10.0-fsr4-memo`, rebuilt exit 0; ASCII literal `0.10.0-fsr4-memo` verified inside `dxgi.dll`. **Effective merged version recorded: `0.10.0-fsr4-memo`** (fork convention: deploy driver builds without the define → `dev`; prior fork build.txt labels were commit-based).
- V1 gate: **PASS** (build exit 0; version + FSR4 option line recorded).

## V2 — SDK-less build (`build-merge-sdkless`)
- Machine has NO NGX/Streamline SDK (findings-fix F3: never existed here); plain configure leaves `EDPE_ENABLE_NGX`/`EDPE_ENABLE_STREAMLINE` undefined — the exact v0.9.1 regression config (proven by 89cff85 message + fix-slfg-guard-1776 card).
- Configure exit 0; define-count check: NGX=0, STREAMLINE=0 in build.ninja. Build **exit 0 (188/188)**.
- Merged-file grep gate: decl line **735** < guard **737**.
- V2 gate: **PASS** — decl-before-guard placement compiles SDK-less at v0.10.0; necessity of the carried fix under upstream structure is decided here as sufficient (no SDK-less break observed).

## V3 — ctest (full suite, `build-merge-full`)
- `ctest -N`: **Total Tests: 60** (prior 51 → +9; ~8 estimate was non-gating). Names recorded `ctest-list.txt`/`ctest-names.txt`.
- Family substrings vs `-N` list: pacing_arbitration, perf_overlay_metrics, sl_pcl_telemetry, station_motion, waitable_swapchain, frame_limiter — each exactly 1 test, all PASSED in full run.
- Full suite `ctest --output-on-failure` → exit 8; summary: `98% tests passed, 1 tests failed out of 60`; FAILED block = only `26 - upscaler_dejitter (Failed)` → failure set == {upscaler_dejitter} ✅ (`v3-full-suite.txt`).
- Double proof (commands via .bat wrapper — see trap note): exclusion run `ctest -E "^upscaler_dejitter$"` → **exit 0**, `100% tests passed out of 59` (`v3-exclusion.txt`); direct run `ctest -R "^upscaler_dejitter$" --output-on-failure` → **exit 8**, `***Failed` (`v3-dejitter-direct.txt`).
- Dejitter failure signature (strip = frozen harness list; keep `-> FAIL` lines): baseline == postmerge, both exactly:
  - `-> FAIL: StepEdge(+jit) span exceeded 0.25`
  - `-> FAIL: Static 0.45px thin line flickered (span=0.1049, rms=0.0422)`
  MATCH ✅ (byte-identity informational only per plan Task 3).
- **Trap discovered (record for executor hygiene):** PowerShell single quotes inside `cmd /c "…"` do NOT protect `^` — `-R '^upscaler_dejitter$'` reached ctest mangled → "No tests were found!!!" with exit 0 (false PASS). All ctest regex runs in this run use `.bat` wrappers with double-quoted regex. The earlier `excl-exit=8` was the same mangling (regex matched nothing, full suite ran).
- V3 gate: **PASS**.
