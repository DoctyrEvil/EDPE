# Flip regression diff catalog — v0.9.1 → db72d53 (honest, per-commit)

Scope: all 18 src commits `v0.9.1..v0.10.0` (flip-era = db72d53 shipped all of them).
Structure: **Mechanism** (the confirmed failure chain) → **Open question** → **Peripheral
facts** (true behaviors worth stating in the upstream issue, not suspects) → **Residuals**
(rows that survived evidence but nothing implicates them) → **Eliminated appendix**
(disproven/dormant/no-path, struck, never deleted). Evidence tags come from the hookbench
churn arms ([hookbench-churn-results.md](hookbench-churn-results.md), arms 1–24, 2026-12-19).

Bottom line: **one mechanism (F-5.2+F-5.3) on top of one ingredient (F-1.1), one open
question: none left — F-5.1 cleared by arms 25/26)**. Everything else is fact, residual, or eliminated.

Bad-session runtime context (from preserved logs): `flip=1 tearing=1 waitable=0`, FG off,
Latency Mode=0 (off), MaxFrameLatency=0, VrrAutoCap=0, StandDownOnLoading=1 (default),
GameFpsLimit=0.

## Mechanism — confirmed failure chain

| # | Finding | Active when | Evidence status |
|---|---|---|---|
| **F-5.2 + F-5.3** (96d374c) | Recovery path: `needsResizeAfterFullscreen` set after any successful SFS on a flip chain → EDPE calls `ResizeBuffers` (and on exclusive-fs failure, `SetFullscreenState(FALSE)`) itself, inline in Present — the post-re-entry resize is platform-poisoned (`0x887A0001`) on flip AND bitblt chains (arm 23), so the recovery can only ever end in permanent flip abandonment → reconstruction starvation | flip/nativeFlip, after any Cobra mode churn | **MECHANISM — CONFIRMED**: deterministic every cycle of every surviving churn run (arm 15: 3/3 ×51; arm 24 on the game-exact release binary `2b475515`) |
| F-1.1 (fe83017) | Creation rewrite: windowed bitblt → `FLIP_DISCARD`, BufferCount→max(orig,2..3), strips `GDI_COMPATIBLE`, adds `ALLOW_TEARING` (both DESC and DESC1 paths) — `d3d11_flip_model.h tryBuild*` | flip=1 (always in bad sessions) | **3** — the core swapchain mutation; exactly the params the driver later fails on — CONFIRMED as the toxic ingredient: bitblt+churn clean (arm 8a), flip+churn poisons resize even without EDPE (arm 12). Scope narrowed by arm 23: the post-re-entry resize poison is chain-type-independent; F-1.1's role is making EDPE *depend* on that poisoned resize (needsResize gate is flip-only) |


## Open question — last untested score-3

**Closed (arms 25/26, 2026-12-19):** `EDPE_SFS_PRE_NOTIFY=0` kill-switch A/B, 16 runs per arm +
system-dxgi control — survival OFF 2/16 vs ON 1/16 vs system 1/8: the run-to-run variable is the
platform's `0x887A0022` re-entry refusal, EDPE-independent; pre-notify shows no effect on survival
or recovery outcome. Moved to Peripheral facts as cleared.

| # | Finding | Active when | Evidence status |
|---|---|---|---|


## Peripheral facts — true behaviors to state in the upstream issue (not suspects)

| # | Finding | Active when | Evidence status |
|---|---|---|---|
| F-6.1 (1e2822c) | `nativeFlipModel` detection: GetDesc on every observed swapchain; flip-effect swapchains get full recovery machinery too (F-5.x applies to nativeFlip as well) | always (GetDesc at creation) | **2** — widens blast radius beyond upgraded chains — CONFIRMED: ini flip=0 does not disable recovery on native flip chains (arm 3) |
| F-1.2 (fe83017) | `sanitizeD3d11FlipResizeParams`: rewrites Cobra's ResizeBuffers args — forces bufferCount≥2, sets/clears ALLOW_TEARING flag | flip=1 | **3** — EDPE changes game-supplied resize params — sanitize **proven live and correct** (arm 20: `count=2 format=28` from Cobra's buf=1+SRGB; arm 21: raw platform rejects those args `E_INVALIDARG` without EDPE). Demoted as failure cause: it *fixes* args; the post-SFS `0x887A` poison is arg-independent and even hits bitblt (arm 23) |
| F-5.5 (96d374c) | `sanitizeD3d11FlipResizeFormat`: rewrites Cobra resize format SRGB→typeless (R8G8B8A8/B8G8R8A8) | flip=1 | **2** — silent format substitution on game resize — **proven live and correct** (arm 20: SRGB→format=28 typeless in sanitized call; arm 21 shows raw platform rejects SRGB on flip) |
| F-5.4 (96d374c) | `ScopedFlipOmRestore`: every flip Present captures OM (up to 8 RTV+DSV+8 UAV, AddRefs) and **re-applies `OMSetRenderTargets*` after successful Present** (with internal census bypass) | flip=1, non-TEST | **Cleared suspect** (was score 3) — arms 13/14: replay capture + flip-ON upgrade vs true bitblt, identical `mainFrames=161`, identical `commitMainCamera` counts, 0 WARN/ERROR — OM restore does not disturb scene latching; visual consequence still game-only |
| F-5.1 (96d374c) | New hook `observedSetFullscreenState` (slot 10): pre-notifies Ui/FG/FrameLimiter/LatencyManager/Census, forwards, logs, and on success with unchanged resizeGen sets `needsResizeAfterFullscreen` | flip/nativeFlip (flag gated) but pre-notify runs for ALL swapchains | **3** — new interception of the exact call that device-lost-proves fatal; note: EDPE pre-notifies BEFORE Cobra's SFS reaches DXGI — Open: churn failure identical without EDPE (arm 12), so pre-notify is not the poison source; residual game-side question untested |


## Residuals — survived evidence, nothing implicates them (score ≤2)

| # | Finding | Active when | Score / note |
|---|---|---|---|
| F-3.1 (79aadd1) | **`FrameLimiter::reset()` → `invalidateDisplayRefresh()`** in observedResizeBuffers: limiter no longer hard-resets on resize; refresh re-queried lazily | always | **2** — pacing state now survives resize differently than pre-flip era |
| F-3.3 (79aadd1) | Post-present: `LatencyManager::onPostPresent()` arbitration every frame; may call `limiter.configure(cap)` + `waitForNextFrame()` | CPU-limiter branch active when GameFpsLimit≥10 or VrrAutoCap=1; both 0/off in bad sessions → owner=Uncapped, no sleep | **2** (0 dormant in bad sessions) — but it now owns FrameLimiter state each frame |
| F-6.3 (1e2822c) | tearing-retry: on `DXGI_ERROR_INVALID_CALL` with injected tearing flag → set `presentTearingBlocked`, retry with original flags | flip=1 tearing rejected | **2** — first observed revert trigger in logs; retry itself benign — Open, demoted: churn arms never hit it; reacts to INVALID_CALL, downstream of the poison |
| F-6.4 (1e2822c) | `observedResizeBuffers1` hook (slot 39) added, same sanitize behavior | ResizeBuffers1 calls | **2** — second resize rewrite path — Untested (bench uses ResizeBuffers); same sanitize code, presumed equal |
| F-1.4 (fe83017) | New hooks: `Present1` (slot 22) added; Present path refactored to common fn | always | **1** — plumbing, faithful forward |
| F-1.5 (fe83017) | PLAT-03: vtable-patch `IDXGIDevice1::SetMaximumFrameLatency` (slot 12) on primary device; module PINNED via GetModuleHandleExW | attaches always; override only MaxFrameLatency>0 (=0 bad sessions) — but Cobra's own calls still pass through hook | **1** — passthrough with depth guard; pinning side-effect noted — **ELIMINATED as churn interaction** (arm 16): attaches once (`cobraLatency=3, configured=0`), zero latency lines across 51 churn cycles, exit clean, 0 WARN/ERROR |
| F-1.6 (fe83017) | `observedRelease`: on last swapchain release → `MaxFrameLatencyController::detachPrimaryDevice()` + restore latency value | always | **1** — extra orig SetMaximumFrameLatency call at teardown |
| F-3.2 (79aadd1) | `LatencyManager::onResizeOrFgTransition()` added to observedResizeBuffers (watchdog reset + limiter reset) | always | **1** — resets, no present mutation — demoted by arm 18 (watchdog `tripped=0` through churn) |
| F-3.4 (79aadd1) | Stand-down logic: `DXGI_PRESENT_TEST`/occluded/menu-or-loading (census bits) → standDown, suppress PLAT-03 | StandDownOnLoading=1 default → active | **1** — sets limiter stand-down on menu; interacts with menu churn timing but never touches swapchain — **ELIMINATED as churn misfire** (arm 18): DEV markers show `menu=0`/`tripped=0` through all 67 churn cycles |
| F-3.7 (79aadd1) | FrameLimiter: `setStandDown`, `refreshDirty_`, waitable-timer untouched; ensureTimerHandle early-out on standDown | gated | **1** |
| F-4.3 (64a36e7) | Input hooks: `GetCursorPos` + dinput device calls → `NotifyLatencyInputSample()` | always call, no-op when mode off | **1** — per-input-event hook cost only |
| F-4.5 (64a36e7) | observedRelease last-swapchain → `LatencyManager::shutdown()` (backend deinit) | teardown | **1** — AntiLag2 DeInitialize during device teardown — **ELIMINATED** (arm 19): clean teardown after 67 churn cycles, 0 WARN/ERROR, exit 0 |
| F-5.7 (96d374c) | Census `ContextCensusSetInternalOmBypass` (thread_local) | used by F-5.2/F-5.4 | **1** — makes EDPE's OM writes invisible to scene census (intended, but a classification blind spot) — demoted with F-5.4: replay A/B (arms 13/14) shows latching unaffected |
| F-6.2 (1e2822c) | resolvePresentFlags now calls `GetFullscreenState()` on **every non-TEST Present** (was: only tearing&&sync0) | always | **1** — hot-path COM call; values cached to atomics — **cost bounded (arm 17)**: flip-ON (all machinery incl. this call) present medians are *lower* than bitblt baseline in every phase (mixed −0.035 ms, rt −0.048); per-Present overhead not measurable above swap-effect difference |
| F-6.6 (1e2822c) | DllMain: PROCESS_DETACH → LatencyManager::onProcessExit()/shutdown() | exit | **1** — SDK deinit at process detach — demoted with F-4.5 (arm 19 teardown gate PASS) |
| F-1.8 (fe83017) | Config: `[Latency] D3D11FlipModel=0 FlipBufferCount=2 MaxFrameLatency=0` defaults | — | **0** (opt-in here; default flipped in cd8d9b6) |

## Eliminated — kept for the record (evidence class in last column)

| # | Finding | Active when | Elimination evidence |
|---|---|---|---|
| F-1.3 | ~~Present-flag injection: `sanitizeD3d11FlipPresentFlags` adds `DXGI_PRESENT_ALLOW_TEARING` when tearing&&sync0&&!TEST&&!fs; per-Present `GetFullscreenState()` call added to hot path~~ | flip=1 tearing=1 | **ELIMINATED** — eliminated as revert cause: tearing healthy in all churn arms + T3 sweep, 0 WARN/ERROR |
| F-1.7 | ~~`syncConfigOnce()` now called inside CreateSwapChain hooks~~ | once | **ELIMINATED** — eliminated: one-time config read, no present path (code read) |
| F-2.1 | ~~Default `D3D11FlipModel` 0→1 (gate: OS build ≥1607, not Wine, not RenderDoc)~~ | always on Win10 | **ELIMINATED** — eliminated as cause (enabler only: no code mechanism; churn arms show failure needs the upgrade itself, F-1.1) |
| F-3.5 | ~~VRR auto-cap: `computeVrrSafePresentedCap` = floor(r − r²/3600); refresh detection via GetContainingOutput→EnumDisplaySettings→DwmGetCompositionTimingInfo~~ | VrrAutoCap=1 only (=0 default) | **ELIMINATED** — eliminated: VrrAutoCap=0 in all bad sessions (ini evidence) |
| F-3.6 | ~~ContextCensus pacing bits (hasPrimarySceneDepth/pauseMenu/loadingHolo) computed per Present~~ | always, read-only | **ELIMINATED** — eliminated: read-only, churn arms clean |
| F-3.8 | ~~FG dynamic-MFG target override (Streamline path)~~ | NVIDIA FG only | **ELIMINATED** — eliminated: NVIDIA DLSS-G path only, AMD rig |
| F-4.1 | ~~`LatencyManager::initialize(gameDevice)` lazily on first Present: QI device→adapter→vendor classify; on AMD constructs AntiLag2 DX11 backend, calls `AMD::AntiLag2DX11::Initialize(ctx)`~~ | always (first Present) — Initialize runs even Mode=0; markers/sleep no-op when mode off | **ELIMINATED** — eliminated as failure source: init fires in all hookbench arms (incl. Mode=0), 10/10 runs zero SDK failure |
| F-4.2 | ~~`onPrePresent` markers (RenderSubmitEnd/PresentStart) before original Present~~ | Mode>0 only (=0) | **ELIMINATED** — eliminated: Mode=0 in all bad sessions (ini+logs), markers no-op |
| F-4.4 | ~~`observeDepthStencilView` census → `onRenderSubmitStart()`~~ | always, flag set | **ELIMINATED** — eliminated: flag set only, backend no-op at Mode=0 |
| F-5.6 | ~~ResizeBuffers/ResizeBuffers1 failure logging + resizeGen counter~~ | flip=1 | **ELIMINATED** — eliminated: logging only (code read) |
| F-6.5 | ~~`s_resetPacingQpc` on resize/SFS/occluded/release; pacing delta reset~~ | always | **ELIMINATED** — eliminated: telemetry-only (code read) |
| F-7.1 | ~~`waitableOptIn = flip && latencyWaitableSwapChain`; adds `FRAME_LATENCY_WAITABLE_OBJECT` flag at creation~~ | opt-in (=0 in all bad sessions; logs prove waitable=0) | **ELIMINATED** — eliminated: bad-era logs prove waitable=0 (dormant) |
| F-7.2 | ~~Post-present `waitable.waitIfAllowed()` bounded wait + auto-disable watchdog~~ | opt-in | **ELIMINATED** — eliminated: opt-in dormant (waitable=0 in logs) |
| F-7.3 | ~~sanitizeD3d11FlipResizeParams gains waitableEnabled param (clears/sets flag on resize)~~ | flip=1, waitable=false → clears flag that wasn't set | **ELIMINATED** — eliminated: no-op with waitable off |
| F-7.4 | ~~observedRelease: `table->waitable.close()`~~ | always, no-op inactive | **ELIMINATED** — eliminated: no-op with waitable off |
| F-8.1 | ~~Field-order preservation + test rename only; no behavior change~~ | **ELIMINATED** — eliminated: no behavior change (diff is tests+order only) |
| F-9.1 | ~~`976e779` StationMotion transient-miss stabilization + HUD width jitter fix (cobra_camera_inject, station_motion, perf_overlay)~~ | **ELIMINATED** — eliminated: no present path (code read) |
| F-9.2 | ~~`3913177` plugin system removal (plugin_host, EdpeUiApi deleted)~~ | **ELIMINATED** — eliminated: deletion only, no present path |
| F-9.3 | ~~`ebd460e` Anti-Lag2 **DX12** FG-coupled backend~~ | **ELIMINATED** — eliminated: FG-coupled, FG off in all bad sessions (logs fg=0) |
| F-9.4 | ~~`c8f9dfd` Streamline PCL InputSample/Reflex telemetry unify~~ | **ELIMINATED** — eliminated: NVIDIA path, AMD rig (adapter classify logs) |
| F-9.5 | ~~`f8da5b4` XeLL D3D12-only backend~~ | **ELIMINATED** — eliminated: Intel path, AMD rig |
| F-9.6 | ~~`aa82831` MSVC build fixes (3 lines)~~ | **ELIMINATED** — eliminated: compile-only |
| F-9.7 | ~~`b40397b` perf_overlay FgRuntime singleton + PCL reader thread start sync~~ | **ELIMINATED** — eliminated: telemetry only |

## Method notes (kept from the original pass)

- Catalog built by reading full diffs of all 18 src commits (`git show`), not grep summaries;
  the first grep-filtered pass was biased and is superseded by this document.
- Struck (`~~...~~` + **ELIMINATED**) rows were removed from ranking only after direct
  evidence: preserved bad-session logs (config/vendor dormancy), hookbench churn arms
  (measured behavior), or code read showing no path to the present chain. Nothing struck on
  guess alone; open questions stay unstruck in Survivors with what is missing.
- Arm references (arm 2/3/4/7/8a/12) = hookbench churn matrix in hookbench-churn-results.md.
- Low-score residuals (survivors with no churn-arm implication): all score ≤1 rows above —
  F-3.1, F-3.2, F-3.3, F-3.4, F-3.7, F-1.4, F-1.5, F-1.6, F-4.3, F-4.5, F-6.2, F-6.6, F-5.7.
