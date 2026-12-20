# Findings — flip-min-repro (code read)

**Ref:** pinned shas `v0.9.1=4e7d904`, `fe83017`, `96d374c` (per plan header), read via
`git show <sha>:<path>` into temp copies, not working tree.

## F1 — `96d374c`'s SFS hook is entangled with LatencyManager; clean cherry-pick onto b1 is impossible

Evidence (`git show 96d374c:src/dxgi_observer.cpp` L251–277):
`observedSetFullscreenState` pre-forwards to `FrameLimiter::invalidateDisplayRefresh()`,
`LatencyManager::onResizeOrFgTransition()`, `s_resetPacingQpc`; `observedRelease` calls
`LatencyManager::shutdown()`. None exist at `fe83017` (LatencyManager arrives in `79aadd1`,
one of the 5 intervening commits). Symbol check on temp copies: `kSetFullscreenState` =
0 matches at fe83017, 4 at 96d374c.
Implication: plan Q2 answered pre-T4 — expect heavy manual resolve. The plan's contingency
label applies: B2 = "`96d374c` + minimal required context" (the LatencyManager/FrameLimiter
call sites, stubbed or minimally present), claim is `96d374c`-centric, not alone.

## F2 — the needsResize trigger is exactly one statement, cleanly gatable for B2x

Evidence (`git show 96d374c:src/dxgi_observer.cpp` L269–273): the only set-true site is
inside `if (SUCCEEDED(hr))` guarded by `(flipUpgraded || nativeFlipModel) && resizeGen
unchanged`. T5a's env gate wraps one assignment. Confirms card sketch placement.

## F3 — recovery calls `UiOnResize`/`ContextCensusOnResize`/`FgRuntime::onResize`, all present at fe83017

Evidence: symbol counts on temp copies — `UiOnResize` 1, `ContextCensusOnResize` 1,
`FgRuntime` 6 at fe83017. Only `ScopedInternalOmBypass` (census bypass, added by 96d374c
itself in `context_census.h/.cpp`) is new — carries with the cherry-pick. So B2's required
context is narrow: FrameLimiter/LatencyManager call sites only.

## F4 — `nativeFlipModel` flag exists at 96d374c (F-6.1 blast radius ships with this commit)

Evidence: L270 condition `(tbl->flipUpgraded || tbl->nativeFlipModel)`. B2 therefore tests
both upgraded and native chains, matching the game's post-upgrade state. No plan change;
arm results should record which case `--cobra-desc` produces (upgraded, expected).

## Plan drift (for owner revision; plan NOT edited here)

1. Q2 ("does the cherry-pick apply cleanly") is answered before execution: NO — F1.
   Plan's Fix-surface contingency sentence anticipated it; card T4a should pre-declare the
   stub-vs-minimal decision rule (adopted into card T4a during reconcile).

## Open

- Measured: none yet (no builds run; this doc is pre-execution code read).
- Unresolved: Q1, Q3, Q4 stand as planned. New: none beyond F1's stub decision, which
  T4a records per hunk.

## F5 — execution record (T4): cherry-pick conflicts + resolve as applied

Conflicts: 5 in src/dxgi_observer.cpp + 1 in tests (test additions call the 1e2822c
5-param sanitize signature -> test kept at b1-head). Resolutions (commit 9f539f8):
- H1 HookTable: kept `needsResizeAfterFullscreen`, dropped `presentTearingBlocked` (1e2822c).
- H2/H3 observedResizeBuffers(+1): took 96d post-call handling (needsResize clear,
  resizeGen++, fail log); omitted the pacing 3 sites; ResizeBuffers1 observed path
  DROPPED (not hooked at b1 — kResizeBuffers1 slot does not exist there).
- H4 present-side: kept OM restore + INVALID_CALL recovery retry; omitted
  `LatencyManager::onPrePresent` + tearing-blocked retry (1e2822c).
- H5 observeSwapChain: kept kSetFullscreenState install + native-flip detection; omitted
  resolvedBuffers/presentTearingBlocked. Added `isFlipSwapEffect` helper (96d added it in
  flip_model.h; auto-merge dropped the hunk region it lived in).

B2 survivor signature matches bad-era exactly (51× post-SFS `0x887A0001` per survivor);
0 revert lines because the bench window is windowed — the SFS(FALSE) fallback branch
requires exclusiveFs, a game-only path.

## Execution results (T2–T4, 2026-12-19)

B0 (v0.9.1 `4d341f1` + inert build fix): 0 recovery-fails, survival matches control —
prediction exact. B1 (+fe83017): upgrade fires with flip=1 ini (default was 0 at that
commit), 0 recovery-fails across 16 logs, survival identical to B0 — prediction exact.
B2 (+96d374c manual): survivor shows the bad-era signature every cycle — minimal toxic
pair CONFIRMED on a v0.9.1-derived build. Details: hookbench-churn-results.md ladder
table (hashes + counts).

## F6 — T5 execution: B2x fix candidate validated (2026-12-19)

Suppress gate (`EDPE_SUPPRESS_AUTO_RESIZE=1`, commit 954b59d) at the sole
needsResizeAfterFullscreen=true site: env=1 → 0 recovery-fails ×8, suppress log fires
once per run, survivor completes 107 churn calls clean (B1-like). Unset spot runs ×2
reproduce B2 exactly (survivor 51 fails, no suppress log). Causal loop closed from the
EDPE side: removing one trigger assignment removes the whole failure; keeping it
restores the failure. Fix candidate = re-armable stand-down equivalent (never call the
poisoned resize; wait for Cobra's own resize).
