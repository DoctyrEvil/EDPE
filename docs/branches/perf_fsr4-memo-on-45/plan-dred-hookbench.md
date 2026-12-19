# Plan — dred-hookbench: quantified perf diagnostics (offline hookbench → in-game confirmations → preservation)

**Ref:** `origin/feat/hookbench@96f9142` (hookbench tool source; fixed for this run).
EDPE branch refs cited as `origin/...` or archive shas (`a4a8b59`, `db72d53`, `486fefc`); evidence via
`git show <ref>:<path>` or banked archives, never local working tree.

## Problem

User observation: the last flip-off session "runs extremely well"; previous sessions did not. The
flip-on era is exactly the backup-stamp entry `20261219-013000` (`db72d53`, ini `D3D11FlipModel=1`).
File-to-file comparison (2026-12-19, harness repo) proved the deployed binary is NOT the main variable:

- Deployed `dxgi.dll` sha256 `2b47551533ef...` == archive `builds\486fefc\dxgi.dll` exact match.
- Backup-stamp chain (`work\edpe-test\game-backup\<stamp>\dxgi.dll`): the "clean era" ran `a4a8b59`
  (`c6aa4e0c...`, backups 20261217-182607 / 20261218-132604), the "bad era" ran `db72d53`
  (`584b6208...`, backup 20261219-013000, ini `D3D11FlipModel=1`), current good run runs `486fefc`
  with ini `D3D11FlipModel=0`.
- Remaining good-vs-bad ini delta: `FsrVelocityFactor` 1.00→0.50, `ShowPerfOverlay` 0→1,
  `DEV` 0→1 (plus cosmetic menu geometry).

Open claims needing numbers, not feelings:

1. Does the `a4a8b59`→`db72d53` (Phase-17 merge)→`486fefc` binary chain carry any CPU hook-cost delta?
2. Does `DEV=1` + deployed `edpe_debug.dll` cost measurable CPU time (user hypothesis: could debug
   code *improve* performance)? Code read says no improvement path exists; cost side unmeasured.
3. Does the current known-good file set reproduce its own stability/pacing on demand (preservation)?

Banked evidence (harness repo `GPU_Performance_Analysis`):
- Flip findings: EDPE branch `docs/branches/perf_fsr4-memo-on-45/flip-revert-rearm.md` (workaround-A proof).
- PresentMon: `baseline/driver-results/20261219-112648-perf_fsr4-memo-on-45@486fefc\` — flip-off FSR4
  captures: Hardware Independent Flip 100%, 0 transitions, unshown 0.0%, med 5.68 ms / p99 5.98 ms /
  cadCV 0.02 (GPU-headroom scene); CPU-bound scene cadCV 0.09–0.16, present path clean.
- Commits `96eccc5`, `7b222ad` (captures + rows), `3ce1008` (longplay row).

## Design principles

1. **Offline tier-1 only.** hookbench tier-1 (submission-cost bench, preset-defined call mix +
   Present, QPC
   timed) runs without game, SDK, admin. Tier-2 exports (`EDPE_BeginDrawHooksForTest`,
   `EDPE_SetSceneDepthForTest`, `EDPE_TestFgPresent`) are absent from the probed set — deployed
   dxgi.dll (sha256 `2b47551533ef...abd88968`, == archive `486fefc`; all three exports probed
   absent in both utf-16 and ascii encodings, re-probed 2026-12-19) + the sweep archives
   (the string-probe ran on deployed/`486fefc` only; `a4a8b59`/`db72d53` dxgi.dll hashes were
   verified today against the banked backups, but their tier-2 export string-probe was not run —
   they rest on backup-hash identity) — tier-2
   configs are out
   of scope. (The `-tier1(no-export)` rename at
   `run.ps1:511-519` fires only when tier 2 is requested via `-DrawHooks`/`-Tier2` AND the config
   carries a build lacking the export; T3 passes neither flag, so archives run unrenamed.)
   Falsifiable: any sweep command carrying `-DrawHooks`/`-Tier2` = scope violation.
2. **Overhead = proxy − system.** Same rig, same driver, same round count; EDPE cost per phase is the
   dxgi.dll-beside-exe run minus the system-DLL run (`tools/hookbench/README.md`, `summarize.py`).
   A cross-build comparison is valid only with the system baseline re-run per build.
3. **Delta significance = round spread.** `summarize.py` reports median-over-rounds and spread
   (max−min). A build-vs-build or DEV-vs-DEV delta smaller than the round spread is not a finding.
4. **DEV A/B uses one binary.** Activation (`debug_hook.cpp`): `EdpeDebugTick/Frame(devMode)` return
   before `tryLoad` when `devMode==false` (L217/L218, L225/L226); with `DEV=1`, `tryLoad` loads
   `edpe_debug.dll` if the file exists (exists-check L128, `LoadLibraryExW` L130). In-game this is
   log-proven on the deployed binary (pid 19564: "edpe_debug.dll loaded (developer test build)";
   per-frame module diagnostics come from the module itself, `edpe_debug.cpp:665` at
   `fork/tools/edpe-debug`). The deployed `dxgi.dll` (= archive `486fefc`, byte-exact) contains the
   host handshake strings (`edpe_debug.dll`, `EdpeDebugInit`, "loaded (developer test build)");
   the separate `fix/debug-module-QA` lineage names the call sites `EdpeDebugTick/Frame`. Whether
   the handshake fires under hookbench (no game ImGui/menu context) is UNMEASURED — T2 smoke
   decides: if the debug dll loads in-arm, the offline DEV A/B is real; if not, T4 is vacuous and
   the DEV cost question belongs to in-game U1 alone. Deployed `dxgi.dll` identical across arms —
   only ini/dll presence flips; no rebuild. Falsifiable: any DEV A/B pair with differing dxgi.dll
   hash = invalid, discard.
5. **In-game tests stay user-launched.** Harness iron rule: never launch ED automatically; captures
   are manual-trigger via the debug module's Capture button (F7 live proof, findings F7; `AutoCapture=0`
   in the deployed `edpe_debug.ini`).
6. **AMD driver guard.** Every hookbench invocation carries `--preset day`; preset-less invocation
   crashes `0xC0000005` on this driver (README Limits). On the sweep path run.ps1 forwards
   `--preset` only when non-empty (`if ($Preset)`, run.ps1:566/:809), so `-Preset ''` is banned too.
7. **Preservation before progress.** The known-good file set is snapshotted with hashes before any
   further deploy. V0 audited `edpe-test.ps1` Deploy: it writes only DEV/EnableProfiler (L529-533),
   Backend/Mode/Preset (L541-543), Backend/Multiplier (L546-547) — and no `[Latency]`
   key at all, so `D3D11FlipModel=0` carries no Deploy regression risk (findings F6). The audit
   still precedes any future deploy, not after.

## Existing inventory (at refs above)

hookbench tool (`origin/feat/hookbench@96f9142`, `tools/hookbench/`):
- `hookbench.cpp` — per-frame QPC submission timing; phases `mixed|draw|map|sampler|rt`;
  `--mix cbSmall=N,cb192_208=N,cbMid=N,cbLarge=N,vertex=N,index=N,otherBuffer=N,cb5376=N`
  (full key list, hb-cpp L1235); `--preset` parsed at hb-cpp L196-203 (default `none` at L101;
  auto-day only under `--self-test`, hb-cpp L1265-1272 — preset-less normal runs stay `none`, the
  README L108-110 crash case); heartbeat
  `frame <n> fg=<0|1> present_ms=<x>`; JSON out with `present_ms_median`, `per_call_ns`.
- `run.ps1` — `-Builds <sha>,<sha>` from archives `builds\<name>` or build dirs; `-Rounds N`
  (default 3); `-Phases 'mixed,draw,map,sampler,rt'` default (`run.ps1:40`); system-DLL baseline per
  config; `-Preset day` default (`run.ps1:74-76`); `-SwitchBuilds <names>` names builds for which
  each run splits into `-fp-on`/`-fp-off` configs (split at `run.ps1:378-383`; auto-detect when
  the parameter is unbound uses a `DrawHookFastPath` binary grep, `run.ps1:367-375`; the split's
  config pair toggles both switches together, `run.ps1:379-380`). **Staging constraints
  (measured):** every build-staged `edpe.ini` is written
  with `[Overlay] DEV=0` (`run.ps1:348`) and only archive-staged dlls are copied
  (`Copy-Item (Join-Path $src '*.dll')`, `run.ps1:311`) — no DEV or debug-dll parameter, so
  `run.ps1` alone cannot produce a DEV=1 arm.
- `summarize.py` — per phase: median over rounds, EDPE overhead = proxy − system, spread max−min.
- `bisect-run.ps1` — `git bisect run` wrapper, `-Metric <phase> -Threshold N`, exit 0/1/125.
- `present_mode_timeline.py` — PresentMon flip→copy transition + unshown-share analyzer (ran on the
  banked `20261219-112648` captures this session; harness repo commit `96eccc5`).
- README Limits (README L299-304): cannot reproduce in-game flip→copy judder (small window, never
  reaches Hardware Independent Flip). Absence of exclusive-FS transition code: verified this session
  via `git show origin/feat/hookbench:tools/hookbench/hookbench.cpp` — 0 `SetFullscreenState` hits,
  5 `Present(` hits (Present-only harness). Falsifiable: any `SetFullscreenState` hit in that blob
  refutes it. FSR4-on-real-content and reconstruction-path limits are tier-scope text
  (README ~L325-333), not Limits-section claims.

Archives (`GPU_Performance_Analysis\work\edpe-test\builds\<sha>\`, dxgi.dll hash verified today):
- `a4a8b59` — `c6aa4e0c...` 14 106 624 B (pre-v0.10 clean era).
- `db72d53` — `584b6208...` 14 175 232 B (Phase-17 merge, bad era).
- `486fefc` — `2b475515...` 14 176 256 B (deployed, good era; dirty tree = inert resize-retry code).

Deploy support (`fork/tools/edpe-debug` branch, driver + module):
- `tools/edpe_debug/edpe-test.ps1` — Deploy/Collect/Restore; `-NoDev` = clean release deploy
  (removes `edpe_debug.dll`/`edpe_debug.ini`, writes `DEV=0`); `-ModuleOnly`; Deploy patches edpe.ini.
- `tools/edpe_debug/module/capture_section.inc` (`fork/tools/edpe-debug`) — `startCapture` (L204)
  calls `g_host->selectProvider(provider)` itself (L248, return value discarded at this ref),
  forces FG off for the off-windows (L249), and saves state for restore (getState L231; the
  restore is `setState(savedBackend, savedMode, savedFsr4)` at L300 in the stop path); refuses
  cleanly when `isFsr4Available()==0`
  (L212). Note: newer harness revisions add a `selectProvider != 1` refusal check — not at this ref.
- `tools/edpe_debug/analyze_capture.py` — per-phase table incl. cadence CV, unshown share.

Debug module cost surface (`fork/tools/edpe-debug` host hook + branch HEAD `src/context_census.cpp`):
- Host hook loads `edpe_debug.dll` when the file exists (`debug_hook.cpp` tryLoad L128/L130); ini
  `[Overlay] DEV` gates the Tick/Frame calls (L217/L225). Host API = manager getters + menu-click
  setters.
- DEV-gated branches in census (e.g. `context_census.cpp:6119` upscale-evaluated fallback,
  `:13127` native-src logging; both re-verified this session via `git show HEAD:src/context_census.cpp`
  — findings F8 records the re-verification); jitter logger gated additionally by `LogEnabled=0`
  (deployed ini).

**Does NOT exist / must be added:**
- hookbench is NOT merged into `perf/fsr4-memo-on-45` (merge-base exit 1) — tool built from a separate
  checkout of `origin/feat/hookbench`; compared builds come from archives, never rebuilt.
- No snapshot dir of the known-good file set yet (Phase 3 preservation adds it).
- ~~Whether `edpe-test.ps1 Deploy` rewrites `[Latency] D3D11FlipModel`~~ — answered by V0/F6: no
  `[Latency]` write exists in the script; nothing to add.
- No banked hookbench rows yet; `results.csv` append-only via `tools/results_add.py add`.

## Fix surface

No product-code fix. All measurement mechanisms:

| Question | Mechanism | Where |
|---|---|---|
| Build-cost delta | offline sweep, per-round sampling loop | hookbench `run.ps1` + `summarize.py` |
| DEV/debug-module cost | offline A/B: manual per-config runs outside `run.ps1` (it writes `DEV=0` into every build-staged ini, `run.ps1:348`); ini flip between arms, one binary; dxgi.dll + edpe_debug.dll staged beside hookbench.exe (the `--require-edpe` co-location gate, hb-cpp L1306-1316; the debug module resolves beside the dxgi.dll, `fork/tools/edpe-debug:...debug_hook.cpp:115-121`) | hookbench.exe direct + `summarize.py`-style stats |
| DEV cost in-game | user-launched manual capture, `-NoDev` vs current deploy | game folder + Capture button |
| Stability reproduction | user-launched longplay + log triage | game folder + Collect |
| Preservation proof | file snapshot + sha256 manifest, static compare | `work\edpe-test\builds\GOOD-20261219-flipoff\` |

## Tasks

- **T0 — Preservation snapshot (before anything else).** Copy deployed `dxgi.dll`, `edpe.ini`,
  `edpe_debug.ini`, `edpe_debug.dll`, `D3D12\D3D12Core.dll`, `amd_fidelityfx_*.dll` to
  `work\edpe-test\builds\GOOD-20261219-flipoff\` + `hashes.txt` (sha256, size). Gate: every hash in
  hashes.txt re-matches the live game folder; `D3D12Core.dll` matches pin
  `9e47f236fd3244ad88443a61f7d549eced052b42cb9bd78bbeb35a5918c25bb9`.
- **V0 — Deploy-script ini audit (read-only).** `git show fork/tools/edpe-debug:tools/edpe_debug/edpe-test.ps1`
  → does Deploy write/normalize `[Latency]` keys? Record exact lines. Gate: answer written with
  file:line; regression risk to `D3D11FlipModel=0` classified yes/no.
  **ANSWERED (findings F6): No — Deploy writes DEV/EnableProfiler/Upscaler/FrameGeneration keys
  only, no `[Latency]` write; risk = NO.** Row kept as verification record.
- **T1 — Build hookbench.** Separate checkout/worktree at `origin/feat/hookbench@96f9142`;
  `cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-ninja
  --target hookbench` with `-DEDPE_BUILD_PROBES=ON` (REQUIRED for the target: README L56/L61
  "hookbench builds only with -DEDPE_BUILD_PROBES=ON"; tier-1-vs-tier-2 is a runtime export probe of
  the compared dxgi.dll, not a build flag — configure line: `cmake -S . -B build-ninja -G Ninja
  -DCMAKE_BUILD_TYPE=Release -DEDPE_BUILD_PROBES=ON` (README L56; without it `--target hookbench`
  fails). Gate: `hookbench.exe --version` exits 0 (confirmed: hb-cpp L218/L1243-1245) AND the T2
  smoke (see T2, not a duplicate run here) shows JSON phase lines AND `"proxy":true` in the arm-(b)
  output for the archive dxgi.dll. Tier-2-export absence was probed only on deployed + archive
  dxgi.dll (not every build); the `-tier1(no-export)` label appears only when tier 2 is requested
  (`run.ps1:511-519`), so tier-1-only is carried by the string-probe + T4's load check, not by
  absence of that label.
- **T2 — Smoke.** Run `hookbench.exe --preset day` with (a) no run-dir `dxgi.dll` → ordinary import
  resolution loads the system DLL for the baseline (hb-cpp header L3-5; the fail-loud
  require-edpe annotation at hb-cpp L1290-1293 confirms it); record medians only, no EDPE lines
  expected; (b) deployed `dxgi.dll` copied to bench dir with
  `--require-edpe 1` — exit 6 fires when the EDPE proxy never loaded OR when the loaded proxy is not
  next to the exe (hb-cpp L106/L207, exit-code table L1238, `return 6` at L1294-1300, co-location
  check L1306-1316; default `--require-edpe 0` would still exit 0 with `"proxy":false` if the proxy
  never attached). Game
  closed. Gate: (a) exit 0 + baseline medians recorded; (b) exit 0 with `"proxy":true` in the JSON.
  Additionally: arm (b) hand-stages `DEV=1` + `edpe_debug.dll` beside the dxgi.dll (run.ps1 cannot
  do this — F3). Exact arm-(b) ini, written by hand (do NOT claim parity with the deployed game
  ini): `[Upscaler] Backend=0 Mode=4 Sharpness=0.00 AutoSyncEliteConfig=0`,
  `[FrameGeneration] Backend=0`, `[Overlay] DEV=1`,
  `[Pipeline] DrawHookFastPath=1 UnmapFastPath=1 MapBounceMode=auto DepthStencilTracking=0`
  (the key set run.ps1's template writes for a build config, `run.ps1:338-356`; values pinned so
  both T4 arms differ only in DEV — note `DepthStencilTracking=0` here vs the template's default
  `$ds = 1`, `run.ps1:524`); check whether an
  `edpe.log` appears (beside `--out` = the run dir; exe dir for in-place runs,
  hb-cpp L1510-1512) and whether it contains the exact host line "EDPE debug: edpe_debug.dll
  loaded (developer test build)" (`fork/tools/edpe-debug:...debug_hook.cpp:174`) — this
  decides T4's validity (principle 4). If no log/load appears, the host handshake does not fire
  under hookbench: T4 becomes a no-op control (both arms measure the same unactivated state) and
  the DEV question moves to in-game U1.
- **T3 — Sweep A (build deltas).** `run.ps1 -Builds a4a8b59,db72d53,486fefc -Rounds 3
  -SwitchBuilds @() -Jitter 0` (archives; any explicit `-SwitchBuilds` — bound parameter,
  `run.ps1:367` — skips the auto-detect grep, keeping one config per build instead of an
  fp-on/fp-off split;
  `-Jitter 0` pins the default `@(0,1)` sweep (`run.ps1:39`, swept per build-config at
  `run.ps1:549-550`) because every `--jitter 1` round on these archives would exit 5 — the
  `EDPE_SetJitterTestOverride` export check at hb-cpp L1326-1332 precedes the run, writes no
  records, and lands only in `failures.txt` (`run.ps1:841-843`) — so the table rests on jitter-0
  rows only; system baseline configs sweep jitter 0 regardless (`run.ps1:549`)),
  default phases `mixed,draw,map,sampler,rt` (`run.ps1:40`; `-Preset day` is the run.ps1 default),
  system baseline per build. Game CLOSED (measured behavior: run.ps1 refuses while Elite runs,
  `run.ps1:207`). Gate: `summarize.py` table with per-build
  proxy−system overhead + spread, system baseline present per build.
- **T4 — Sweep B (DEV A/B), manual per-config runs outside `run.ps1`.** `run.ps1` writes
  `[Overlay] DEV=0` into every build-staged ini (`run.ps1:348`) and stages only archive dlls
  (`run.ps1:311`), so it cannot
  produce a DEV=1 arm. Validity precondition (T2, principle 4): if the debug dll does NOT load under
  hookbench with `DEV=1`, T4 is a no-op control (both arms measure the same unactivated state) —
  run it once to record that, then rely on U1 for the real DEV question. Procedure: bench dir holds
  `hookbench.exe` + deployed `dxgi.dll` + `edpe_debug.dll` beside that dxgi.dll (the module is
  resolved from the hook's own directory — the embedded-in-dxgi.dll side,
  `fork/tools/edpe-debug:...debug_hook.cpp:115-121`); arm1 staged ini `DEV=1`,
  arm2 identical ini `DEV=0` (module never loads at
  DEV=0 — dbg-hook L217/L218); run `hookbench.exe --preset day --require-edpe 1 --jitter 0` x3
  rounds each arm, same phases as T3 (`--jitter 0` pinned: `--jitter 1` would hard-require the
  `EDPE_SetJitterTestOverride` export, hb-cpp L1326-1332 exit 5; that export is absent in utf-16
  on the deployed dxgi.dll, ascii-present only — unprobed as a loadable export, so jitter 1 is
  off the table) — require-edpe guards against a silently
  system32-loaded arm producing a null DEV delta, and the fixed jitter keeps `summarize.py`'s
  `(config, jitter, phase)` keying (hb-sum L31) comparable. Gate: dxgi.dll hash
  identical both arms (principle 4) AND `"proxy":true` in every arm run's JSON; per-arm medians +
  spread computed with the same statistics `summarize.py` uses; DEV delta vs spread stated.
- **T5 — Bank offline rows.** One `results_add.py add` row per sweep (A, B) with medians, spread,
  verdict vs principle 3. Gate: `git -C <harness> log` shows commits; csv line count grows by 2.
- **T6 — Escalation (conditional).** If any A/B delta > spread: `bisect-run.ps1 -Metric <phase>
  -Threshold <median+spread>` between the bounding shas. Gate: bisect log names first-bad commit or
  declares no candidate.
- **U1 — In-game DEV=0 capture (user launches).** `-NoDev` deploy of the SAME `486fefc` binary
  (ModuleOnly-clean variant), user launches, settles same scene as the banked
  `20261219-112648-perf_fsr4-memo-on-45@486fefc` capture, manual
  Capture button; Collect; `analyze_capture.py --timeline` + `present_mode_timeline.py`. Compare vs
  banked capture (med 5.68 / p99 5.98 / cadCV 0.02; DEV=1 recorded: that folder's `edpe.ini` line
  103 reads `DEV=1`). Gate (U1 arm only — offline T2–T4 have no PresentMon data): U1 capture shows
  flip 100% + unshown <5% (chosen pass bound; the banked reference records 0.0%, so any nonzero
  unshown is already a regression signal); med/cadCV delta vs the banked DEV=1 arm stated with
  numbers. Restore
  DEV=1 deploy after (from GOOD snapshot).
- **U2 — Reference-config soak (user launches).** GOOD-snapshot file set, 60+ min flight + FS
  toggles; Collect; log triage. Gate: 0 `PRES-01`/revert lines AND reconstruction alive to exit
  (skip streaks only in menu/exit starvation) AND camera commits continuous
  (`commitMainCamera used block_cam_ok` advancing) — i.e. matches the pid-2088 longplay signature
  (flip findings doc). `[WARN]`/`[ERROR]` count is reported, not gated: benign DEV diagnostics
  do not fail the gate.
- **U3 — Optional FsrVelocityFactor probe (user launches).** Captures at 0.50 vs 1.00, same scene;
  isolates the last ini delta if user wants it. Gate: paired capture folders banked or row marked
  skipped-by-choice.

## Open questions

All "measure, not guess":
1. Per-phase EDPE overhead ns/call and ms/frame for `486fefc` on this rig (T2/T3 produce the numbers).
2. Is `db72d53` − `a4a8b59` hook cost delta > round spread? (T3)
3. Is `DEV=1` cost > round spread, offline and in-game? (T4/U1)
4. Round-to-round spread magnitude itself (sets the significance floor for all future A/B).
5. Does `edpe-test.ps1 Deploy` rewrite `[Latency] D3D11FlipModel`? **Answered (findings F6): No —
   no `[Latency]` write anywhere in the script.**
6. Does `-NoDev` deploy change any file other than removing debug module/ini + DEV=0? (U1 pre-check)
7. Does the felt "much better" survive quantification, or is it reverts+log-churn removal only?
   (U2 vs banked bad-era rows)
