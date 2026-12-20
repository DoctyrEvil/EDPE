# FROZEN predictions - flip-min-repro

Frozen BEFORE execution. Snapshot of the plan ladder table + delta-attribution note.
Source: flip-min-repro.md sha256[0:12]=8b787fdba453, 2026-12-19.
AMENDMENT (pre-execution, before any build ran): plan Ref header corrected - the
v0.9.1 tag OBJECT is 4e7d904; the tag COMMIT (v0.9.1^{commit}) is 4d341f1, and
B0 derives from 4d341f1. Predictions themselves unchanged; only the sha literal
in the ladder B0 row is corrected. This file is NEVER edited
during the run; results go to hookbench-churn-results.md (arms 27+). A rung
contradicting a prediction is recorded as a surprise per principle 4, never by
editing this file.

Build ladder:

| # | Build | Derivation | Prediction if two-mechanism story holds |
|---|---|---|---|
| B0 | v0.9.1 stock `4d341f1` | tag checkout | EDPE present, never resizes post-SFS → behavior matches system-dxgi control: survival dominated by the platform's `0x887A0022` re-entry refusal (banked 1/8, arms 25/26); churn deaths expected regardless of EDPE; `0x887A0001` recovery-fail count 0 (no code path exists) |
| B1 | v0.9.1 + `fe83017` | clean apply (direct child — verified) | upgrade active, **no SFS hook exists at this commit** (verified absent): no recovery spam possible; survival expected ≈ B0 (refusal-dominated). Any churn sensitivity vs B0 = finding, per principle 4 |
| B2 | v0.9.1 + `fe83017` + `96d374c` | cherry-pick `96d374c` onto b1; manual resolve expected (missing `FrameLimiter`/`LatencyManager` symbols at fe83017, findings F1); resolve per T4 rule | per-cycle signature: `post-SetFullscreenState ResizeBuffers failed (hr=0x887A0001)` in every cycle of each survivor run — **minimal toxic pair**. Permanent abandonment NOT claimed at this rung (Q4 contingency) |
| B2x | B2 + suppress-flag commit (see T5; `EDPE_SUPPRESS_AUTO_RESIZE=1` skips needsResize set) | one commit on B2 branch, default behavior identical to B2 | with env=1: back to B1 behavior = **fix candidate validated**, not a kill-switch-build claim |

Delta attribution note (principle 1): B2's delta vs B1 is the cherry-picked `96d374c` diff
only — the 5 intervening commits (`79aadd1`, `64a36e7`, `976e779`, `cd8d9b6`, `1e2822c`)
are deliberately NOT in B2. If the cherry-pick cannot apply without pulling LatencyManager
et al., T4 records that honestly and B2 is re-labeled "96d374c + minimal required context";
the claim then is `96d374c`-centric, not `96d374c`-alone.
