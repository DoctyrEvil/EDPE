# Card — flip-exclusive-standdown REV1

**Branch/base:** ship worktree `C:\Users\maros\.local\share\opencode\worktree\0d4df1\ship-e8702e4`, detached `origin/master@e8702e4`
**Scope:** close out v0.10 exclusive-fullscreen flicker + R3 minimize-judder triage; ship F-A+F-B+F-C, run X1/X2 experiments, commit, document, restore.
**Plan:** `.opencode/plan/flip-exclusive-standdown-rev1.md` · **Findings:** `docs/branches/perf_fsr4-memo-on-45/findings-flip-exclusive-standdown.md` (pre-E6g/E6h; T5 updates it)
**Evidence:** `%TEMP%\opencode\e6{a,c,d,e,f,g,h}-run.log`, `e8702e4-repro.log`; findings doc @3aa5e93 carries A1–A10 (pre-E6g/E6h); E6g/E6h evidence lives in the banked logs until D1 extends the doc

## Goal
Exclusive users: flicker loop dead, mode-UI honest status, R3 localized or honestly parked. Ship diff committed in 2–3 clean commits. GOOD snapshot restored.

## Principles (same numbering as plan)
P1′ no unconditional EDPE `SFS(FALSE)` — exception: F-C once per chain, `flipUpgraded && exclusiveSeen`, logged; gate = ≤2 identified hits (L233, F-C site). P2 permanent stand-down after exclusive entry. P3 windowed chains untouched. P4 F-B = complete fix for mode-1 users; R3 mitigation predicted, T3-measured. P5 fail-open; bounded retries ≤16 + single abandon line. P6 one stand-down log per chain. P7 no pacing claim without instrument.

## Combined table

| ✔ | # | File or Step | Line | What changes | Sev | Gate (proof of done) |
|---|---|---|---|---|---|---|
| ☐ | F1 | src/dxgi_observer.cpp | ejection site = F-C block in ship-worktree dxgi_observer.cpp (no base-ref line) | X1: (i) add `creationBufferCount` to HookTable, capture at chain creation (field does not exist — verified grep zero hits); (ii) `ResizeBuffers1` via QI (`IDXGISwapChain3` already used at base ref L106/L120/L339) with explicit DISCARD desc, count = `creationBufferCount` clamped ≥2, full desc + QI hr + call hr logged | M | compiles; bench-only build |
| ☐ | V1 | Step | | pre-X1 positive control: plain-`ResizeBuffers` flip-flag (tearing) probe on bench chain BEFORE X1, hr == S_OK banked; then bench keep-exclusive arm (`hookbench --cobra-desc 1 --sfs-churn 30 --keep-exclusive 1`) | M | GREEN = ResizeBuffers1 hr==S_OK AND class proof (re-QI sc3 OK; flip-flag probe now fails any-error, hr logged — post-X1 code unmeasured, A4 codes are pre-X1) per the recorded positive control. S_OK+proof-fail = reportable RED (Q-R1). Exit 10 never decides. |
| ☐ | F2 | src/dxgi_observer.cpp | eject path | X1 RED ⇒ revert F1 code; GREEN ⇒ keep, rides commit (a) | M | worktree state matches verdict |
| ☐ | V2 | Step | | LIVE (USER-LAUNCH, X1-green only): exclusive→borderless commit + minimize cycle | M | USER verdict banked — negative verdict on X1-green is still recorded (feeds D3 "unproven"); commit works visibly = R1/R2 dead |
| ☐ | F3 | src/dxgi_observer.cpp or census | new block | X2: `SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART/MINIMIZEEND, WINEVENT_OUTOFCONTEXT)` installed on a message-loop thread (game UI thread or dedicated pumping thread; non-pumping = silently silent), log once per transition + chain class + present cadence ±2 s; fallback census frame-gap detector | S | compiles; zero per-frame cost (event-driven, P7) |
| ☐ | V3 | Step | | LIVE (USER-LAUNCH): F-B config, minimize×5 + Q-R4 piggyback: exclusive→borderless commit attempt under F-B (closes red-path gap; E6d covered only the other direction) | M | transition lines in log; frame-gap deltas; USER pacing verdict (clean/stutter) recorded — answers Q-R3/Q-R4. Red path: validates P4's F-B prediction; green path: X1 side-effect only (chain stays flip) |
| ☐ | V4 | Step | | ctest full run (fresh measurement; do not inherit A3) | M | all pass except `upscaler_dejitter` **observed failing this run** (name-gated); ctest id `cfg_display_mode_preskip` (from tests/cfg_display_mode_preskip_test.cpp) passes |
| ☐ | C1 | Step (ship worktree) | | branch `fix/flip-exclusive-standdown`; commit (a) after F2 verdict applied: dxgi_observer.cpp + tests/cfg_display_mode_preskip_test.cpp (explicit `git add`) + CMakeLists.txt; X1-green ⇒ X1 rides own commit (a2) atop (a), T2-negative reverts (a2) before merge, (a) untouched; X1-red ⇒ reverted, no extra commit; commit (b): nvidia_sl_fg_backend.cpp (A2); optional (c) `probe(focus):` X2 only if T3 yielded localization — dropped (not committed) if T3 inconclusive and probe stays silent | M | explicit staging per file (no `-a`; imgui submodule); `git status` clean in ship worktree; full build from the committed tree, dll sha256 recorded into findings doc (T5) |
| ☐ | D1 | docs/branches/perf_fsr4-memo-on-45/findings-flip-exclusive-standdown.md | §2/§3/A9 | add E6c–E6h entries, R3 (user-reported, report-date-only), hash-forensics note (sweep roots named; F2C5903FE3E9 in no dll artifact; fix-family hashes found: 6D775460A8DB, 0E5D4D605EAA, AD3BAEBD7DAF, 0865AFC5A89E), close E6f anomaly — closure wording sourced from banked logs (e6f-run.log silent-exhaustion + e6g-run.log live abandon line), not from the plan | S | no stale claims; evidence classes inline |
| ☐ | D2 | docs/branches/perf_fsr4-memo-on-45/card-flip-exclusive-standdown.md | ledger | rows E6c–E6h + F-C line + P1′ formal amendment (exception clause + gate wording) | S | ledger matches banked logs |
| ☐ | D3 | issue draft (new doc, same folder) | | v0.10 regression framing: flicker A1 fixed by F-A/F-B (loop suppression); R3 user-reported, mitigation-only (F-B), no minimize fix shipped; exclusive→borderless: X1-path pending T1/T2, game-side restoration unproven (E6g); A2 SDK-less build regression; pacing datapoint; recommended config: game FullScreen=1 (F-B pre-skip fires and chain never exists; ini flip=1 is the already-shipped default, stated as context only) | S | every claim traces to a banked artifact; predicted-vs-measured labels intact |
| ☐ | V5 | Step | | restore GOOD snapshot `...\builds\GOOD-20261219-flipoff` (8 files, verify own hashes.txt) + xml=1 (user preference; GOOD dll flip-off ⇒ pre-skip irrelevant) | M | 8/8 hashes match; game dir = GOOD |
| ☐ | D4 | docs/branches/perf_fsr4-memo-on-45/plan-flip-exclusive-standdown-rev1.md + card-flip-exclusive-standdown-rev1.md (swift-squid) | whole files | derived copies of the final plan text and reviewed card (`.opencode/plan/` is gitignored; plan T7) | S | byte-equal to the final post-T5 text captured at commit time (post-T5 edits count; review-clean carries over only for unedited content) |

## Engine sketch (X1, F1)

```cpp
// inside ejectFlipChainToWindowed, after plain origResize refusal:
// scDesc = GetDesc result already taken at the ejection site; rFlags = flags derived there.
// Do NOT call GetDesc a second time on this path.
IDXGISwapChain3* sc3 = nullptr;
const HRESULT qiHr = swap_chain->QueryInterface(__uuidof(IDXGISwapChain3), (void**)&sc3);
HRESULT x1Hr = E_NOINTERFACE;
if (SUCCEEDED(qiHr) && sc3) {
    DXGI_SWAP_CHAIN_DESC1 d1{};
    d1.Width = 0;   // 0 = preserve current size: class-change-only experiment (plan T1)
    d1.Height = 0;  // nonzero dims would add a resize-to-size variable and corrupt GREEN
    d1.Format = scDesc.BufferDesc.Format != DXGI_FORMAT_UNKNOWN
        ? scDesc.BufferDesc.Format : DXGI_FORMAT_R8G8B8A8_UNORM;
    d1.SampleDesc.Count = 1;
    d1.BufferCount = tbl->creationBufferCount >= 2 ? tbl->creationBufferCount : 2u; // DISCARD needs >=2
    d1.BufferUsage = scDesc.Usage ? scDesc.Usage : DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d1.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;   // bitblt class
    d1.Flags = rFlags & ~static_cast<UINT>(DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING | DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT);
    // arg1 BufferCount must equal d1.BufferCount: 0 is legal only for FLIP effects;
    // 0 with DISCARD = E_INVALIDARG arg-validation, which would fake a driver refusal (Q-R1).
    x1Hr = sc3->ResizeBuffers1(d1.BufferCount, nullptr, &d1, nullptr, nullptr);
    sc3->Release();
}
// log full desc + qiHr + x1Hr; class proof per V1 gate. Ejection is one-shot, never on the Present hot path.
```

## Reuse vs add-new
Reuse: HookTable slot machinery (`kResizeBuffers1` constexpr L37 — F1 calls the real vtable via QI, not the `kResizeBuffers1` hook slot); ejection site = F-C's eject function in the worktree (new-in-worktree, no base-ref name; base-ref analog: upstream L233 site inside `tryRecoverFlipSwapChainAfterFullscreen`); present-cadence machinery in `perf_overlay`/context_census (X2 fallback). Add-new: `creationBufferCount` HookTable field (capture at creation; verified absent); X1 desc block (~20 lines, ejection path only); X2 WinEvent sink (new mechanism, event-driven).

## Open
Q-R1 X1 acceptance (V1); Q-R2 commit visibly works on green (V2); Q-R3 stutter locus (V3); Q-R4 exclusive→borderless under F-B (V3); Q-R5 250 ms throttle relevance (measure only if pre-skip ever misses).

## Gates/rules
USER-LAUNCH ONLY (V2/V3). No push without explicit request. Dll lineage hash-recorded at every deploy. Restore GOOD after any session. X1 code never on Present hot path; X2 event-driven only (P7). P1′ gate re-checked at C1: `origSetFs(.*FALSE` ≤2 identified hits.
