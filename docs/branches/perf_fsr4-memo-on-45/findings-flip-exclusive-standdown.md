# Findings — flip-exclusive-standdown

**Ship base:** `origin/master@e8702e4`. Execution: 2026-12-19/20, card rows E1–E6f.
**Evidence classes:** [LIVE] game session (log banked `%TEMP%\opencode\`), [BENCH]
hookbench arm, [CPU] ctest/build, [USER] operator observation.
**Fix dll lineage:** repro `E451AB9DFF05` → F-A/F-B `6D775460A8DB` → log-fix
`D4880F55FFC3` → F-C inline `0AC3EE5BB0AD` → bounded-retry `F2C5903FE3E9`.

## 1. Bottom line (2026-12-20)

Reachable best on this driver (RX 7900 XTX, Win10, Cobra D3D11):

1. **F-B pre-skip** (xml `FullScreen=1` ⇒ no flip chain): *complete* fix for
   exclusive-preferring users — zero symptoms, verified live (E6e/A5).
2. **F-A stand-down** (`exclusiveSeen` + doors): kills the flicker loop for everyone;
   game survives 14 live exclusive entries (A6).
3. **F-C ejection** (`SFS(FALSE)` once at detection): partial recovery of the
   display-mode settings UI; full recovery impossible from injected code (A4).

Full bitblt recreation of a grafted flip chain is **unreachable**: the game holds
back-buffer refs permanently, so every third-party `ResizeBuffers` is refused (A4).

## 2. Failures & regressions

Regressions introduced by this branch:
- **R1 — display-mode settings UI broken on stood-down flip chain** (F-A silence keeps
  chain FLIP_DISCARD; DXGI mode changes unsupported on flip chains). Repro 2/2 [LIVE
  e6c + USER], control clean on GOOD flip=0. Status: mitigated by F-C, *partially* —
  borderless→exclusive works again [USER E6d]. Open for the issue draft.
- **R2 — minimize stall after F-C ejection**: chain still flip (resize refused),
  minimized flip+this driver stops displaying frames [USER E6d]. Status: open; no
  in-EDPE mitigation known while the chain stays flip.

Failed attempts / dead ends:
- **Deferred ejection resize** (Present-door retry): 674 retries, all `0x887A0001`
  [LIVE e6e] — root cause in A4, not timing. Status: superseded by bounded retries
  (16) + single abandon line [BENCH].
- **`IDXGISwapChain5::ChangeBackBufferDesc`**: interface does not exist (SDK headers
  checked). Edit reverted; worktree must be rebuilt to the bounded-retry state (A6).

Unresolved:
- **E6f door-logging gap**: deferral armed in-game, zero deferred lines logged, while
  bench logs them at the same door. Benign for behavior (resize fails anyway) but must
  be explained before PR (A6).
- **FSR4 + fix** combination untested.

Process misses:
- Card ledger never extended for the F-C line: rows E6c–E6f missing (backfill with E7).
- Mid-execution source edits without announcing (user-flagged, protocol noted).

## 3. Verified findings (execution)

- **A1 — Repro survives at ship head** [LIVE e8702e4-repro.log]: unmodified `e8702e4`,
  ini flip=1: 8× SFS(1) → 8× post-SFS ResizeBuffers `0x887A0001` → 8× borderless revert.
  Upstream re-checked 2026-12-20: 68 commits since `e8702e4`, zero touch PRES-01/flip.
- **A2 — `e8702e4` does not compile SDK-less** [CPU]: `hasCachedDlssgOpts` inside the
  Streamline guard (v0.9.1 regression; fork fix `89cff85` never merged upstream).
  One-line move ported into the ship diff; carry to issue draft.
- **A3 — Gates green pre-live**: ctest 60/61 (sole fail = known `upscaler_dejitter` rig
  threshold, unrelated) [CPU]; new `cfg_display_mode_preskip` 7/7 [CPU]; bench windowed
  parity ×4 vs pre-baseline ×4, B2x control ×4 clean [BENCH].
- **A4 — Poison is ref-ownership, not timing** [LIVE e6e + BENCH]: post-SFS
  `ResizeBuffers` refused inline at detection, at Present-door timing, and in every
  retry; bisect-b2 control never resizes (legacy-ejects at creation). Only the
  back-buffer ref owner can satisfy D2's resize duty; Cobra keeps its refs. Bench
  keep-exclusive arms die (exit 10, Present `0x887A0001`) because the synthetic chain
  has no such owner; the game does not (A6).
- **A5 — F-B pre-skip complete for exclusive users** [LIVE e6a-run.log + USER]: xml=1 ⇒
  pre-skip line, no chain, 12 exclusive entries, 0 fails/0 reverts, no bounce. Belt
  logs one stand-down line on the non-flip chain (observability deviation, accepted).
  Repeatable pacing observation ×2 [USER]: exclusive→borderless degrades pacing;
  borderless→exclusive beats cold baseline (warm display-mode re-entry).
- **A6 — Stand-down survives real churn** [LIVE e6b-run.log]: xml=2, upgrade fired,
  stand-down ×1: 14 exclusive entries all `hr=0`, zero fails/reverts/Present-failures/
  device-losts, clean 204k-frame session. Bench-death question answered: Cobra presents
  fine after stand-down. E6f bounded-retry build: same health, zero retry spam [LIVE
  e6f-run.log]; door-logging gap open (§2).

## 4. Pre-execution code read (2026-12-19, `git show` at base ref)

Struck items were falsified or superseded by live evidence above; kept for provenance.

- ~~**F1** — Both poison doors + ejection exhaustively at base ref: recovery def
  `dxgi_observer.cpp:192`, call sites L737 (door #1) / L769 (door #2), ejection L233;
  F-A's two `!exclusiveSeen` clauses + trigger-skip close every path.~~ **Falsified by
  R1**: closing doors leaves the chain flip, which breaks mode-change semantics (E6c).
  Door inventory itself remains accurate.
- **F2** — Trigger-skip silences native-flip chains too (gate covers
  `flipUpgraded || nativeFlipModel`): accepted in plan; same poisoned resize (research
  E1 winit #3124). Held.
- ~~**F3** — No creation-time signal for future exclusive intent; F-B purely advisory
  (P4).~~ **Falsified by A5**: `DisplaySettings.xml <FullScreen>` is a real
  creation-time signal; F-B complete for mode-1 users. Caveat kept: user preference ≠
  app intent (Cobra can SFS from mode 0/2), so F-A stays the runtime guarantee.
- **F4** — `Config::readEliteDisplaySettings()` cached/throttled, `{}` outside Elite ⇒
  F-B read is cheap and invisible to hookbench; F-B proof is game-session only. Held
  (confirmed by E6a).
- **F5** — One tracked chain per session ⇒ stand-down count expected 1. Held (verified
  E6a–E6f).

Planning-era questions Q1–Q4: all answered by execution — Cobra fires SFS pairs and the
keep-exclusive regime is bench-only (A4/A6); `ALLOW_TEARING rejected` zero in all fix
sessions; F-B game-only proof (A5); `ScopedFlipOmRestore` no regression signal in bench
parity (A3).

Plan-drift notes from the code-read phase (card restructure E1–E7, review nits) are
historical; the card itself is the ledger.

## 5. Disposition & next steps

- Ship diff at `ship-e8702e4`: `dxgi_observer.cpp` (F-A+F-B+F-C),
  `nvidia_sl_fg_backend.cpp` (A2 build fix — own upstream PR candidate),
  new ctest. Uncommitted; rebase onto current master expected clean (upstream delta is
  additive Wine-VRAM + debug-trap code, zero overlap with PRES-01 regions).
- Before any further session: revert ChangeBackBufferDesc edit, rebuild, restore
  worktree↔deployed consistency (§2).
- Open experiments: `ResizeBuffers1` flip→bitblt desc (bench go/no-go first); FSR4 +
  fix session.
- E7 close-out: card rows E6c–E6f backfill, issue draft carrying §1–§4 (include R1/R2
  honestly + A2 build regression + pacing observation + settings-UI datapoint).
