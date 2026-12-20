# Card — flip-exclusive-standdown (PRES-01 stand-down on exclusive fullscreen)

**Branch/base:** `origin/master@e8702e4` · **Scope:** EDPE D3D11 flip observer only ·
**Plan:** [flip-exclusive-standdown.md](file:///C:/Users/maros/.opencode/plan/flip-exclusive-standdown.md) (derived copy `plan-flip-exclusive-standdown.md`) ·
**Evidence:** [flip-exclusive-research.md](flip-exclusive-research.md),
[hookbench-churn-results.md](hookbench-churn-results.md), banked `gb2-run.log` / `gb2x-v2-run.log`

Goal: EDPE never originates a display-mode change on a flip chain that entered exclusive
fullscreen; recovery/resize attempts stop permanently for that chain (flicker + doomed-resize
elimination), while windowed-only chains keep full PRES-01 behavior.

Principles (same numbering as plan): P1 no EDPE-originated `SFS(FALSE)` in new code ·
P2 permanent per-chain stand-down after exclusive entry · P3 windowed-only chains
unchanged · P4 config pre-skip advisory only · P5 fail-open never worse than today ·
P6 one-time stand-down log per swapchain.

Rows are in strict execution order: E1 is a stop-gate before any implementation; E2/E3
compile units end in their local gate (compiles + grep); cross-session proof lives only on
E5/E6/E7. Plan task refs in parentheses map to plan Tasks (T0–T6). Sub-steps (E1.x, E3.x,
E5.x) decompose multi-boundary rows: each is one checkbox; the parent gate lives on the
last sub-step; earlier sub-steps carry their local checkpoint.

| ✔ | # | File or Step | Line | What changes | Sev | Gate (proof done) |
|---|---|---|---|---|---|---|
| ☐ | E1.1 | Step (T0) | | Build repro dll: worktree at `origin/master@e8702e4` unmodified + imgui copy; `vcvars64 && cmake -S . -B build-nmake -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release && cmake --build build-nmake --target EDPE_DXGI` | M | exit 0; repro-build dll sha recorded in results doc |
| ☐ | E1.2 | Step (T0) | | Stage via kit flow: remove old deployed dll from game dir, stage E1.1 dll, hash-verify staged set; log staged sha pre-launch (guards G-B2x-style mis-stage); ini flip=1 stays (poison config) | M | staged dll sha == E1.1 sha; hash-verify line in log |
| ☐ | E1.3 | Step (T0) | | **USER LAUNCH** exclusive-FS session, manual churn ~8 alt-tab/menu re-entry cycles (proven gb2 pattern; scripted churn rejected by user decision); bank log after session | M | session log banked (e.g. `%TEMP%\opencode\e8702e4-repro.log`) |
| ☐ | E1.4 | Step (T0) | | STOP-GATE: read banked log | M | `post-SetFullscreenState ... 0x887A0001` + revert lines present ⇒ repro survives at e8702e4, proceed E2; clean ⇒ STOP, re-plan (do not implement) |
| ☐ | E2 | src/dxgi_observer.cpp (T1) | 40-54, 272-278, 735, 759-762 | F-A core unit: HookTable add `bool exclusiveSeen = false;` (after L50); SFS success branch set flag + one-time stand-down log incl. `swapchain=%p` when `fullscreen != FALSE`, and trigger L275 `needsResizeAfterFullscreen = true` additionally skipped when `fullscreen != FALSE`; diff comment: native-flip chains also lose post-SFS auto-resize (accepted, same poisoned resize); door #1 L735 gains `&& !tbl->exclusiveSeen`; door #2 L759-762 gains `&& !tbl->exclusiveSeen` (sole callers L737/L769 grep-verified; ejection L231-241 unreachable for stood-down chains). Stand-down log text (P6, once per swapchain; `%p` makes the count gate provable): `EDPE: PRES-01 stand-down: exclusive fullscreen observed (swapchain=%p); auto-resize/recovery disabled for this swapchain (flicker guard)`. Scope decision: flag set + log are UNCONDITIONAL on any successful exclusive entry (not gated on `flipUpgraded || nativeFlipModel`) — a native-flip-only or bitblt chain that enters exclusive is stood down too, and the log line records why (P6 coverage: no silent door closure) | M | compiles; P1 grep: diff adds zero `origSetFs(.*FALSE` hits; grep `exclusiveSeen` = decl + 3 gates/sets only |
| ☐ | E3.1 | src/dxgi_observer.cpp (T2) | 393-406 | F-B flipOptIn gate: new static helper `eliteExclusivePreferred()` (file scope, anonymous namespace, ABOVE the function) = `Config::readEliteDisplaySettings().valid && fullScreen == 1` (default cached read; analogous-not-identical to census L1436-1437); `buildFlipEnvForFactory` L396 becomes `env.flipOptIn = cfg.latencyD3d11FlipModel && !eliteExclusivePreferred();` | M | compiles standalone (no log dependency) |
| ☐ | E3.2 | src/dxgi_observer.cpp (T2) | 446/482 area | Pre-skip one-time log: existing skipReason plumbing (`d3d11_flip_model.h:90-96` field; creation-time sources `:121-124` DESC and `:182-184` DESC1 (windowed check L182, skipReason L184), both re-verified at e8702e4 — F-B sets flipOptIn=false upstream of both, so the new reason is its own check in BOTH tryBuild functions or logged at the single call site — pick one, note choice in diff): reason text `game display mode exclusive (DisplaySettings.xml)`; keep composed skip line under the existing 224-wchar skip buffer (`skipMsg[224]`, `logFlipUpgradeResult` L423) — widen buffer in this row's scope only if it would overflow | M | compiles; skip-line proof is E6 game session only (bench cannot: non-Elite process, findings F4/Q3) |
| ☐ | E4 | Step (T4) | | Build + ctest at `e8702e4` fix build: `vcvars64 && cmake --build build-nmake --target EDPE_DXGI`; then full ctest (pre-existing `upscaler_dejitter` rig failure excluded, noted) | M | build exit 0; fix-build dll sha recorded (distinct from E1.1 repro sha); ctest exit 0 except noted |
| ☐ | E5.1 | Step (T3) | | Bench windowed arms ×8 at `e8702e4` fix build: `--cobra-desc 1 --sfs-churn 30` | M | P3 parity vs pre-fix build same head: 0 new fails; counts in results doc |
| ☐ | E5.2 | Step (T3) | | Bench keep-exclusive arms ×8: same flags + `--keep-exclusive 1` | M | P2: 0 recovery logs, 0 revert lines, stand-down log present once; counts in results doc |
| ☐ | E5.3 | Step (T3) | | Control arm: bisect-b2 + ported fix, same `--cobra-desc 1 --sfs-churn 30` windowed ×8 | M | matches B2x-clean profile; counts in results doc (all three regimes recorded) |
| ☐ | E6 | Step (T5) | | Live game session (USER-LAUNCH ONLY, iron rule; GOOD snapshot restore after): fix dll **at e8702e4** + ini flip=1, staged via kit flow (hash-verify; log staged sha pre-launch), exclusive-FS session with **manual churn** (~8 cycles, same pattern as E1, sessions comparable) | M | 0 `post-SetFullscreenState`, 0 revert (vs E1 repro same head), stand-down log ×1 per stood-down chain (distinct `%p`; expect 1 for Elite), F-B skip line present when DisplaySettings.xml FullScreen=1, no borderless bounce (user eyes) |
| ☐ | E7 | Step (T6) | | Docs: results rows + issue-draft section (fix diff + citations from research doc) | S | committed to `docs/branches/perf_fsr4-memo-on-45/` |

Engine sketch (E2 core, signatures valid at base ref):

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
        // Trigger only on return-to-windowed. NOTE: the exclusive-entry branch above is
        // unconditional, so chains that ever saw exclusive are stood down below (doors
        // #1/#2) regardless of flip class - native-flip chains lose post-SFS auto-resize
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

Open (mirrors plan; measure in E5/E6): Q1 exclusive-flash-then-windowed chains behavior ·
Q2 `presentTearingBlocked` entanglement (expect 0 log hits E6) · Q3 ANSWERED (findings F4):
hookbench never reads the xml (non-Elite process) — F-B proof is E6 game session only ·
Q4 `ScopedFlipOmRestore` left active (refcount-only, findings; measure cost E6).

Gates/rules: no game launch by tooling (E1.3/E6 user-gated) · no push without explicit
request · GOOD snapshot restore after E6 · P1 grep gate: `git grep -n 'origSetFs(.*FALSE'`
diff adds zero new hits · fail-open: any uncertainty keeps today's behavior (P5).
