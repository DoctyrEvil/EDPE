# Card — flip-exclusive-standdown (PRES-01 stand-down on exclusive fullscreen)

**Branch/base:** `origin/master@e8702e4` · **Scope:** EDPE D3D11 flip observer only ·
**Plan:** [flip-exclusive-standdown.md](file:///C:/Users/maros/.opencode/plan/flip-exclusive-standdown.md) (derived copy `plan-flip-exclusive-standdown.md` lands at commit time) ·
**Evidence:** [flip-exclusive-research.md](flip-exclusive-research.md),
[hookbench-churn-results.md](hookbench-churn-results.md), banked `gb2-run.log` / `gb2x-v2-run.log`

Goal: EDPE never originates a display-mode change on a flip chain that entered exclusive
fullscreen; recovery/resize attempts stop permanently for that chain (flicker + doomed-resize
elimination), while windowed-only chains keep full PRES-01 behavior.

Principles (same numbering as plan): P1 no EDPE-originated `SFS(FALSE)` in new code ·
P2 permanent per-chain stand-down after exclusive entry · P3 windowed-only chains
unchanged · P4 config pre-skip advisory only · P5 fail-open never worse than today ·
P6 one-time stand-down log per swapchain.

| ✔ | # | File or Step | Line | What changes | Sev | Gate (proof done) |
|---|---|---|---|---|---|---|
| ☐ | F1a | src/dxgi_observer.cpp | 40-54 | HookTable: add `bool exclusiveSeen = false;` (after L50 `needsResizeAfterFullscreen`) | M | compiles; grep `exclusiveSeen` hits decl + uses only |
| ☐ | F1b | src/dxgi_observer.cpp | 272-278 | SFS success branch: when `fullscreen != FALSE` set `tbl->exclusiveSeen = true;` + one-time log (F3 text incl. `swapchain=%p`); trigger L275 `needsResizeAfterFullscreen = true` additionally skipped when `fullscreen != FALSE`; diff comment: native-flip chains also lose post-SFS auto-resize (accepted, same poisoned resize) | M | compiles; bench keep-exclusive run shows stand-down log once |
| ☐ | F1c | src/dxgi_observer.cpp | 735 | Door #1 condition gains `&& !tbl->exclusiveSeen` | M | compiles; grep shows clause present |
| ☐ | F1d | src/dxgi_observer.cpp | 759-762 | Door #2 condition gains `&& !tbl->exclusiveSeen` (sole callers L737/L769 grep-verified; ejection L231-241 unreachable for stood-down chains) | M | compiles; grep shows clause present |
| ☐ | F2a | src/dxgi_observer.cpp | 393-406 | `buildFlipEnvForFactory`: L396 `env.flipOptIn = cfg.latencyD3d11FlipModel && !eliteExclusivePreferred();` new static helper `eliteExclusivePreferred()` = `Config::readEliteDisplaySettings().valid && fullScreen == 1` (default cached read; analogous-not-identical to census L1436-1437) | M | compiles; skip line provable in V4 game session only (bench cannot: Q3 answered, findings F4) |
| ☐ | F2b | src/dxgi_observer.cpp | 446/482 area | Config pre-skip one-time log using existing skipReason plumbing (`d3d11_flip_model.h:90-96` field; creation-time sources `:121-124` DESC and `:182-186` DESC1, both re-verified at e8702e4 — F-B pre-skip sets flipOptIn=false upstream of both, so the new reason must be added as its own check in BOTH tryBuild functions or logged at the single call site): reason text `game display mode exclusive (DisplaySettings.xml)`; keep composed skip line under the existing 224-wchar skip buffer (`skipMsg[224]`, `logFlipUpgradeResult` L423) — widen buffer in this row's scope only if it would overflow | S | skip line in V4 game log when DisplaySettings.xml FullScreen=1 (bench cannot prove: non-Elite process, findings F4) |
| ☐ | F3 | src/dxgi_observer.cpp | 272-278 | Stand-down log (P6, once per swapchain), log itself includes the chain pointer (`swap_chain=%p`) so the count gate is provable: `EDPE: PRES-01 stand-down: exclusive fullscreen observed (swapchain=%p); auto-resize/recovery disabled for this swapchain (flicker guard)` | S | log line count == number of stood-down chains in V4 session (expect 1 for Elite; distinct %p values) |
| ☐ | V0 | Step | | Repro check at ship head: build `origin/master@e8702e4` unmodified (worktree + imgui copy; `vcvars64 && cmake -S . -B build-nmake -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release && cmake --build build-nmake --target EDPE_DXGI`), stage dll, USER-LAUNCHED exclusive-FS churn session | M | `post-SetFullscreenState ... 0x887A0001` + revert lines in log (repro survives at e8702e4); clean ⇒ STOP, re-plan |
| ☐ | V1 | Step | | Implement F1a-F3/F2a rows **at `e8702e4`** (ship target); build: `vcvars64 && cmake --build build-nmake --target EDPE_DXGI` | M | exit 0; dll sha recorded; P1 grep gate: diff adds zero `origSetFs(.*FALSE` hits |
| ☐ | V2 | Step | | Bench matrix at `e8702e4` fix build, both arms `--cobra-desc 1 --sfs-churn 30`: windowed arms ×8 (P3 parity vs pre-fix build same head: 0 new fails); same flags + `--keep-exclusive 1` arms ×8 (P2: 0 recovery logs, 0 revert lines, stand-down log present); control: bisect-b2 + ported fix, same `--cobra-desc 1 --sfs-churn 30` windowed ×8 vs B2x-clean profile | M | counts in results doc; all three regimes recorded |
| ☐ | V3 | Step | | ctest full (pre-existing `upscaler_dejitter` rig failure excluded, noted) | M | exit 0 except noted |
| ☐ | V4 | Step | | Live game session (USER-LAUNCH ONLY, iron rule; GOOD snapshot restore after): fix dll **at e8702e4** + ini flip=1, exclusive-FS churn script | M | 0 `post-SetFullscreenState`, 0 revert (vs V0 repro same head), stand-down log ×1, F-B skip line present, no borderless bounce (user eyes) |
| ☐ | V5 | Step | | Docs: results rows + issue-draft section (fix diff + citations from research doc) | S | committed to `docs/branches/perf_fsr4-memo-on-45/` |

Engine sketch (F1 core, signatures valid at base ref):

```cpp
// HookTable (after L50):
bool exclusiveSeen = false;

// observedSetFullscreenState, success branch (L272-278 becomes):
if (SUCCEEDED(hr)) {
    s_observedExclusiveFullscreen.store(fullscreen != FALSE, std::memory_order_release);
    if (fullscreen != FALSE) {
        if (!tbl->exclusiveSeen) {
            tbl->exclusiveSeen = true;
            wchar_t sdMsg[192]{};
            swprintf_s(sdMsg, L"EDPE: PRES-01 stand-down: exclusive fullscreen observed "
                       L"(swapchain=%p); auto-resize/recovery disabled for this swapchain "
                       L"(flicker guard)", swap_chain);
            EdpeLog(sdMsg);
        }
    } else if ((tbl->flipUpgraded || tbl->nativeFlipModel) && tbl->resizeGen == rzGenBefore) {
        // Trigger only on return-to-windowed. NOTE: chains that ever saw exclusive are
        // stood down below (doors #1/#2), so native-flip chains lose post-SFS auto-resize
        // too - accepted: that resize is the platform-poisoned call (research doc E1/E2).
        tbl->needsResizeAfterFullscreen = true;
    }
}

// present tail L735: if (tbl->needsResizeAfterFullscreen && !tbl->exclusiveSeen && ...)
// present tail L759: if (result == DXGI_ERROR_INVALID_CALL && !tbl->exclusiveSeen && ...)

// buildFlipEnvForFactory L396 (helper at file scope, anonymous namespace, ABOVE
// buildFlipEnvForFactory — not nested inside it):
static bool eliteExclusivePreferred() {
    const auto disp = edpe::Config::readEliteDisplaySettings();  // cached; invalid outside
                                                                 // Elite process AND on
                                                                 // unreadable xml (disp.valid
                                                                 // false -> helper false, Q3)
    return disp.valid && disp.fullScreen == 1;                   // 1 = Exclusive Fullscreen
}
env.flipOptIn = cfg.latencyD3d11FlipModel && !eliteExclusivePreferred();
```

Reuse vs add-new: reuse HookTable pattern, existing SFS hook + log plumbing,
`readEliteDisplaySettings()` cached reader, `skipReason` reporting. Add-new: one bool
field, one static helper, three gate clauses, two one-time logs. No new hooks, no new
files, no ini keys.

Open (mirrors plan; measure in V2/V4): Q1 exclusive-flash-then-windowed chains behavior ·
Q2 `presentTearingBlocked` entanglement (expect 0 log hits V4) · Q3 ANSWERED (findings F4):
hookbench never reads the xml (non-Elite process) — F-B proof is V4 game session only ·
Q4 `ScopedFlipOmRestore` left active (refcount-only, findings; measure cost V4).

Gates/rules: no game launch by tooling (V4 user-gated) · no push without explicit request ·
GOOD snapshot restore after V4 · P1 grep gate: `git grep -n 'origSetFs(.*FALSE'` diff adds
zero new hits · fail-open: any uncertainty keeps today's behavior (P5).
