# V5 record — live session 2026-12-18 (run r20261218-114644)

Log source: `c:\program files (x86)\steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64\edpe.log` (path recorded at V4); copied → `live-log-dump.txt` (5267 lines, session 13:29–13:40, pid 26324). Self-test report copied: `edpe-selftest-202618-133023-mode1.{txt,json}` (build line `perf/fsr4-memo-on-45@5b0ed84` — build identity re-proven from the live binary itself).

## Pinned literals (verbatim from THIS dump)
- Provider marker: `provider=FSR 4.1.2 bounce(mode=0 auto=0 tripped=0 reason=0 bounced=0 flushed=0 open=0)` — **582 occurrences**; FSR 3.1.2 marker 56 occurrences, all inside the self-test switch-stress window (markers idx 1512→5256 = FSR4; last FSR3 marker idx 1879, before play ended). Final live provider = **FSR 4.1.2**.
- Context-ready line (pinned): `EDPE FSR4: context ready provider=4.1.2 render=1920x1080 output=3840x2160 colorFmt=28 hdr=0 agility=1 (94 ms)` — **34 occurrences, all `agility=1`** (per-boot line; 34 = device re-creations incl. self-test provider switches + fullscreen transitions).
- Self-test lines: `EDPE debug: self-test started` / `self-test finished, report written`; PASS verdicts = the report (below). Source of a single "PASS" log literal remains unlocated (card note honored: gated on report + dump-pinned strings).

## Self-test report (`edpe-selftest-20261218-133023-mode1.txt`)
`result: 8 passed, 2 failed, 1 skipped` (skip = DLSS on AMD, expected).
- FAIL R2 FSR 4.1.2: `frame stall 131.8 ms (limit 100.0)`; FAIL R2 Bypass: `frame stall 318.4 ms (limit 100.0)`. Medians healthy in both blocks (6.61 / 2.29 ms); R1 twins of the same blocks PASSED (max 60.55 / 47.63 ms).
- Baseline comparison (2026-12-17 @ a4a8b59, same suite): 10 passed / 1 skipped / 0 failed — **delta = the two R2 single-frame stalls**. Switch stress PASS (60 switches, longest 720.7 ms < 2000 limit), settle PASS.
- Recorded as a V5 finding, NOT auto-halted: user verdicts below + zero `[ERROR]` lines; one-time R2 stalls (max-frame, not median/p99 collapse) point at a transient system event; re-test decision offered to user.

## Flip model (v0.10.0 default ON — first live exercise on Win10/RDNA3)
- `EDPE: PRES-01 D3D11 Flip Model active (buffers=2, tearing=1, waitable=0)` — **active this session** (1 line).
- `EDPE: PRES-01 post-SetFullscreenState ResizeBuffers failed (hr=0x887A0001); reverted to Borderless to prevent freeze (set [Latency] D3D11FlipModel=0 for legacy Exclusive F…` — **2 occurrences** (boot @idx 73, mid-session @idx 2001 right after self-test; FSR4 continued fine after, marker at 13:31:34 `provider=FSR 4.1.2`). Device-lost (0x887A0001) on exclusive-fullscreen transition; fail-safe revert to Borderless worked as designed.
- `D3D11FlipModel=0` appears only inside that revert-hint text (2×), not as a skip reason.

## Error scan
- Command: `Select-String -SimpleMatch '[ERROR]'` equivalent over the dump (python `'[' + 'ERROR' + ']' in line`).
- **`[ERROR]`-class lines: 0.** Allowed-error literal set therefore empty; outside-set count == 0. Gate PASS.

## User verdicts (verbatim) + follow-ups
- Initial: "self-test complete, play complete check log and selftest results"; then "I did not notice any problems with the graphics but I did notice audio problems."; on the two R2 self-test stalls: "stalls were just transient"; intended mode: "should have been in full screen".
- Effective verdicts: `FLICKER=none noticed` / `STALL=none felt (self-test R2 stalls user-accepted transient)`.
- Audio: user tried to reproduce later same day and COULD NOT; user assessment "not convinced it's EDPE related, possibly preexisting". No audio-related line in edpe.log (0 matches, audio/dsound/xaudio/wasapi/fmod/priority/timer patterns); no game AudioLog today (game Logs dir absent; only TelemetryCache.log = settings telemetry, all volumes UnMuted, 2.0 layout). Status: **not reproducible, cause undetermined, no EDPE evidence** — noted, not pursued; both flip-model fullscreen reverts remain a theoretical correlate only.
- Fullscreen mode: user intended Exclusive Fullscreen; log shows BOTH `SetFullscreenState(fullscreen=1)` calls ended in `0x887A0001` ResizeBuffers failure → reverted to Borderless. Session ran borderless.

## F6 — V5 row banked
- 437 → **438**, delta 1; X = actual rows produced = 2 (V4 + V5), matches initial expectation, no restatement needed. Final gate: post(438) − pre(436) == 2 ✅.

## Gate status
- Pinned literals present ✅; `[ERROR]` outside set == 0 ✅; verdict strings recorded ✅ (user statements above).
- Halt-rule check: provider literal IS `provider=FSR 4.1.2` → no FSR4-refusal halt (FSR3 markers were the self-test stress window, final/live provider = FSR4).
- V5 verdict: **PASS with one finding**: exclusive-fullscreen flip transition fails on Win10/RDNA3 (`0x887A0001` → borderless revert, kill-switch offered). Audio anomaly: not reproducible, no log evidence, user attributes to preexisting/undetermined — recorded as observation only. Candidate for upstream issue draft (flip/fullscreen only).
