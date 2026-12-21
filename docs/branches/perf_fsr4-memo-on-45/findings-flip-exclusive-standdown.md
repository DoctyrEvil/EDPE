# Findings — flip-exclusive-standdown

**Ship base:** `origin/master@e8702e4`. Execution: 2026-12-19/20, card rows E1–E6h
(run 0) + REV1 rows F1/V1/F2/V4/C1 (close-out, 2026-12-20).
**Evidence classes:** [LIVE] game session (log banked `%TEMP%\opencode\`), [BENCH]
hookbench arm, [CPU] ctest/build, [USER] operator observation.
**Fix dll lineage:** repro `E451AB9DFF05` → F-A/F-B `6D775460A8DB` → log-fix
`D4880F55FFC3` → F-C inline `0AC3EE5BB0AD` → (claimed bounded-retry `F2C5903FE3E9`,
see hash forensics §2) → dead-edit build `0E5D4D605EAA` → clean rebuilds
`AD3BAEBD7DAF` → abandon-at-bound fix `0865AFC5A89E` (deployed, live-verified
E6g/E6h) → committed tree `a321ede` build `44B822A244CC`.

## 1. Bottom line (2026-12-20, REV1 close-out)

Reachable best on this driver (RX 7900 XTX, Win10, Cobra D3D11):

1. **F-B pre-skip** (xml `FullScreen=1` ⇒ no flip chain): *complete* fix for
   exclusive-preferring users — zero symptoms, verified live (E6e/A5, E6h: 137k
   frames clean with pre-skip active). Recommended config: game display mode
   Exclusive Fullscreen (`FullScreen=1`); the ini flip default-on is the already-
   shipped v0.10 default, stated as context only.
2. **F-A stand-down** (`exclusiveSeen` + doors): kills the flicker loop for everyone;
   game survives 14 live exclusive entries (A6).
3. **F-C ejection** (`SFS(FALSE)` once at detection + bounded deferred resize):
   partial recovery of the display-mode settings UI; full recovery impossible from
   injected code (A4, hardened by X1 = RED, §3 A8).

Full bitblt recreation of a grafted flip chain is **unreachable**: the game holds
back-buffer refs permanently, so every third-party `ResizeBuffers` is refused (A4),
and the shipped `ResizeBuffers1` cannot change swap-effect class at all (§3 A8).

**Shipped:** branch `fix/flip-exclusive-standdown` at `a321ede` (commit `0deeb7b`
F-A+F-B+F-C+test, commit `a321ede` A2 build fix). Dll from the committed tree:
sha256 `44B822A244CC15F31585E547845119017AB984C8F1FDF6F6A3AFEDB6EBC2F1A1`.

## 2. Failures & regressions

Regressions introduced by this branch:
- **R1 — display-mode settings UI broken on stood-down flip chain** (F-A silence keeps
  chain FLIP_DISCARD; DXGI mode changes unsupported on flip chains). Repro 2/2 [LIVE
  e6c + USER], control clean on GOOD flip=0. Status: mitigated by F-C, *partially* —
  borderless→exclusive works again [USER E6d]. E6g: with F-C active, the game-side
  exclusive→borderless commit still fails (all SFS hr=0; failure is the game's UI
  reverting) — R1 *unfixed, softened only* [LIVE e6g-run.log + USER]. Open for the
  issue draft.
- **R2 — minimize stall after F-C ejection**: chain still flip (resize refused),
  minimized flip+this driver stops displaying frames [USER E6d]. Status: open; no
  in-EDPE mitigation known while the chain stays flip.
- **R3 — minimize/maximize stutter** (user-reported 2026-12-20, v0.10-series symptom;
  attribution is report-date-only — no A/B against a v0.9.1 dll banked). Status: no
  dedicated fix shipped; F-B (bitblt chain) is the predicted mitigation (P4), not
  measured as such (V3 session not run). No pacing instrument shipped (P7: no claim
  without instrument).

Failed attempts / dead ends:
- **Deferred ejection resize** (Present-door retry): 674 retries, all `0x887A0001`
  [LIVE e6e] — root cause in A4, not timing. Status: superseded by bounded retries
  (16) + single abandon line [BENCH + LIVE e6g: abandon line observed live].
- **`IDXGISwapChain5::ChangeBackBufferDesc`**: interface does not exist (SDK headers
  checked). Edit reverted; worktree rebuilt to the clean state.
- **X1 — `ResizeBuffers1` flip→bitblt ejection** (REV1 T1): built and measured
  2026-12-20. The shipped API is the *flat-signature* `ResizeBuffers1(BufferCount,
  Width, Height, Format, SwapChainFlags, nodeMask, queue)` — there is no DESC1
  overload in any Windows SDK (checked 10.0.26100.0 `dxgi1_4.h`), so the card
  sketch's "explicit DISCARD desc" was impossible as written; the call cannot change
  swap-effect class. Measured anyway: positive-control arm (windowed churn, X1 build
  `F6A3A4085C5C`) hr=`0x887A0001`; keep-exclusive arm hr=`0x887A0001`, exit 10
  (by-design synthetic-chain death, never decides) [BENCH v1-pc-run.log,
  v1-ke-run.log]. **X1 = RED** per card V1 gate; F1 code reverted (F2), worktree
  verified remnant-free and rebuilt. A4 hardened permanently: no shipped API can
  perform the class change.

Hash forensics (2026-12-20 sweep, `%TEMP%\opencode` + builds dirs):
- `F2C5903FE3E9` exists in **no dll artifact** — the "bounded-retry build" of that
  hash was never produced; E6f actually ran the dead-edit binary `0E5D4D605EAA`
  (runtime-equivalent for the E6f conclusions: the dead edit was unreachable code).
- Fix-family hashes found on disk: `6D775460A8DB`, `0E5D4D605EAA`, `AD3BAEBD7DAF`,
  `0865AFC5A89E`. Repro dll `E451AB9DFF05` not retained.

Resolved:
- **E6f door-logging gap** — closed. The session hit the silent-exhaustion path
  (retries burned without a log line at the door); fixed by abandon-at-bound in
  `0865AFC5A89E` and verified live: E6g shows the abandon line fire once, no spam
  [LIVE e6f-run.log silent-exhaustion + e6g-run.log live abandon line].

Unresolved:
- **FSR4 + fix** combination untested.

Process misses:
- Card ledger never extended for the F-C line during run 0: rows E6c–E6f missing
  (backfilled in the REV1 card copy).
- Mid-execution source edits without announcing (user-flagged, protocol noted).

## 3. Verified findings (execution)

- **A1 — Repro survives at ship head** [LIVE e8702e4-repro.log]: unmodified `e8702e4`,
  ini flip=1: 8× SFS(1) → 8× post-SFS ResizeBuffers `0x887A0001` → 8× borderless revert.
  Upstream re-checked 2026-12-20: ~71 commits since `e8702e4`, zero touch PRES-01/flip.
- **A2 — `e8702e4` does not compile SDK-less** [CPU]: `hasCachedDlssgOpts` inside the
  Streamline guard (v0.9.1 regression; fork fix `89cff85` never merged upstream).
  Fixed as own commit `a321ede`; carry to issue draft.
- **A3 — Gates green pre-live**: ctest 60/61 (sole fail = known `upscaler_dejitter` rig
  threshold, unrelated) [CPU]; new `cfg_display_mode_preskip` 7/7 [CPU]; bench windowed
  parity ×4 vs pre-baseline ×4, B2x control ×4 clean [BENCH].
- **A4 — Poison is ref-ownership, not timing** [LIVE e6e + BENCH]: post-SFS
  `ResizeBuffers` refused inline at detection, at Present-door timing, and in every
  retry; bisect-b2 control never resizes (legacy-ejects at creation). Only the
  back-buffer ref owner can satisfy D2's resize duty; Cobra keeps its refs. Bench
  keep-exclusive arms die (exit 10, Present `0x887A0001`) because the synthetic chain
  has no such owner; the game does not (A6). Hardened by A8.
- **A5 — F-B pre-skip complete for exclusive users** [LIVE e6a-run.log + USER]: xml=1 ⇒
  pre-skip line, no chain, 12 exclusive entries, 0 fails/0 reverts, no bounce. Belt
  logs one stand-down line on the non-flip chain (observability deviation, accepted).
  Repeatable pacing observation ×2 [USER]: exclusive→borderless degrades pacing;
  borderless→exclusive beats cold baseline (warm display-mode re-entry). E6h confirms:
  137k frames, backend roulette exercised, "visually it looked good" [USER].
- **A6 — Stand-down survives real churn** [LIVE e6b-run.log]: xml=2, upgrade fired,
  stand-down ×1: 14 exclusive entries all `hr=0`, zero fails/reverts/Present-failures/
  device-losts, clean 204k-frame session. Bench-death question answered: Cobra presents
  fine after stand-down. E6f bounded-retry build (actually `0E5D4D605EAA`, §2): same
  health, zero retry spam [LIVE e6f-run.log]; door-logging gap closed (§2).
- **A7 — E6g/E6h close-out sessions** [LIVE]: abandon-at-bound line verified live
  (E6g); game-side exclusive→borderless commit fails even with F-C — all SFS hr=0,
  the game's UI reverts on its own (R1 softened, not fixed). E6h: F-B arm stable for
  daily use [USER]. No minimize cycles were run in E6h ⇒ R3 stays uninstrumented
  (log blind spot: minimize fires no SFS — X2 probe would close it; not shipped).
- **A8 — X1 RED: no shipped class-change API** [BENCH 2026-12-20]: see §2 X1 entry.
  `ResizeBuffers1` is flat-signature only (no DESC1 overload exists); refusal
  `0x887A0001` identical to plain `ResizeBuffers` on both bench arms. Q-R1 answered:
  driver acceptance is moot — the API cannot express the class change.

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

- **Committed:** `fix/flip-exclusive-standdown` @ `a321ede` on the ship worktree
  (`0deeb7b` PRES-01 fix + test + CMake; `a321ede` A2 SDK-less build fix — own
  upstream PR candidate). X1 RED ⇒ no (a2) commit; X2 probe not implemented ⇒ no
  (c) commit. Rebase onto current master expected clean (upstream delta additive,
  zero overlap with PRES-01 regions). Push to fork only on explicit request.
- V2/V3 (live X1-green test; minimize-cycle triage) moot/deferred: X1 RED kills V2;
  V3 (R3 localization) remains open — needs a USER-LAUNCH session with the X2 probe
  if R3 is ever pursued.
- Open experiments: FSR4 + fix session.
- GOOD snapshot restore after any live session:
  `...\builds\GOOD-20261219-flipoff` (8 files, own hashes.txt); xml=1 is the user
  preference and makes pre-skip fire (GOOD dll is flip-off, so irrelevant there).
