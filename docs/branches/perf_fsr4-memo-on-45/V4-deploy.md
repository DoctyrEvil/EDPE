# V4 record — dev deploy of merge `5b0ed84` (run r20261218-114644)

Driver: `C:\Users\maros\Development\GPU_Performance_Analysis\tools\edpe_debug\edpe-test.ps1`, repo HEAD `9fc2191` at run start; driver harness fixes made THIS run (see "Harness fixes" below) — record post-fix revision: `git -C GPU_Performance_Analysis log -1 --format=%h -- tools/edpe_debug` (pending commit).

Command: `Deploy -RepoDir C:\Users\maros\.local\share\opencode\worktree\0d4df1\swift-squid -Ref 5b0ed84bebec86605102b1e5c10727287e23feeb -Force` → **exit 0**.
- 7-char form recorded: `5b0ed84` (driver `Resolve-Sha` → `rev-parse --short=7`).
- Archive: `work\edpe-test\builds\5b0ed84\build.txt` = `commit=5b0ed84 | name=perf/fsr4-memo-on-45 | hook=standard | built=2026-12-18T13:26:04` (fresh, this run).
- Deploy banner target: `c:\program files (x86)\steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64`; backup taken `work\edpe-test\game-backup\20261218-132604`.
- Deployed `dxgi.dll` size 14,175,232 mtime 2026-12-18T13:25:32. NOTE (per card): no gate hashes deployed `dxgi.dll` bytes — build identity is driver-attested via build.txt only.
- Dll resolution BEFORE hashing: `Get-ChildItem <target> -Recurse -Filter D3D12Core.dll` → exactly ONE hit: `...\elite-dangerous-odyssey-64\D3D12\D3D12Core.dll` size 4,533,296.
- `Get-FileHash` (lowercase): `9e47f236fd3244ad88443a61f7d549eced052b42cb9bd78bbeb35a5918c25bb9` == expected. Package-pin-vs-dll EMPIRICAL equality (findings F6), NOT a derivation. Gate: **PASS**.
- Driver banner confirms `Backend=FSR4 Mode=Performance`.

## F6 — V4 row banked
- Pre-count `baseline/results.csv` = 436 (re-measured at row, constant not trusted); `results_add.py add` → "added 1 row", post-count = **437**, delta 1; re-run rejected "already exists" (idempotent). Row: method=deploy-gate, build=`5b0ed84 (merge v0.10.0, perf/fsr4-memo-on-45)`, option="FSR4 Quality deploy dev-build -Force". X finalizes after V5 (expect 2).

## Harness fixes made this run (GPU_Performance_Analysis, tools/edpe_debug)
1. `apply_hook.py` — 3 anchors drifted at v0.10.0 (upstream moved code): ui.cpp ResetRenderState anchor (show_flash_box block inserted), ui.cpp early-return if-line (`!show_flash_box` added to condition), dxgi_observer ResizeBuffers anchor (flip-model sanitize lines inserted before UiOnResize; two identical bodies → signature line included for uniqueness). All 14 anchors verified count==1 against merged blob via AST-extracted anchor checker.
2. `edpe-test.ps1` §4c — replaced `--rerun-failed --exclude-regex` with full-suite `-E '^upscaler_dejitter$'` exclusion run: ctest 4.4.4 + MSVC multi-config CTestTestfile made `--rerun-failed` mis-select (ran motion_gpu while reporting #26 dejitter; reproduced 3×, deterministic). Direct must-fail `-R` proof kept unchanged.
3. `edpe-test.ps1` §4c — `$ErrorActionPreference='Continue'` around the three bare ctest calls: PS 5.1 turned ctest's stderr line `Errors while running CTest` into a NativeCommandError that aborted the script mid-tolerance-path (exit 1, no archive). Exit codes decide; preference restored to Stop after.
Tolerance semantics unchanged: sole tolerated failure = `upscaler_dejitter`, proven deterministically failing on this hardware (user-confirmed 2026-12-18: "known test failure on this hardware, consistent, can be ignored").

## Deploy-run internal test proof (mirrors V3)
- Full suite in driver build: `98% tests passed, 1 tests failed out of 60`, FAILED block = only `26 - upscaler_dejitter (Failed)`.
- `[TEST] sole failure is known deterministic GPU-tolerance failure upscaler_dejitter - tolerated` printed; exclusion+direct double proof executed by driver.

## Upstream check (user request)
`origin/master` @ `e8702e4` = v0.10.0 + 2 release-tooling commits (Nexus uploads). No fix for hook anchors or dejitter exists upstream; drift cause is on master too. No merge taken.
