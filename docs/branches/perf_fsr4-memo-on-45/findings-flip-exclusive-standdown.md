# Findings — flip-exclusive-standdown (code read)

**Ref:** `origin/master@e8702e4` (per plan header), read via `git show`, not working tree.

## F1 — Both poison doors + ejection verified exhaustively at base ref
`tryRecoverFlipSwapChainAfterFullscreen` definition `src/dxgi_observer.cpp:192`; call sites
exactly L737 (door #1, `needsResizeAfterFullscreen` check L735) and L769 (door #2, Present
`DXGI_ERROR_INVALID_CALL` check L759). Ejection `origSetFs(swap_chain, FALSE, nullptr)`
L233 inside block L231-241. Implication: plan F-A's two `&& !tbl->exclusiveSeen` clauses +
trigger-skip L275 close every reachable path; no third caller exists. Plan holds.

## F2 — Trigger-skip on exclusive entry also silences native-flip chains (accepted)
L274 gate covers `flipUpgraded || nativeFlipModel`; the plan's trigger-skip when
`fullscreen != FALSE` therefore removes post-SFS auto-resize for native-flip chains too.
Accepted in plan (same poisoned resize; research doc E1 winit #3124 AMD flip insistence).
Diff comment mandated (card F1b).

## F3 — No creation-time signal for future exclusive intent
At `buildFlipEnvForFactory` (`src/dxgi_observer.cpp:393-406`) only ini + OS/Wine/tearing
inputs exist; chain desc is windowed at creation (Cobra creates windowed, enters exclusive
via SFS seconds later). Confirms plan's two-layer design: F-B config pre-skip is advisory
(P4), runtime `exclusiveSeen` (F-A) is the only guarantee. Plan holds.

## F4 — DisplaySettings.xml reader exists and is already used per-frame-ish
`Config::readEliteDisplaySettings()` (`src/config.h:963+`, static, 250 ms throttle,
returns `{}` outside Elite process). Census calls it on resize paths with and without
`forceXmlRefresh=true` (`src/context_census.cpp:15804`, `:17146`, `:17187` →
`updateReconOutputResolution` L1434). Implication: F-B's cached default-arg read is cheap
(creation-time only, far off hot path) and the hookbench no-op (invalid outside Elite) is
inherent — Q3 answer: F-B NOT visible in hookbench; game session (T5) is its only proof.

## F5 — Stand-down log count: Elite has one tracked chain per session
All banked game logs show exactly one `swapchain created` line and one `PRES-01 active`;
card F3 gate (count == stood-down chains, expect 1) matches observed reality.

## Plan drift (for owner revision; plan NOT edited here)
1. Card V2 originally omitted `--sfs-churn 30` on the windowed arm (plan P3 names churn on
   both regimes). Fixed in card during review nit pass; plan unaffected.
2. Post-findings re-review (plan r2a1) found 4🔵 in the plan: E5 citation "E1–E6" → "E1–E5";
   L268-270 SFS-log citation grounded (swprintf+EdpeLog between call and success branch);
   "route B/weeks" → research §4 fix shape + author-attributed estimate; T2 gate rewritten
   (skip line = game-session-only proof per Q3/F4). All adopted in plan; card re-verified
   against base ref — no cascade. Note: r2a1 reviewer violated read-only and applied the
   E1–E5 edit itself; change matches the nit, kept.
3. Card restructured to a single execution-order table (E1–E7) at user request: old
   F1a-F1d/F3 → E2, F2a/F2b → E3, V0→E1, V1/V3→E4, V2→E5, V4→E6, V5→E7. Row-id refs in
   this doc's earlier sections (F1b, F3, V2, V4) refer to the pre-restructure card;
   mapping per this item.

No other drift: every plan citation re-verified at base ref this read.

## Open
- Q1 (exclusive-flash-then-windowed): still measure in V2 keep-exclusive arms; code read
  cannot decide (behavior depends on Cobra's real SFS pattern; banked logs show pairs, not
  one-shot flashes).
- Q2 (tearing-retry entanglement): measure in V4 — count `ALLOW_TEARING rejected` log line
  (expect 0).
- Q3 — **answered by F4**: hookbench never reads the xml (non-Elite process); F-B proof is
  game-session only.
- Q4 (`ScopedFlipOmRestore`): left active per plan default; cost measurement stays in V4
  (perf overlay); code read shows capture/restore is refcount-only work, no GPU stall.
