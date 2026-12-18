# Findings — v0.10.0-merge-plan (code read)
**Ref:** `v0.10.0` (=5530f52), `a4a8b59`, probe tree `a3ff811`; read via `git show` with python utf-16 decode (PowerShell redirect re-encodes and shifts lines — root cause of two earlier wrong claims).

## F1 — v0.10.0 guard at :735 is the NAMED STREAMLINE guard (earlier "anonymous/zero-directives" claim REFUTED)
`v0.10.0:src/nvidia_sl_fg_backend.cpp` (2036 lines, python-decoded): 22 directives containing `EDPE_ENABLE_STREAMLINE`; :735 and :1841 both read `#if defined(EDPE_ENABLE_STREAMLINE) && EDPE_ENABLE_STREAMLINE`. Implication: no unread-guard open question; merge resolution needs no condition-text discovery.

## F2 — hasCachedDlssgOpts placement both refs
`v0.10.0:src/nvidia_sl_fg_backend.cpp:749` = `bool hasCachedDlssgOpts = false;` (declaration, inside :735 guard); :1850 `impl_->hasCachedDlssgOpts = false;` inside `if (impl_->initialized)` of `setDlssgPreset()`, inside guard per stack walk. Ours `a4a8b59:src/nvidia_sl_fg_backend.cpp`: decl :733 outside guard (opens :735), all uses guarded. SDK-less breakage at v0.10.0 UNPROVEN; Task 3 build gate decides.

## F3 — Ours-only census markers confirmed; probe merge converts ALL upstream store sites
- `v0.10.0:src/context_census.cpp` (python-decoded): `scene_map_target_valid` count 0, `census strong ref` count 0; six bare `scene_map_target.store(` sites (:7272 :9362 :11330 :11657 :17481 :18471).
- Probe `a3ff811:src/context_census.cpp` (19389 lines): `scene_map_target_valid` ×11 (:2049 :7286 :9331 :9342 :9393 :11206 :11373 :11381 :11720 :17544 :18539), `census strong ref` ×4 (:7277 :9384 :11364 :11711), bare store count 0.
- `a0af653` stat: touches `src/context_census.cpp` only → no overlap with upstream telemetry files; "not upstreamed" = the census strong-ref memo.
Implication: Task 2 gate counts (11 / 4 / 0) are checkable literals; both markers are F1-survival discriminators.

## F4 — Flip-model enforcement read site measured
`v0.10.0:src/dxgi_observer.cpp:791` `env.flipOptIn = cfg.latencyD3d11FlipModel;`; :793 waitable opt-in gated on same flag. Kill-switch `[Latency] D3D11FlipModel=0` acts at flip-env setup, not merely config load.

## F5 — Version + FFX FG cites
`v0.10.0:CMakeLists.txt:7-8` cache var `EDPE_VERSION` → `EDPE_BUILD_VERSION`; :234 compile definition `EDPE_VERSION="${EDPE_BUILD_VERSION}"`. FFX FG define `EDPE_ENABLE_FFX_FG=1` at `v0.10.0:CMakeLists.txt:316`. `external/ffx-sdk` NOT tracked at v0.10.0 or a4a8b59 (local staging only); local readme: "AMD FSRT SDK 2.4.0".

## F6 — Deploy D3D12Core.dll hash vs fetch pin (mechanism corrected)
`a4a8b59:tools/fetch_fsr4_runtime.py:96-104`: `AGILITY_SHA256` (:56) verifies the downloaded **nupkg package bytes** (`hashlib.sha256(package)` :99-100); the extracted member `build/native/bin/x64/D3D12Core.dll` (:57/:104) gets NO digest check. Live game-folder measurement 2026-12-17: deployed dll hash = `9e47f236…`, numerically equal to the :56 pin. Equality is empirical (banked), not script-enforced; Task 4 re-measures via `Get-FileHash` and treats mismatch as stop-and-investigate. (Supersedes earlier wording "verifies the extracted D3D12Core.dll digest" — wrong.)

## F7 — Merge-base tag attribution + guard-move provenance
`git tag --points-at 2c5bf33` → `v0.9.0` (merge-base is the v0.9.0 tag commit, not v0.9.1; v0.9.1 = 4d341f1, in our history via merge `bab8e62`). Guard-move commit: `89cff85` "fix(streamline): move hasCachedDlssgOpts out of Streamline guard for SDK-less builds (v0.9.1 regression)", author DoctyrEvil, 2026-12-17, touches `src/nvidia_sl_fg_backend.cpp` +2/−1.

## F9 — Deploy driver has NO F1–F4 gate labels; flip-model LOG literals identified
`tools/edpe_debug/edpe-test.ps1` (GPU_Performance_Analysis, HEAD): grep `F[0-9]` → 2 unrelated hits (UTF8Encoding :202, F5-menu text :440). Build identity = `builds\<sha7>\build.txt` `commit=<sha7>` (`Resolve-Sha` :205-207 truncates to 7 chars; `build.txt` written :348 with commit/name/hook/built). Flip-model LOGGED literals at v0.10.0: `EDPE: PRES-01 D3D11 Flip Model … active (buffers=…, tearing=…, waitable=…)` (`v0.10.0:src/dxgi_observer.cpp:429`), `EDPE: PRES-01 D3D11 Flip Model … skipped/fallback: <skipReason>` (:424), skipReason `D3D11FlipModel=0` (`v0.10.0:src/d3d11_flip_model.h:106`, :167). Struct fields `flipOptIn`/`nativeFlipModel` are never logged. Implication: card V4/V5 gates rewritten to these observables; plan Task 4 "F1–F4 labels" claim corrected.

## F8 — Earlier wrong claims (record, do not repeat)
1. "Guard bug NOT fixed upstream / unguarded :1850" — wrong (inner-guard keying + decode artifact).
2. "ZERO STREAMLINE directives / anonymous guard :735" — wrong (PowerShell `show > file` produced a truncated/misdecoded copy; python decode shows 22 directives).
Rule adopted (plan principle 6): UTF-16 source citations only from python-decoded dumps.

## Plan drift (applied during reconcile)
1. L60 🔴: `scene_map_target_valid` relabeled ours-only discriminator (F3).
2. :1841/:735 texts recorded; "anonymous guard" open question deleted (F1).
3. Probe-tree line numbers replaced with python-decoded counts/lines (F3); old a3ff811 line cites (:4097/:14553/…) were decode artifacts, superseded.
4. Kill-switch enforcement point cited (F4).
5. FFX FG + version cites added; ffx-sdk untracked noted (F5).
6. Deploy gate: independent `Get-FileHash` re-measure, driver labels not trusted alone (F6).
7. "not upstreamed" scoped to census memo; telemetry overlap ruled out by a0af653 stat (F3).

## Open
- SDK-less build break at v0.10.0: unproven; Task 3 exit code decides.
- Necessity (not sufficiency) of the guard move at v0.10.0 layout: optional upstream-placement build.
- Win11-without-Agility FSR4: external docs only, unmeasured; refusal text (`v0.10.0:src/fsr4_logic.h:254`) already says "on older Windows" — no change unless measured.
- Real-merge census diff vs probe prediction (11/4/0): Task 2 measures.
- Exact ctest label names + count: Task 3 `ctest -N`.
- Live log literals (provider line, agility line, self-test PASS, flip-model status): first dump pins them.
