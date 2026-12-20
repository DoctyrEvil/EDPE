# Game A/B kit — flip-min-repro G-B2 / G-B2x (user-launched sessions only)

**Two runs, one difference.** Both dlls built from branches sharing v0.9.1 + fe83017 +
build-fix 89cff85 + manual-96d374c (commit 9f539f8). Diff between arms = exactly commit
`954b59d` (17 insertions, 1 deletion: the `EDPE_SUPPRESS_AUTO_RESIZE` gate).

| Arm | Worktree | Commit | dxgi.dll sha256[0:12] | Env |
|---|---|---|---|---|
| G-B2 (bug candidate IN) | `...\worktree\0d4df1\game-gb2` | `9f539f8` | `2E5206F22667` | unset |
| G-B2x (trigger removed) | `...\worktree\0d4df1\game-gb2x` | `954b59d` | `23947FE00B44` | unset (gate compiled off = B1-like) |

Note: G-B2x uses the **branch diff** (suppress gate compiled to default-off path), not
the env var — same proven mechanism, no env plumbing in the game. Env `=1` remains a
fallback if you'd rather run one dll.

## Order: G-B2x FIRST (safe arm), then G-B2 (may lose flip — that is the measurement)

## Per-run procedure (both arms identical except dll)

1. Verify current game dir = GOOD snapshot:
   `& "$env:TEMP\opencode\edpe-test.ps1" Verify` — or hash-compare vs
   `C:\Users\maros\Development\GPU_Performance_Analysis\work\edpe-test\builds\GOOD-20261219-flipoff` (8/8).
2. Stage arm dll into game dir (`...\Elite Dangerous\Products\elite-dangerous-odyssey-64`):
   copy `game-gb2x\build-nmake\dxgi.dll` (or `game-gb2`) over game `dxgi.dll`.
   Game `edpe.ini`: **`[Latency] D3D11FlipModel=1`** (bad-era shape: tearing default-on,
   waitable 0), DEV=1 for richer log. Record dll hash after copy:
   `Get-FileHash dxgi.dll` must match the table above.
3. Launch game YOURSELF. Session script (same both arms, ~5 min): main menu → in-game
   pause menu open/close ×10 → settings graphics page open/close ×5 → alt-tab out/back
   ×3 → ship menu tabs ×5. Note wall-clock times of each churn block in a text file.
4. Exit game. Copy `edpe.log` → `%TEMP%\opencode\gb2x-run.log` / `gb2-run.log`.
5. Restore GOOD snapshot dll set + hash-verify 8/8 (F10 rule: verify vs GOOD, never
   trust LATEST.txt restore).

## Gates (grep the run log)

| Gate | G-B2x expectation | G-B2 expectation |
|---|---|---|
| `post-SetFullscreenState ResizeBuffers failed` count | **0** | ≥1 per churn cycle that re-enters exclusive (menu/alt-tab) |
| `reverted to Borderless` lines | 0 | possible (exclusive-fs branch — game-only path, never fired in bench) |
| reconstruction alive after churn: `commitMainCamera` markers / DEV camera-delta summaries advancing frames | advancing | stalls after flip abandonment (bad-era pattern) |
| `[WARN]`/`[ERROR]` | 0 | record verbatim |

## Verdict rule

G-B2x clean + G-B2 shows fail-lines ⇒ live-game A/B confirms the offline ladder.
G-B2 clean too ⇒ churn pattern in real game differs from bench (timing/occlusion);
record and re-plan — do NOT declare failure of the theory from one run, bench was
regime-sensitive too.

## EXECUTION RESULT (2026-12-19) — kit defect, arms were NOT A/B

G-B2 ran as designed (7 fail+revert, 1:1 with SFS pairs; log `gb2-run.log`).
G-B2x ran the WRONG configuration: kit staged the 954b59d dll with env UNSET. The
suppress gate is an ENV kill-switch (static, default off) — unset means the dll behaves
EXACTLY as B2. Result: 8 fail+revert (log `gb2x-run.log`), zero suppress-log lines.
That is expected behavior, not a theory refutation: bench proved env=1 → 0 fails ×8.
Kit error, own it: "same dll, env flips it" was known; staging table listed env unset
for both arms.

## Corrected arm G-B2x-v2 (re-run required)

Same staged dll `23947FE00B44` stays. Launch via:
`$env:EDPE_SUPPRESS_AUTO_RESIZE='1'; & '<game exe>'; Remove-Item Env:EDPE_SUPPRESS_AUTO_RESIZE`
Gate additions: `auto-resize suppressed` log line count ≥1 (proves env reached process);
then fail+revert expected 0, `reverted to Borderless` expected 0.

## Rollback anytime

GOOD snapshot restore (step 5). Game never launched by tooling.
