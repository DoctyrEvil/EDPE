# F4 record — census audit post-merge (run r20261218-114644)

Merge commit (V6a): `5b0ed84bebec86605102b1e5c10727287e23feeb`, parents `a4a8b59` + `5530f52` (v0.10.0) — two parents verified via `git log -1 --pretty=%P`. Status clean after commit.

Marker counts (HEAD blob, python-decoded copy `merged_census_decoded.txt`; grep = exact substring per line):
- `scene_map_target_valid`: **11** @ 2049, 7286, 9331, 9342, 9393, 11206, 11373, 11381, 11720, 17544, 18539 — probe parity ✅
- `census strong ref`: **4** @ 7277, 9384, 11364, 11711 — probe parity ✅
- bare `scene_map_target.store(`: **0** — probe parity ✅ (all six upstream store-only sites converted to F1 exchange path)

Diff review (`census-diff-a4a8b59-HEAD.txt`, 10 hunks, ~6 KB): removed F1-marker lines = **0**, added F1-marker lines = 0. Hunks are additive upstream features (includes, pacing-state bits, FG snapshot additions) at non-F1 sites; no upstream hunk replaced an F1 exchange/AddRef block. Review note per card gate: PASS.

Encoding correction applied to this run's understanding: `context_census.cpp` blob is UTF-8 (decode via utf-8-sig path in python; the `utf-16` decode branch was never taken — files are not UTF-16, prior AGENTS note about version.cpp being UTF-16 applies to that file only).

Artifacts: `census-diff-a4a8b59-HEAD.txt`, `merged_census_decoded.txt` (marker dump source).
