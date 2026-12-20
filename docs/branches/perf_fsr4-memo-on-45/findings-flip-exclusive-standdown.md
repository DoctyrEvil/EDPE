# Findings — flip-exclusive-standdown (code read)

**Ref:** `origin/master@e8702e4` (per plan header), read via `git show`, not working tree.

> **EXECUTION UPDATE 2026-12-20 (supersedes parts of this doc — read the addendum at the
> bottom first).** Everything below is the pre-execution code read and stays as history.
> Sections whose conclusions were falsified or superseded by live evidence are marked
> ~~STALE~~ inline; the addendum carries the verified results (E1–E6f, evidence classes).

## F1 — Both poison doors + ejection verified exhaustively at base ref
~~STALE (2026-12-20, E6c): closing the doors is NOT sufficient.~~ A chain left in
FLIP_DISCARD after exclusive entry (pure F-A silence) breaks the game's display-mode
settings UI (repro 2/2, E6c + E6b user reports; clean on GOOD bitblt chain, flip=0).
The F-A design became F-A + F-C controlled ejection; see addendum A5–A8.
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
~~STALE (2026-12-20, E3/E6a): a creation-time signal DOES exist~~ —
`DisplaySettings.xml <FullScreen>` (read by F-B's `eliteExclusivePreferred()`): mode 1
means the game will enter exclusive via SFS shortly after creation, so F-B pre-skip is
more than "advisory" in practice: E6a live session (daily exclusive config) proved the
chain is never created and 12 exclusive entries run with zero fails. Caveat kept: the
signal is user-preference, not app intent (Cobra can still SFS from mode 0/2), so F-A
remains the runtime guarantee. Two-layer design stands; layer-1 strength upgraded.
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
Held at execution: E6a/E6b/E6d/E6e/E6f all show exactly one `swapchain created` + one
stand-down. Confirmed, not stale.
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
~~STALE (2026-12-20): all four questions answered by execution; answers folded into the
addendum below.~~ Kept for provenance:
- Q1 (exclusive-flash-then-windowed): still measure in V2 keep-exclusive arms; code read
  cannot decide (behavior depends on Cobra's real SFS pattern; banked logs show pairs, not
  one-shot flashes). → **A4/A6: Cobra fires SFS pairs; keep-exclusive regime kills the
  bench synthetic chain, not the game (E5.2 vs E6b).**
- Q2 (tearing-retry entanglement): measure in V4 — count `ALLOW_TEARING rejected` log line
  (expect 0). → **Answered: zero occurrences in all fix-session game logs (E6a–E6f).**
- Q3 — **answered by F4**: hookbench never reads the xml (non-Elite process); F-B proof is
  game-session only. → **Confirmed by E6a (game-only proof).**
- Q4 (`ScopedFlipOmRestore`): left active per plan default; cost measurement stays in V4
  (perf overlay); code read shows capture/restore is refcount-only work, no GPU stall.
  → **No regression signal in E5 bench parity (P3 pass); left as-is.**

---

# Addendum — execution findings 2026-12-19/20 (E1–E6f)

Evidence classes: **[LIVE]** game session, banked log in `%TEMP%\opencode\`;
**[BENCH]** hookbench arm; **[CPU]** ctest; **[USER]** operator observation.
Ship base `origin/master@e8702e4`; fix dll lineage: repro `E451AB9DFF05` → F-A/F-B
`6D775460A8DB` → log-fix `D4880F55FFC3` → F-C inline `0AC3EE5BB0AD` → bounded-retry
`F2C5903FE3E9`.

## A1 — Repro survives at ship head [LIVE e8702e4-repro.log]
Unmodified `e8702e4` + ini flip=1: 8× SFS(1) → 8× post-SFS ResizeBuffers `0x887A0001` →
8× borderless revert. Flicker bug is live at the ship target, upstream has no fix
(re-verified 2026-12-20: 68 upstream commits since `e8702e4`, zero touch PRES-01/flip).

## A2 — `e8702e4` does not compile SDK-less [CPU]
`hasCachedDlssgOpts` sits inside the Streamline guard (v0.9.1 regression fixed on a fork
branch by `89cff85`, never merged upstream). One-line move ported into the ship diff.
Upstream finding for the issue draft.

## A3 — F-A + F-B gates green pre-live [CPU/BENCH]
ctest 60/61 (sole fail = known `upscaler_dejitter` rig threshold, unrelated); new
`cfg_display_mode_preskip` 7/7 [CPU]; bench windowed parity ×4 vs pre-baseline ×4,
B2x control ×4 clean [BENCH].

## A4 — Bench keep-exclusive regime is regime-limited, and diagnostic [BENCH]
keep-exclusive arms: stand-down fires, EDPE behaves (0 fails/0 reverts), but the bench
process dies exit 10 — Present `0x887A0001` after stand-down on the *synthetic* chain.
The real game does NOT (A6). Reading: only the app that owns back-buffer refs can keep
a poisoned flip chain alive; Cobra does, hookbench doesn't.

## A5 — F-B pre-skip is a complete fix for exclusive-preferring users [LIVE e6a-run.log]
xml=1 daily config: pre-skip line, no chain created, 12 exclusive entries, 0 fails/0
reverts, no bounce [USER]. Belt logs one stand-down line on the non-flip chain
(observability, accepted deviation). Repeatable pacing observation ×2 [USER]:
exclusive→borderless degrades pacing; borderless→exclusive beats cold baseline (warm
display-mode re-entry).

## A6 — Stand-down survives real exclusive churn [LIVE e6b-run.log]
xml=2, upgrade fired, stand-down ×1: 14 exclusive entries all `hr=0`, zero fails/reverts/
Present-failures/device-losts, clean 204k-frame session. Bench-death question answered:
Cobra presents fine after stand-down.

## A7 — REGRESSION found: stood-down flip chain breaks display-mode UI [LIVE e6c + USER]
Same config as E6b, Settings mode-switch attempt: display stops updating correctly (repro
2/2). GOOD dll flip=0 control session switches modes cleanly ×3 [LIVE good-modeui-run.log].
Mechanism (hypothesis, driver-internal so unverifiable from logs): DXGI mode changes are
not supported on flip-model chains; pre-fix EDPE accidentally kept chains bitblt via the
eject-recovery. F-C (one-time `SFS(FALSE)` ejection at detection) added: partial fix
[USER E6d] — borderless→exclusive works again; **minimize after ejection stalls display
updates (renders, presents not shown)** — flip+minimized on this AMD driver.

## A8 — Ejection resize is unreachable: ResizeBuffers always refused [LIVE e6e + BENCH]
Inline ejection resize at detection: `0x887A0001`. Deferred retry at Present-door (after
overlay back-buffer release): 674 retries, all `0x887A0001` [LIVE e6e-run.log]. Bench
control: bisect-b2 never resizes (legacy-ejects at creation) — no counterexample exists.
Root cause: Cobra holds back-buffer refs permanently; no third-party timing can satisfy
D2's resize duty. Effect-class change APIs checked: `IDXGISwapChain5`/ChangeBackBufferDesc
**do not exist** (dead end, edit reverted); remaining candidate: `ResizeBuffers1`
(slot 39) with a flip→bitblt desc — untested. Bounded retries (16) + single abandon line
in `F2C5903FE3E9` [BENCH verified no spam].

## A9 — Open anomalies
- E6f game session armed deferral but logged zero deferred lines while bench logs them at
  the same door position — Present-path reachability of the door in-game unresolved;
  benign for behavior (resize would have failed anyway per A8), must be explained before PR.
- E6c/E6d/E6f rows were never added to the card (F-C line invented mid-execution);
  backfill pending with E7 close-out.
- F-C current-code state: ChangeBackBufferDesc edit must be reverted to the bounded-retry
  variant before any further session (worktree↔deployed consistency).

## A10 — Disposition snapshot (2026-12-20)
Reachable best on this driver: F-B pre-skip (complete, exclusive users) + F-A stand-down
(flicker kill) + F-C `SFS(FALSE)`-only ejection (partial mode-UI recovery, minimize-stall
risk while chain stays flip). Full bitblt recreation from injected code appears impossible
(A8); upstream issue draft should carry A1–A9. FSR4-with-fix test still not run.
