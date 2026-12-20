# Card — flip-min-repro: minimal toxic delta from v0.9.1

**Branch/base:** builds on `bisect/flip-min-repro-b0/b1/b2` in the swift-squid worktree
(absolute: `C:\Users\maros\.local\share\opencode\worktree\0d4df1\swift-squid`; cross-check
via `git worktree list`); pinned shas
`v0.9.1=4d341f1`, `fe83017`, `96d374c`. Bench on `feat/hookbench-churn @ 45167c9`
(hb worktree `hb-96f9142`, locate via `git worktree list` in the same repo).
**Scope:** offline reproduction ladder only; game session U1 user-gated.
**Plan:** [plan-flip-min-repro.md](plan-flip-min-repro.md) (`.opencode/plan/flip-min-repro.md`).
**Evidence:** `hookbench-churn-results.md` arms 1–26 · `flip-diff-catalog.md`.

## Goal

Prove on real builds, from the last known-good tag, that `fe83017` (flip upgrade) +
`96d374c` (SFS recovery) is the minimal toxic pair: B0/B1 churn clean, B2 reproduces
`post-SetFullscreenState ResizeBuffers failed (hr=0x887A0001)` every survivor cycle,
B2x (`EDPE_SUPPRESS_AUTO_RESIZE=1`) returns to B1 behavior = fix candidate validated.

## Principles (same numbering as plan)

1. Ladder, not matrix — one commit per rung delta.
2. Env gates opt-in; unset = parent behavior identical.
3. Offline gates only (exit codes, greps, hashes); game = user only (U1).
4. Surprise is a result: record, stop escalating, report.
5. No pushes/upstream/game-folder writes without explicit request.
6. Bank each rung (hash + results committed) before the next starts.

## Steps

| ✔ | # | File or Step | Line | What changes | Sev | Gate (proof done) |
|---|---|---|---|---|---|---|
| ☐ | T0 | Step (swift-squid) | | `git worktree add`/branch `bisect/flip-min-repro-b0` @ `4d341f1`, `-b1` @ `fe83017`; separate build dirs per branch (`-b2` is created in T4a, not here) | M | `git rev-parse` prints both shas; `git status` clean |
| ☐ | T1 | tools/hookbench/hookbench.cpp | swapchain-creation block | `--cobra-desc 1`: create bitblt DISCARD/1 windowed + GDI_COMPATIBLE (standalone flag — does NOT require `--bitblt 1`; if the requested desc cannot be created, bench logs the refusal and exits nonzero); stderr logs the actually-created desc via GetDesc | M | smoke vs stock HEAD dxgi.dll: exit 0 + edpe.log grep prefix `PRES-01 D3D11 Flip Model` (active-vs-skipped resolved at build time, plan T1) + bench stderr GetDesc line shows DISCARD/1/GDI; commit on `feat/hookbench-churn` |
| ☐ | T2a | Step (b0) | | NMake Release build @ `4d341f1`; record `Get-FileHash dxgi.dll` | M | build exit 0; hash banked in results doc |
| ☐ | T2b | Step (arms B0) | | 8× `hookbench --cobra-desc 1 --borderless 1 --sfs-churn 30 --frames 300 --warmup 10 --preset day --scene-mrt 1 --jitter 0` | M | `0x887A0001` count = 0 in every log; survival counts recorded (plan predicts refusal-dominated behavior, compare against the banked system-dxgi control 1/8 from arms 25/26 — that control is not B0) |
| ☐ | T3a | Step (b1) | | build branch `-b1` @ `fe83017`; hash banked | M | build exit 0; hash recorded |
| ☐ | T3b | Step (arms B1) | | 8× same arm command | M | edpe.log grep `PRES-01 D3D11 Flip Model` active in every log containing any PRES-01 line (early churn deaths may have none); recovery-fail grep `post-SetFullscreenState ResizeBuffers failed` count = 0 (code absent); survival counts recorded, plan predicts ≈ B0 |
| ☐ | T4a | Step (b2) | | branch `-b2` from b1; `git cherry-pick 96d374c`; resolve per pre-declared rule (plan T4 / findings F1): OMIT `FrameLimiter`/`LatencyManager`/`s_resetPacingQpc` call sites, keep needsResize + recovery + OM restore + census bypass; record every hunk resolution in findings doc | H | cherry-pick completes; build exit 0; hash recorded; resolutions listed |
| ☐ | T4b | Step (arms B2) | | 8× same arm command | H | every survivor log has ≥1 `post-SetFullscreenState ResizeBuffers failed (hr=0x887A0001)`; counts banked |
| ☐ | T5a | src/dxgi_observer.cpp (b2 branch) | needsResize-set site (`96d374c` diff, ~L273 at that sha) | opt-in env gate `EDPE_SUPPRESS_AUTO_RESIZE`: `=1` skips `needsResizeAfterFullscreen = true`; unset/0 identical to B2 | M | code review + build exit 0; hash recorded |
| ☐ | T5b | Step (arms B2x) | | 8× same arm with env `EDPE_SUPPRESS_AUTO_RESIZE=1`; then 2× unset-env spot runs | M | env=1: recovery-fail grep = 0 in all 8; unset runs match B2 profile (per-survivor fail count + survival within ≤2 noise rule) |
| ☐ | V1 | hookbench-churn-results.md | append arms 27+ | results table: rung × survival × recovery-fail counts × dll hashes + verdict line (minimal toxic pair confirmed / surprise documented) | M | table committed; catalog untouched unless surprise |
| ☐ | U1 | Step (game, user-launched) | | B2x in game dir, flip ON, menu-churn session; GOOD-snapshot restore after (F10 hazard) | H | user go required; gate: no `0x887A` PRES-01 lines, reconstruction commits advance post-churn |

## Engine sketch (T5a only)

```cpp
// at the needsResizeAfterFullscreen = true site in observedSetFullscreenState (b2 branch):
static const bool sSuppressAutoResize = []() {
    wchar_t buf[8]{};
    const DWORD len = GetEnvironmentVariableW(L"EDPE_SUPPRESS_AUTO_RESIZE", buf,
        static_cast<DWORD>(sizeof(buf) / sizeof(buf[0])));
    return len == 1 && buf[0] == L'1';   // opt-in; unset/anything-else = B2 behavior.
    // len==1 deliberately strict: a truncated value (len>1) falls through to B2 behavior.
}();
if (sSuppressAutoResize) {
    EdpeLog(L"EDPE: PRES-01 auto-resize suppressed (EDPE_SUPPRESS_AUTO_RESIZE=1)");
} else {
    tbl->needsResizeAfterFullscreen = true;
}
```

Gate-state log fires once (first SFS after static init); the per-event suppression is
visible instead via the absence of recovery lines. If a per-event diagnostic line proves
needed during T5a, add it there and note in findings.

## Reuse vs add-new

- Reuse: churn arm command + work dir `%TEMP%\opencode\hb-churn`; existing bench flags
  (`--sfs-churn --borderless --cobra-desc` after T1); NMake build recipe
  (`vcvars64 + cmake -G "NMake Makefiles"`); results-doc arm numbering.
- Add-new: `--cobra-desc` (T1, ~20 lines); b0/b1/b2 branches + build dirs;
  `EDPE_SUPPRESS_AUTO_RESIZE` gate (T5a, ~8 lines).

## Open (mirrors plan)

- Q1 B1 survival under `--cobra-desc` churn — measure in T3b.
- Q2 cherry-pick cleanliness — ANSWERED pre-execution (findings F1): not clean; T4a
  carries the pre-declared resolve rule.
- Q3 survival counts per rung (n=8, counts not rates; ≤2 = noise).
- Q4 permanence of abandonment within 300f — one 1200f run per rung if 300f ambiguous
  (B2 rung makes no permanence claim at 300f; that is what Q4 measures).

## Gates/rules

- Every gate = observable: exit code, grep count, hash. No "looks fine".
- Never touch the game dir except U1 with explicit user go + restore verify.
- Never push without explicit request. Commit per rung (principle 6).
- Surprise at any rung (e.g. B1 shows recovery-fail lines → cherry-pick leaked context):
  stop, record in findings, report; do not re-cut ladder silently.
