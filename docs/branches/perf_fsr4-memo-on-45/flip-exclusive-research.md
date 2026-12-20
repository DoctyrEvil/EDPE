# Flip Model × Exclusive Fullscreen — Research & Best Practice (2026-12-19)

Purpose: authoritative background for the upstream issue on EDPE PRES-01 + exclusive
fullscreen flicker. Companion evidence: `hookbench-churn-results.md` (ladder B0/B1/B2/B2x
+ live game A/B), `flip-diff-catalog.md` (mechanism), `game-ab-kit.md` (execution record).

## 1. Problem statement (measured, this rig)

Rig: RX 7900 XTX, Win10 19045, driver 32.0.32029.2010, Elite Dangerous (Cobra D3D11).

- EDPE PRES-01 upgrades Cobra's bitblt swapchain (DISCARD/1, created **windowed**) to
  FLIP_DISCARD/2 + tearing at creation. Upgrade is legal only windowed; the flip_model.h
  eligibility check skips already-exclusive chains (`exclusive fullscreen (Windowed==FALSE)`).
- Cobra enters exclusive via `SetFullscreenState(TRUE)` seconds later. Flip chain becomes
  dead weight during gameplay; every alt-tab/menu re-entry (`SFS(FALSE)→SFS(TRUE)`) then
  triggers EDPE's 96d374c recovery → `ResizeBuffers` → **`0x887A0001`
  (DXGI_ERROR_INVALID_CALL), every time** → EDPE's own fallback calls `SetFullscreenState
  (FALSE)` ("reverted to Borderless") → user-visible flicker: EDPE forces a windowed
  transition mid-play that neither the game nor the user requested.
- Live game, v0.9.1-derived ladder builds: 7–8 fail+revert per ~5-min session, 1:1 with
  SFS re-entry pairs (`gb2-run.log`, `gb2x-v2-run.log`). Suppressing the needsResize
  trigger alone does NOT stop it in exclusive mode: a second entry point (Present →
  INVALID_CALL → recovery retry) still hits the poisoned resize. Bench (windowed, never
  real exclusive) never exercises door #2 — bench regime was too weak.
- Cobra never calls `ResizeBuffers` on the tracked chain (zero observed in any game log).

## 2. Microsoft documentation (canonical rules)

| # | Source | Rule (verbatim where quoted) |
|---|--------|------------------------------|
| D1 | [For best performance, use DXGI flip model](https://learn.microsoft.com/ms-my/windows/win32/direct3ddxgi/for-best-performance--use-dxgi-flip-model) | "After calling SetFullscreenState, the application must call ResizeBuffers before Present." (rule 3); buffer count ≥2; back buffer re-bind after Present |
| D2 | [IDXGISwapChain::SetFullscreenState](https://learn.microsoft.com/en-us/windows/desktop/api/dxgi/nf-dxgi-idxgiswapchain-setfullscreenstate) | "For the flip presentation model, after you transition the display state to full screen, you must call ResizeBuffers to ensure that your call to IDXGISwapChain1::Present1 succeeds." |
| D3 | [Swap Chains (D3D12, applies to D3D11 flip)](https://learn.microsoft.com/en-us/windows/desktop/direct3d12/swap-chains) | "applications must call ResizeBuffers after transitioning between windowed and full-screen modes (D3D11 flip-model swap chains have the same restrictions)." SFS "do[es] not change the set of app-visible buffers" |
| D4 | [DXGI Best Practices](https://learn.microsoft.com/en-us/windows/win32/direct3darticles/dxgi-best-practices) | App owns mode transitions; `ResizeTarget` before `SetFullscreenState`; recreate/resize on every transition; create windowed + let user flip via SFS (D2 note) |

Consequences:
- **Flip model in exclusive fullscreen IS supported** — 96d374c's intent (resize after
  SFS) is doc-correct. The feature is not the bug; the failure of the mandatory resize
  call is.
- Cobra (native bitblt) legally skips the resize — why it survives churn untouched.
- A third party (EDPE) that upgrades a chain to flip **imposes the D1–D3 resize duty
  nobody fulfils**: Cobra won't resize (it doesn't know), EDPE's resize fails.

## 3. Third-party reports with our exact signature

| # | Source | Finding | Match to ours |
|---|--------|---------|---------------|
| E1 | [winit #3124](https://github.com/rust-windowing/winit/issues/3124) | Exclusive fullscreen crashes with flip-mode surfaces; "flip mode on the driver level" (AMD) named as untrustworthy | AMD + flip + exclusive; same stack class |
| E2 | [MS Q&A: alt+enter D3D12](https://learn.microsoft.com/en-us/answers/questions/814050/alt-enter-to-fullscreen-w-d3d12-works-only-after-m) | First `ResizeBuffers` after SFS returns OK, then **Present fails INVALID_CALL** until a second transition | our silent door #2 (Present→INVALID_CALL→recovery) |
| E3 | [NVIDIA dev forums: UE5 + Streamline DLSS-G](https://forums.developer.nvidia.com/t/ue-5-8-2-d3d12-streamline-dlss-g-editor-crashes-in-resizebuffers-with-dxgi-error-invalid-call-when-minimized/381531) | Injected overlay/feature stack + minimize/resize → `ResizeBuffers` INVALID_CALL, log shows `AllowTearing=1` | injected code + tearing flag + mode transition = INVALID_CALL |
| E4 | [Unreal forums twin thread](https://forums.unrealengine.com/t/ue-5-8-2-d3d12-streamline-dlss-g-unreal-editor-crashes-in-idxgiswapchain-resizebuffers-with-dxgi-error-invalid-call-during-editor-window-resize-minimize/2753822) | Same crash, editor window resize/minimize | same |
| E5 | [SharpDX: control→fullscreen INVALID_CALL](https://stackoverflow.com/questions/24152167/c-sharp-sharpdx-from-control-to-fullscreen-dxgi-error-invalid-call) | INVALID_CALL on fullscreen switch caused by **outstanding back-buffer references** | EDPE must drop ALL refs (ImGui overlay holds one — "releasing overlay backbuffer" logs) |
| E6 | [handmade.network: ResizeBuffers "all outstanding buffer references have been released"](https://handmade.network/forums/t/8856-dxgi_swap_chain_with_opengl__idxgiswapchain__resizebuffers_error) | explicit error text for ref leaks | same failure class candidate on our side |

Reading: E1/E3 say the *platform/driver* refuses legal calls under injection+tearing+
exclusive; E5/E6 say *caller ref discipline* can produce the identical hr. Our bench
arms 12/23 reproduced refusal **with EDPE absent** (raw platform, post-re-entry resize
of a flip chain) → driver/platform side carries the core refusal; ref-discipline remains
a secondary hypothesis to rule out before asserting driver bug in the issue.

## 4. Best practice synthesis (for a transparent interceptor like EDPE)

1. **Never originate display-mode changes.** Passive interceptors (RTSS, Steam overlay,
   PresentMon) pass SFS through and never call `SFS(FALSE)` themselves. EDPE's
   "reverted to Borderless" fallback is the sole flicker source — anti-pattern by any
   standard, and violates EDPE's own fail-open invariant (AGENTS.md: never leave the
   user's presentation worse; restore original, Present normally).
2. **Do not upgrade a chain destined for exclusive.** Detection must be intent-based:
   at creation the chain is windowed (legal to upgrade) but Cobra flips exclusive within
   seconds. Signals available: game graphics config EDPE already reads ("synced Elite
   graphics config" log line), first observed `SFS(TRUE)`, exclusive `GetFullscreenState`
   at Present. On any of these → stand down flip for that chain: no resize, no recovery,
   no mode calls; Present sanitize inert (bitblt ignores flip flags safely).
3. **Recreate, don't resurrect.** Industry pattern (OptiScaler, UE RHI): on model/state
   mismatch destroy + recreate the chain with a desc valid for the target state. 96d374c's
   `nativeFlipModel` plumbing points this way: flip-in-exclusive is doc-legal when the
   chain is *created* for it (D1–D3 satisfied at creation), not grafted mid-life.
4. **If attempting the mandatory resize (D1/D2) anyway**: release every back-buffer ref
   first (E5/E6 — including overlay-owned ones), call before next Present, tolerate
   INVALID_CALL by permanent stand-down (never retry per-frame — bad-era logs show the
   doomed-retry loop), and never fall back to changing display mode.

Fix shape for the issue: **stand-down on exclusive intent now (safe, kills flicker,
restores invariant); native exclusive-flip creation later (feature, doc-legal per D1–D3).**
Suppress-gate (`EDPE_SUPPRESS_AUTO_RESIZE`) is a bisect scaffold only: it closes the
needsResize door but not the Present/INVALID_CALL door — measured live.

## 5. Evidence index (this investigation)

- Ladder: `hookbench-churn-results.md` — B0/B1 clean, B2 = 96d374c reproduces (51×/
  survivor), B2x suppress clean ×8 bench; verdict line.
- Live game: `game-ab-kit.md` + banked logs `%TEMP%\opencode\gb2-run.log` (7 fail+revert),
  `gb2x-v2-run.log` (8 fail+revert despite compiled-ON suppress → door #2 exists).
- Mechanism catalog: `flip-diff-catalog.md` (F-5.x mechanism entries, eliminated set).
- Frozen predictions: `predictions-flip-min-repro-FROZEN.md` (all held).

## 6. Open questions for the issue draft

1. Rule out E5/E6 (ref discipline) fully: EDPE recovery does OM-clear+Flush, but ImGui
   overlay release ordering vs the resize call needs one more read; if refs leak, part
   of the refusal is EDPE-side and fixable beyond stand-down.
2. AMD driver version matrix: does newer Adrenalin accept post-SFS resize on flip chains
   (E1 suggests AMD-specific insistence)? Repro arm exists (`--cobra-desc 1 --sfs-churn`).
3. Does Cobra recreate the swapchain ever (world-1 vs world-2 question)? Zero observed
   `ResizeBuffers` + zero second `swapchain created` lines in both game logs → world 2:
   the chain lives all session; "wait for Cobra to resize" is not a viable recovery.
