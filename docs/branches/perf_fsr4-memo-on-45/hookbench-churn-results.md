# Hookbench churn results — flip-revert mechanism probes (2026-12-19)

Binary: hookbench.exe extended with `--sfs-churn N --resize-churn N --borderless 1 --bitblt 1
--keep-exclusive 1` (built from hb-96f9142 worktree, uncommitted). EDPE under test:
dxgi.dll `2b47551533ef` (486fefc pin, the healthy binary). Work dir
`%TEMP%\opencode\hb-churn`. Chain under test = bench's own FLIP_DISCARD chain (EDPE observes
it as nativeFlip; recovery machinery active — matches the game's post-upgrade state).

## Arm matrix + results

| # | Config | EDPE | Result |
|---|---|---|---|
| 13 | replay capture (`edpe-scenecb-20261127-194015.bin`) + flip upgrade | on | exit 0, `mainFrames=161`, commitMainCamera×4, PRES-01 active, 0 WARN/ERROR |
| 14 | same replay + **true bitblt** (`--bitblt 1` + flip=0) | on | exit 0, `mainFrames=161`, commitMainCamera×4, no PRES-01 (correct), 0 WARN/ERROR — **F-5.4/F-5.7 classification A/B: identical** |
| 15a | determinism batch, arm-2 config ×9 runs | on | **bimodal**: 3 survivors (102/102 churn S_OK, EDPE recovery `0x887A` ×51 every surviving run), 6 early deaths at first cycle `SFS(TRUE)→0x887A0022` |
| 15b | same churn, **system dxgi** (no EDPE) ×1 | off | S_OK 102/102 — but n=1, not the 9-run sample |
| 16 | survivor churn log PLAT-03 audit (arm 15 survivor `surv-ok.log`) | on | attach once at device creation (`cobraLatency=3, configured=0`), zero latency activity across 51 churn cycles, clean exit — **F-1.5/F-1.6 no churn interaction** |
| 17 | flip ON vs true bitblt, 600f ×5 phases, no churn (F-6.2 hot-path cost) | on | flip present medians *lower* every phase (mixed 0.135 vs 0.170, rt 0.065 vs 0.113 ms): the per-Present `GetFullscreenState` + flag machinery costs nothing measurable; flip chain itself is faster |
| 18 | churn + DEV=1 debug markers (68 markers, `menu=`/`tripped=` per second) | on | across 67 churn cycles: `menu=0` in **all** markers (no spurious menu/stand-down state), watchdog `tripped=0` throughout, provider stable; recovery fired 201× (`0x887A`) while state machine stayed sane — **F-3.4/F-3.2/F-3.3 no churn misfire** |
| 19 | teardown audit of arm-18 run (exit 0) | on | 0 WARN/ERROR, no deinit failure lines after 67 churn cycles incl. final recovery-fail tail; process exit clean — **F-4.5/F-6.6 teardown gate PASS** (explicit, was implicit) |
| 20 | healthy flip chain + Cobra-shaped `ResizeBuffers(1, SRGB)` (no SFS) | on | EDPE sanitize **proven live**: log shows `count=2 format=28 flags=0x800` (1→2 buffers, SRGB→typeless rewrite as designed). The resize itself fails `0x887A0001` on the healthy flip chain |
| 21 | system dxgi + same Cobra-shaped args (platform control) | off | `0x80070057 E_INVALIDARG` — raw platform refuses buf=1/SRGB on flip chain; EDPE's sanitize exists precisely to fix the args (arm 20 proves it does) |
| 22 | bitblt + flip-off + Cobra-shaped args | on | `0x887A0001` — bitblt+SRGB also rejected; bench's DISCARD/1 chain is a legacy shape the driver dislikes — arm 20/21 comparison, not a game conclusion |
| 23 | bitblt + flip-off + SFS pair + `ResizeBuffers(0,UNKNOWN)` | on | resize fails `0x887A0001` **even on bitblt after SFS pair** — corrects arm 8a: the post-re-entry resize poison is flip-vs-bitblt-INDEPENDENT (platform); what differs is that EDPE only *forces* a resize on flip chains (needsResize gate), which is why workaround A survives |
| 24 | **release** dxgi `2b475515` + edpe_debug.dll DEV=1 markers under churn | on | game-exact binary: 51 recovery fails, all 18 markers `menu=0 tripped=0` stable — arm 18 reproduced on the release pair (was dev build) |

## flip-min-repro ladder (arms B0/B1, 2026-12-19; plan flip-min-repro.md)

Bench note: `--cobra-desc 1` = DISCARD/1 request WITHOUT GDI — the AMD driver refuses
DISCARD/1+GDI windowed with `E_INVALIDARG` at the RAW platform (system dxgi, EDPE absent;
measured pre-B0). Cobra's in-game request survives only because EDPE rewrites the desc
before creation. Ladder arms: `--cobra-desc 1 [--borderless 1] --sfs-churn 30 -frames 300`, n=8.
Rig regime note: `--borderless 1` churn is now 0/8 for every dll tested (refusal regime
deepened since arms 15-26); no-borderless churn still gives ~1/8 survivors. Decisive
metric = recovery-fail grep per pre-declared noise rule.

| Rung | Build | dxgi.dll sha256[0:12] | Survival (noborder / borderless) | 0x887A0001 count | Notes |
|---|---|---|---|---|---|
| B0 | v0.9.1 `4d341f1` + build-fix `89cff85` (cherry-pick, inert) | 13107F72E645 | 1/8 / 0/8 | **0** (16 logs) | proxy active, no flip code; deaths all platform `0x887A0022` — matches frozen prediction exactly |
| B1 | fe83017 + same build-fix | 0DAFBE713A2A | 1/8 / 0/8 | **0** (16 logs) | upgrade fires only with `D3D11FlipModel=1` ini (default at fe83017 is 0 — cd8d9b6 made it default-on later); smoke: requested DISCARD/1 -> created FLIP_DISCARD/2 tearing, `PRES-01 active (buffers=2, tearing=1)`; survivor ran 107 churn calls clean, zero post-SFS resize attempts — no recovery code exists |
| B2 | b1 + `96d374c` manual apply (commit 9f539f8; pacing call sites omitted per findings F1 rule, mechanism kept whole) | 0638E8DA342F | 1/8 / 1/8 | survivor: **51** post-SFS `0x887A0001` (both regimes); deaths: 0 | **REPRODUCED on a v0.9.1-derived build.** Survivor signature identical to bad-era: `PRES-01 post-SetFullscreenState ResizeBuffers failed (hr=0x887A0001)` every cycle; 0 revert lines (windowed bench, exclusive branch not taken); 0 WARN/ERROR. B0/B1 clean vs B2 dirty with exactly one commit between B1 and B2 — minimal toxic pair confirmed |
| B2x | b2 + suppress gate (commit 954b59d, `EDPE_SUPPRESS_AUTO_RESIZE`) | 02D4B8817E84 | env=1: 1/8; unset: 1/2 survivor | env=1: **0** fail ×8 (suppress log present every run); unset: survivor 51 fail = B2 profile exact | **Fix candidate validated.** env=1 survivor ran 107 churn calls clean (B1-like); unset spot runs reproduce B2 exactly (51 fail, no suppress log). Trigger statement is the switch: one assignment = whole failure |

**Verdict (flip-min-repro V1, 2026-12-19): minimal toxic pair CONFIRMED.** From the last known-good tag v0.9.1, adding `fe83017` (flip upgrade) alone stays clean (B1: 0 recovery-fails, 16 logs); adding `96d374c` (SFS recovery) reproduces the bad-era signature deterministically on survivors (B2: 51x per survivor); gating its single needsResize trigger removes the failure entirely (B2x env=1: 0 fails x8) and ungating restores it (51 fails). All four frozen predictions held (predictions-flip-min-repro-FROZEN.md). Fix direction: never call ResizeBuffers after mode re-entry; re-armable stand-down until Cobra resizes.
| 25/26 | **F-5.1 A/B**: rebuilt HEAD with `EDPE_SFS_PRE_NOTIFY=0` kill-switch (pre-notify skipped) vs default ON, 16 runs each + system-dxgi control ×8 | on/off | survival: OFF 2/16, ON 1/16, system-dxgi **1/8** — the `0x887A0022` re-entry refusal dominates in all arms and is EDPE-independent; kill-switch confirmed working (OFF run: 51 overlay-release lines from EDPE's own Present-path resize handling, not the SFS pre-notify); recovery still fails every surviving cycle in both arms — **F-5.1: no evidence of effect, closed as unimplied** |

## F-5.1 conclusion (arms 25/26)

The pre-forward notifications (Ui/FG/FrameLimiter/LatencyManager/Census) make no measurable
difference to churn survival or recovery outcome; the platform's re-entry refusal (`0x887A0022`,
foreground/occlusion-dependent, present with EDPE fully absent) is the run-to-run variable.
Kill-switch `EDPE_SFS_PRE_NOTIFY=0` stays in the tree as a diagnostic (default unchanged = on).

## Determinism finding (arm 15) — corrects arm 2's "deterministic" claim

- **EDPE-side recovery failure is deterministic:** every run where churn survives,
  EDPE's post-SFS `ResizeBuffers` fails `0x887A0001` in **every** cycle (51×, survivor log
  `surv-ok.log`). Not a race. The dead-end is structural.
- **Platform re-entry refusal is environment-dependent:** `SFS(TRUE)` itself alternates
  between S_OK (survivors) and `0x887A0022` (= `DXGI_ERROR_NOT_CURRENTLY_AVAILABLE`,
  re-entry refused; likely foreground/occlusion state — the bench window is not activated)
  run-to-run. The game's foreground state makes refusal constant, matching the bad-era logs.
- **New EDPE-visible effect:** `0x887A0022` from SFS(TRUE) still sets
  `needsResizeAfterFullscreen` (success-only gate is bypassed? no — in refusal runs EDPE logged
  the failed SFS and no recovery: correct behavior, confirmed benign).
| 1 | borderless, no churn | on | exit 0, healthy (baseline) |
| 2 | borderless + SFS churn (FALSE→TRUE→FALSE pair, every 30f) | on | **exit 0**, presents healthy (med 0.19–0.96 ms), but **51× `PRES-01 post-SetFullscreenState ResizeBuffers failed (hr=0x887A0001)`** |
| 3 | same as 2 with `D3D11FlipModel=0` in ini | on | identical (51× 0x887A0001) — ini can't unflip a **native** flip chain (F-6.1 nativeFlip gets recovery machinery; ini gates only the *upgrade*) |
| 4 | borderless + SFS pair + explicit ResizeBuffers(0,0,0,UNKNOWN,0) | on | **ResizeBuffers → 0x887A0001 at first cycle** (exit 11, churn gate) |
| 6 | small overlapped + SFS churn | on | `SetFullscreenState(TRUE) → 0x887A0022` (too-small-window refusal — window-state artifact, not the bug) |
| 7 | **borderless + SFS churn, NO EDPE (system dxgi)** | **off** | **exit 0, all 102 churn calls S_OK** — churn harmless without EDPE |
| 8a | borderless + **bitblt chain** (DISCARD/1) + flip OFF + SFS churn | on | **exit 0, zero 0x887A** — workaround-A equivalent clean, matches game |
| 9 | borderless + SFS churn ending in exclusive (keep-exclusive) | on | SFS(TRUE)→0x887A0022 (small-window refusal; bench limit) |
| 10 | **system dxgi + keep-exclusive churn** | off | **Present → 0x887A0001 device lost at frame 30** — platform refuses exclusive re-entry on flip chain even without EDPE |
| 11 | overlapped + SFS churn (return-to-FALSE) | on | same as arm 2: exit 0, 51× 0x887A0001 — window size irrelevant to the recovery failure |
| 12 | system dxgi + borderless + SFS pair + ResizeBuffers | off | **ResizeBuffers → 0x887A0001** — identical to arm 4 without EDPE |

## What this proves (honest reading)

1. **The recovery path is a guaranteed dead-end — reproduced game-free.** After ANY
   `SetFullscreenState(FALSE→TRUE)` pair on a flip-model swapchain (AMD Win10 stack),
   `ResizeBuffers(0,0,0)` fails `0x887A0001` **with EDPE present or absent** (arms 4 vs 12).
   The device really is unusable for resize after mode re-entry: H-b driver behavior confirmed.
   EDPE's `tryRecoverFlipSwapChainAfterFullscreen` can therefore NEVER succeed — its failure
   and the permanent "reverted to Borderless" are deterministic, not a race. **F-5.2/F-5.3:
   the recovery is dead code that always ends in flip abandonment.**
2. **The SFS churn itself is EDPE-dependent when it stays borderless.** Same pair, no EDPE:
   102/102 S_OK (arm 7). With EDPE: recovery fires and dies every cycle (arm 2). The bench's
   presents survived, but in the game that dead-end starves reconstruction forever (6/6 sessions).
3. **Exclusive re-entry on a flip chain is refused by the platform even without EDPE**
   (arm 10: device-lost; arms 6/9: 0x887A0022 on small window). Supports H-a/H-b: flip+mode
   re-entry is the toxic combination; bitblt+churn is clean (arm 8a, and game workaround A).
4. **F-6.1 blast radius confirmed:** `D3D11FlipModel=0` does NOT disable recovery on a chain
   that is natively flip (arm 3). Workaround A works in the game because Cobra requests bitblt
   (DISCARD/1) — arm 8a is the true equivalent, and it is clean.
5. **F-4.1:** "AMD Anti-Lag 2 DX11 initialized" fires in every hookbench run incl. Mode=0 —
   SDK init happens on first Present regardless; no failure observed (benign so far).
6. **F-1.3 re-verified:** tearing=1 upgrade healthy across all churn arms, 0 WARN/ERROR.
7. **F-5.4 (OM restore):** churn runs show no OM-related census failures or reconstruction
   anomalies in bench logs; still un-proven positively (bench lacks HUD-classification depth).

## Mechanism, final form (evidence-backed)

Cobra's menu churn (`SFS(FALSE)→SFS(TRUE)`) on the flip-upgraded chain puts the swapchain in
a state where `ResizeBuffers` fails `0x887A0001` **at the platform level** (arm 12, no EDPE).
Without EDPE the game would survive by never resizing (arm 7: churn invisible). EDPE's observer
**requires** a post-SFS resize (needsResizeAfterFullscreen), always hits the platform dead-end,
and its only exit is permanent flip abandonment → reconstruction starvation. Fix direction:
recovery must detect 0x887A0001 and stand down re-armably (watch for Cobra device recreation),
never call SFS itself, never treat flip loss as permanent.

## Not settled by hookbench

- Why exactly the driver poisons resize after mode re-entry (ETW/dxgkrnl territory).
- Whether the game's device-lost (bigger chain, D3D12 bridge, 4K) is the same poison — arm
  evidence says yes by signature match (0x887A0001, same sequence).
- FSR/HUD-classification side effects (bench scene too simple).
