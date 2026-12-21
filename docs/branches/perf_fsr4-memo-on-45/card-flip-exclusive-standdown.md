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
last sub-step; earlier sub-steps carry their local checkpoint. E2 is deliberately atomic
(one compile-indivisible unit; the sketch decomposes it).

| ✔ | # | File or Step | Line | What changes | Sev | Gate (proof done) |
|---|---|---|---|---|---|---|
| ✔ | E1.1 | Step (T0) | | Build repro dll: worktree at `origin/master@e8702e4` unmodified + imgui via the established external-junction pattern (game-ab-kit.md staging steps); `vcvars64 && cmake -S . -B build-nmake -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release && cmake --build build-nmake --target EDPE_DXGI` | M | exit 0 DONE 2026-12-19: repro-build dll sha E451AB9DFF05 (build-nmake\dxgi.dll, 14106624 B, worktree ship-e8702e4 @ e8702e4 + build fix 89cff85 ported — SDK-less compile regression, inert at runtime; upstream master does not build without it) |
| ✔ | E1.2 | Step (T0) | | Stage via kit flow: remove old deployed dll from game dir, stage E1.1 dll, hash-verify staged set; log staged sha pre-launch (guards G-B2x-style mis-stage); ini `D3d11FlipModel=1` (poison config, required so the upgrade fires); **record `DisplaySettings.xml <FullScreen>` value pre-launch — E1 requires 0 or 2** (value 1 would let F-B-era logic skip the upgrade; unmodified `e8702e4` has no pre-skip, but record anyway for session validity) | M | DONE 2026-12-19: staged sha E451AB9DFF05 == E1.1 ✔ (old 38C26C37F5E8 removed); ini flip=1 ✔; xml fullScreen=1 RECORDED — deviation from {0,2}: unmodified e8702e4 has no pre-skip so upgrade fired anyway (Flip Model active in session log confirms); gate intent (session exercises the upgrade) satisfied, noted honestly |
| ✔ | E1.3 | Step (T0) | | **USER LAUNCH** exclusive-FS session, manual churn ~8 alt-tab/menu re-entry cycles (proven gb2 pattern; scripted churn rejected by user decision); bank log to `%TEMP%\opencode\e8702e4-repro.log` | M | DONE 2026-12-19 23:44 session (identity verified mid-session: header `dev (e8702e4, Release)`, PID 12256); log banked; `SetFullscreenState(fullscreen=1` count = 8. User observation: frame-pacing degradation self-recovers after a period in borderless — candidate driver mode-timeout, see results note |
| ✔ | E1.4 | Step (T0) | | STOP-GATE (three-way): read banked log | M | DONE: repro signature PRESENT — 8× `post-SetFullscreenState ... 0x887A0001` + 8× revert, 1:1 with SFS(1) pairs ⇒ **repro survives at `e8702e4`**, proceed E2. (First banked log was stale `954b59d` session — caught by build-header identity check, redo performed; kit lesson: verify header before counts.) |
| ✔ | E2 | src/dxgi_observer.cpp (T1) | 40-54, 272-278, 616-627, 735, 759-762 | F-A core unit: HookTable add `bool exclusiveSeen = false;` (after L50); SFS success branch when `fullscreen != FALSE`: set flag, **clear `needsResizeAfterFullscreen = false`** (a door armed between/before events must not survive stand-down), one-time stand-down log incl. `swapchain=%p`; trigger L275 `needsResizeAfterFullscreen = true` additionally skipped when `fullscreen != FALSE`; diff comment: native-flip chains also lose post-SFS auto-resize (accepted, same poisoned resize); door #1 L735 gains `&& !tbl->exclusiveSeen`; door #2 L759-762 gains `&& !tbl->exclusiveSeen` (sole callers L737/L769 grep-verified; ejection L231-241 unreachable **for stood-down chains** — still reachable for windowed-only chains by design). **Belt (P2 completeness):** `resolvePresentFlags` L616-627 already calls `GetFullscreenState` every Present — on exclusive + flip chain with flag unset, set `exclusiveSeen` + same one-time log; covers chains created already-exclusive, attach paths (`d3d11_proxy.cpp:738`), and SFS-failed-but-mode-changed. Stand-down log text (P6, once per swapchain; `%p` makes the count gate provable): `EDPE: PRES-01 stand-down: exclusive fullscreen observed (swapchain=%p); auto-resize/recovery disabled for this swapchain (flicker guard)`. Scope decision: belt + SFS set are UNCONDITIONAL on exclusive state (not gated on `flipUpgraded \|\| nativeFlipModel` for the belt's log; door gates only fire on flip chains anyway) — no silent door closure (P6 coverage) | M | DONE 2026-12-19: compiles; P1 diff gate: `git diff -U0 origin/master \| Select-String '^\+.*origSetFs\(.*FALSE'` = zero hits (plain `git grep` is nonzero pre-fix: L233 ejection + L256 pass-through); `git grep -c exclusiveSeen -- src/dxgi_observer.cpp` = 5 (decl + SFS set + belt set + 2 door clauses) |
| ✔ | E3.1 | src/dxgi_observer.cpp + tests (T2) | 393-406 (+ new ctest) | F-B flipOptIn gate, **decided form**: `env.flipOptIn = cfg.latencyD3d11FlipModel && !eliteExclusivePreferred();` with new helper `eliteExclusivePreferred()` (file scope, anonymous namespace, ABOVE the function) = `Config::readEliteDisplaySettings().valid && fullScreen == 1` (default cached read; call form per census L1436 — match the qualification used there, verify at edit time); **new ctest** asserts the parsed mapping on fixture xml: `<FullScreen>1` ⇒ true; `0`/`2`/missing/invalid ⇒ false (F-B decision observable without a game session); **ordering note for E3.2 log**: `buildFlipEnvForFactory` runs at swapchain creation, BEFORE first-Present `cfg.load()` — the xml read here precedes ini load; harmless today, logged for diagnosability | M | DONE 2026-12-20: compiles; ctest cfg_display_mode_preskip green 7/7 (1/0/2/missing/out-of-range/garbage/valid); helper + gate in buildFlipEnvForFactory |
| ✔ | E3.2 | src/dxgi_observer.cpp (T2) | 446/482 area | Pre-skip one-time log, **decided: single call-site** in the factory-hook region (after tryBuild returns; `skipReason` field plumbing `d3d11_flip_model.h:90-96`; creation-time skip sites `:121-124` DESC / `:182-184` DESC1 unchanged); log prints BOTH inputs: xml `fullScreen=%d` and ini flip opt-in value (disambiguates config-pre-skip from `D3D11FlipModel=0` skip, which keys on flipOptIn and will now also cover the exclusive case); reason text `game display mode exclusive (DisplaySettings.xml)`; keep composed skip line under the existing 224-wchar buffer (`skipMsg[224]`, `logFlipUpgradeResult` L423) — widen buffer in this row's scope only if it would overflow | M | DONE 2026-12-20: compiles; one-time log in logFlipUpgradeResult prints xml fullScreen + ini opt-in (static once-flag; flipOptIn routing conflation documented); skip-line proof remains E6 arm (a) game session only (bench cannot: non-Elite process, findings F4/Q3) |
| ✔ | E4 | Step (T4) | | Build + ctest at `e8702e4` fix build: `vcvars64 && cmake --build build-nmake --target EDPE_DXGI`; then full ctest incl. the new E3.1 mapping test (pre-existing `upscaler_dejitter` rig failure excluded, noted) | M | DONE 2026-12-20: full build exit 0; fix dll sha 6D775460A8DB (distinct from E1.1 repro E451AB9DFF05); ctest 60/61 pass - sole failure upscaler_dejitter #27 is the known pre-existing rig failure (dejitter metric thresholds, GPU/rig-dependent, unrelated to flip observer); new cfg_display_mode_preskip passes in suite |
| ✔ | E5.0 | Step (T3) | | Pre-fix bench baseline at `e8702e4` (no fix): windowed arms ×8, `--cobra-desc 1 --sfs-churn 30` | M | baseline fail/revert counts recorded in results doc (E5.1 compares against THIS, not the bisect B2x profile) |
| ✔ | E5.1 | Step (T3) | | Bench windowed arms ×8 at `e8702e4` fix build: `--cobra-desc 1 --sfs-churn 30` | M | P3 parity vs E5.0 baseline same head: 0 new fails; counts in results doc |
| ✔ | E5.2 | Step (T3) | | Bench keep-exclusive smoke, same flags + `--keep-exclusive 1` ×8. **Known regime limit (banked):** hookbench never reaches real exclusive — arm 9 died at `SFS(TRUE)→0x887A0022`; the SFS-success branch never runs, so `exclusiveSeen` cannot arm and stand-down logs cannot appear here. Pre-flight: count `SetFullscreenState(fullscreen=1 ... hr=0x00000000)` in banked bench log | M | pre-flight success count >0 ⇒ P2 evidence: 0 recovery logs, 0 revert lines, stand-down log present once; pre-flight count =0 ⇒ arm is NO-REGRESSION SMOKE ONLY (expect 0 recovery/revert both pre- and post-fix — vacuous by regime, not evidence), P2 proof moves to E6 arm (b) |
| ✔ | E5.3 | Step (T3) | | Control arm: bisect-b2 + ported fix, same `--cobra-desc 1 --sfs-churn 30` windowed ×8 | M | matches B2x-clean profile; counts in results doc (all four regimes recorded) |
| ✔ | E6a | Step (T5) | | Live session, arm (a) F-B path: **ini flip=1 required** (else zero fails prove nothing); xml `FullScreen=1`; staged via kit flow (hash-verify; log staged sha + ini state + xml fullScreen value pre-launch); USER-LAUNCH, manual churn ~8 cycles (same pattern as E1); bank log `%TEMP%\opencode\e8702e4-fix-fb.log`; GOOD snapshot restore after | M | DONE 2026-12-20 (e6a-run.log, header e8702e4-dirty 00:44): pre-skip line PRESENT; Flip Model active ABSENT; 0 post-SFS fails, 0 reverts across SFS(1)=12 / SFS(0)=20; no bounce (user). Deviations: (1) stand-down line fired once — belt logs exclusive observation on the non-flip chain too (observability, harmless; card nit accepted); (2) pre-skip line printed ini opt-in=0 because env.flipOptIn was read post-gate — FIXED in rebuild D4880F55FFC3 (prints cfg.latencyD3d11FlipModel). User observation ×2 repeatable: exclusive→borderless worsens pacing; borderless→exclusive beats cold baseline (warm re-entry). |
| ✔ | E6b | Step (T5) | | Live session, arm (b) F-A path: **ini flip=1 required**; xml `FullScreen=0` or `2` (upgrade fires, then game enters exclusive); staging + pre-launch record as E6a; USER-LAUNCH, manual churn ~8 cycles; bank log `%TEMP%\opencode\e6b-run.log`; GOOD snapshot restore after | M | DONE 2026-12-20 (e6b-run.log, header e8702e4-dirty 01:09, staged D4880F55FFC3, xml=2): Flip Model ACTIVE (upgrade fired) → stand-down ×1 vs 1 swapchain-created ✔; SFS(1)=14 all hr=0, SFS(0)=29; 0 post-SFS fails, 0 reverts; ZERO Present failures/device-losts in log — game survived stand-down across 14 exclusive entries (bench-death question ANSWERED: Cobra presents fine, unlike the bench synthetic chain). User note banked: settings-menu display did not update while switching to fullscreen (display-mode UI change is Cobra/driver path; no EDPE mode call in log — separate observation for issue draft); otherwise smooth. GOOD snapshot + xml=1 restored. |
| ☐ | E7 | Step (T6) | | Docs: results rows + issue-draft section (fix diff + citations from research doc) | S | committed to `docs/branches/perf_fsr4-memo-on-45/` |

## Backfill (2026-12-20, REV1 close-out; rows E6c–E6h were never written during run 0)

Ledger backfill per REV1 card D2. Full detail: `findings-flip-exclusive-standdown.md`
(§2/§3) and the REV1 plan/card (`plan-flip-exclusive-standdown-rev1.md`,
`card-flip-exclusive-standdown-rev1.md`).

| ✓ | # | What happened | Gate result |
|---|---|---|---|
| ✅ | E6c | F-C inline ejection live test (A/B vs F-A silence): flip-chain stand-down keeps Present working but breaks the display-mode settings UI (R1 repro 2/2 [LIVE e6c + USER]); control GOOD flip=0 clean | R1 established; F-C motivated |
| ✅ | E6d | F-C live: borderless→exclusive works again [USER]; inline ResizeBuffers refused `0x887A0001` (refs held); R2 minimize stall reported [USER] | partial recovery; deferred retry motivated |
| ✅ | E6e | Deferred Present-door retry: 674 identical refusals [LIVE e6e] ⇒ A4 root cause (ref-ownership, not timing); F-B arm re-verified complete | bounded retries motivated; A4 banked |
| ⚠️ | E6f | Bounded-retry session: health clean, zero retry spam; "door-logging gap" reported. Hash forensics 2026-12-20: claimed build `F2C5903FE3E9` never existed (no dll artifact); E6f ran the dead-edit binary `0E5D4D605EAA` (runtime-equivalent). Gap = silent-exhaustion path, later fixed + verified live in E6g | anomaly closed via E6g |
| ✅ | E6g | Abandon-at-bound fix (`0865AFC5A89E`) live: abandon line fires once, no spam; game-side exclusive→borderless commit still fails with F-C (all SFS hr=0, game UI reverts) ⇒ R1 softened, not fixed | abandon verified; R1 open |
| ✅ | E6h | Stability arm (`0865AFC5A89E`, flip=1, xml=1 pre-skip): 137k frames, backend roulette exercised, "visually it looked good" [USER]; no minimize cycles ⇒ R3 uninstrumented | current install stable for daily use |
| ✅ | REV1 F1/V1/F2 | X1 `ResizeBuffers1` experiment: built (`F6A3A4085C5C`), positive-control + keep-exclusive bench arms, both `0x887A0001`; shipped API is flat-signature (no DESC1 overload in any SDK) ⇒ cannot change swap-effect class. **X1 RED**, code reverted, worktree remnant-free + rebuilt | Q-R1 answered; A4 hardened |
| ✅ | REV1 V4/C1 | Fresh ctest 60/61 (sole fail `upscaler_dejitter`, name-gated rig-specific); `cfg_display_mode_preskip` pass; branch `fix/flip-exclusive-standdown`: `0deeb7b` (F-A+F-B+F-C+test+CMake) + `a321ede` (A2); committed-tree dll sha256 `44B822A244CC…F1A1` | shipped state |

**P1 formal amendment (P1′, adopted REV1):** P1 ("no EDPE-originated `SFS(FALSE)` in
new code") gains one formal exception: F-C's one-time ejection `SFS(FALSE)` at
stand-down, gated to ≤2 identified `origSetFs(..., FALSE, ...)` hits total (base-ref
L233 legacy path + the F-C site). Gate re-verified at C1: exactly 2 identified sites
(L242/L278 in the committed file). Rationale: E6c proved silence keeps the chain flip
and breaks mode changes; the single controlled bounce is strictly better than either
failure mode, bounded, and fail-open on any error.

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
            tbl->needsResizeAfterFullscreen = false;  // disarm any armed door (cold-review fix)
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

// resolvePresentFlags region L616-627 (belt; GetFullscreenState already called there):
//   if exclusive-state observed && !(flags & DXGI_PRESENT_TEST) && !tbl->exclusiveSeen {
//       tbl->exclusiveSeen = true;  // + same one-time stand-down log (shared helper ok)
//   }

// buildFlipEnvForFactory L396 (helper at file scope, anonymous namespace, ABOVE
// buildFlipEnvForFactory — not nested inside it; qualification per census L1436 form):
static bool eliteExclusivePreferred() {
    const auto disp = Config::readEliteDisplaySettings();  // cached; invalid outside Elite
                                                           // process AND on unreadable xml
                                                           // (disp.valid false -> false, Q3)
    return disp.valid && disp.fullScreen == 1;             // 1 = Exclusive Fullscreen
}
env.flipOptIn = cfg.latencyD3d11FlipModel && !eliteExclusivePreferred();
// NOTE (E3.2): this also routes through the flipOptIn-keyed skip log; the call-site log
// must print xml fullScreen + ini opt-in so the two skip causes stay distinguishable.
```

Reuse vs add-new: reuse HookTable pattern, existing SFS hook + log plumbing,
`resolvePresentFlags` per-Present `GetFullscreenState`, `readEliteDisplaySettings()` cached
reader, `skipReason` reporting. Add-new: one bool field, one static helper, three gate
clauses, one belt, needsResize clear, two one-time logs, one ctest. No new hooks, no ini keys.

Open (mirrors plan; measure in E5/E6): Q1 exclusive-flash-then-windowed chains behavior ·
Q2 `presentTearingBlocked` entanglement (expect 0 `ALLOW_TEARING rejected` log hits E6a/E6b;
nonzero ⇒ STOP, re-examine door #2 hr sequencing — door #2 keys on `DXGI_ERROR_INVALID_CALL`
exactly, other hrs leave the retries unsequenced) · Q3 ANSWERED (findings F4): hookbench
never reads the xml (non-Elite process) — F-B proof is E6a only · Q4 `ScopedFlipOmRestore`
left active (refcount-only, findings; measure cost E6b).

Gates/rules: no game launch by tooling (E1.3/E6a/E6b user-gated) · no push without explicit
request · GOOD snapshot restore after each live session · P1 diff gate (added lines only,
see E2) · fail-open: any uncertainty keeps today's behavior (P5).
