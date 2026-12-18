# F2/F3/F5 record — merge conflict resolution (run r20261218-114644)

## F2 — src/nvidia_sl_fg_backend.cpp conflict
- `git merge v0.10.0 --no-ff --no-commit` → exactly ONE conflict (matches merge-tree probe): this file; `context_census.cpp` auto-merged clean (19389 lines, 0 markers).
- Conflict hunk: Impl struct member block. Ours side empty; theirs = 5 upstream Phase-17 members (`SlInputSampleGate`, `pclSetMarkerForInput`, `telemetryMutex`, `reflexTelemetry`, `lastReflexStatePollTickMs`) + upstream's `bool hasCachedDlssgOpts = false;` inside the guard.
- Resolution: kept ALL 5 upstream members, dropped ONLY the upstream decl line (line "bool hasCachedDlssgOpts" excluded); our carried decl survives with its trailing rationale comment intact.
- Post-resolution greps (decoded copy, UTF-8 no-BOM CRLF working tree):
  - decl line = **735**, text `bool hasCachedDlssgOpts = false;  // plain bookkeeping; read only in guarded paths (SDK-less builds compile)` — rationale comment SURVIVED.
  - first guard `#if defined(EDPE_ENABLE_STREAMLINE) && EDPE_ENABLE_STREAMLINE` after decl = **737**. 735 < 737 ✅ order gate.
  - zero conflict markers; `SlInputSampleGate inputSampleGate;` present (upstream member kept).
- Encoding note (incident, recovered): first resolution attempt wrote the file with a mangled encoding (declared utf-16, wrote utf-8 → 6097-line mojibake). Recovered via `git checkout --merge -- <file>` + redo writing raw UTF-8 bytes. File-at-rest truth: `git show` blobs at BOTH refs are UTF-8 no-BOM with **bare LF**; working tree normalizes to CRLF (autocrlf); `git diff` stays clean. Earlier "UTF-16 sources" belief was a PowerShell `>` redirect artifact — the file itself never was UTF-16.

## F3 — tools/fetch_fsr4_runtime.py (kept OURS)
- Auto-merged to ours side. `Select-String 'AGILITY_SHA256 = '` line **56** = `"9e47f236fd3244ad88443a61f7d549eced052b42cb9bd78bbeb35a5918c25bb9"` ✅ full lowercase equality; line number recorded = 56.

## F5 — merged guard condition text (citation source for F8)
- Merged decl-preceding guard at :737: `#if defined(EDPE_ENABLE_STREAMLINE) && EDPE_ENABLE_STREAMLINE` — identical to pre-merge `v0.10.0:735` text (findings F1). Mechanism-naming condition satisfied for any future guard-bug draft.

## Status
- `git status` unmerged paths: none remaining (conflict staged). Census audit (F4) runs after V6a commit, per card order.
