"""Apply the EDPE debug hook to an EDPE worktree. Usage: apply_hook.py <edpe-tree> [--forensics]

Copies the hook sources into src/ and makes small, anchored edits (CMakeLists.txt source list, the D3D12 bridge DRED
calls, the ui.cpp include and frame calls, a log line for each game ResizeBuffers call in dxgi_observer.cpp). Exits non-zero
if an anchor is missing or ambiguous, so a drifted tree fails loudly instead of building without the hook.

The bounce-state summary in the timeline marker comes from EdpeDebugBounceSummary, which lives in
context_census.cpp on tracked refs (EDPE_BUILD_PROBES). On pre-test-module bases it does not exist:
the hook falls back to an empty bounce field, so the marker line stays honest (no counters) and the
injection never edits context_census.cpp.

--forensics adds a guard in PerfTracker that logs corrupt history indices and recovers. It is off by default because
it can hide the memory corruption it was written to catch.

Never run this against a branch you intend to push.
"""
import re
import shutil
import sys
from pathlib import Path

args = [a for a in sys.argv[1:] if not a.startswith("--")]
forensics = "--forensics" in sys.argv[1:]
if len(args) != 1:
    sys.exit(__doc__)
tree = Path(args[0]).resolve()
here = Path(__file__).resolve().parent

for src, dst in [
    (here / "edpe_debug_api.h", tree / "src" / "edpe_debug_api.h"),
    (here / "debug_hook.h", tree / "src" / "debug_hook.h"),
    (here / "debug_hook.cpp", tree / "src" / "debug_hook.cpp"),
    (here / "debug_dred.h", tree / "src" / "debug_dred.h"),
    (here / "debug_dred.cpp", tree / "src" / "debug_dred.cpp"),
]:
    shutil.copyfile(src, dst)


def edit(rel, pairs):
    path = tree / rel
    text = path.read_bytes().decode("utf-8")
    nl = "\r\n" if "\r\n" in text else "\n"
    text = text.replace("\r\n", "\n")
    changed = False
    for old, new in pairs:
        if old == new:  # upstream absorbed this edit; nothing to do
            continue
        if text.count(old) == 0 and new in text:  # idempotent: already applied
            continue
        if text.count(old) != 1:
            sys.exit("anchor count %d (need 1) in %s: %r" % (text.count(old), rel, old[:70]))
        text = text.replace(old, new, 1)
        changed = True
    if changed:
        path.write_bytes(text.replace("\n", nl).encode("utf-8"))


# Two CMake layouts exist across the EDPE branches: master/rehearsal compiles the proxy
# sources into a static EDPE_CORE (version.cpp in its source list, linked against
# EDPE_IMGUI), while feat/FSR4 compiles them straight into the EDPE_DXGI SHARED target
# (dxgi_proxy.def is its last source, imgui already linked). Pick the edit by layout and
# fail loudly when neither matches, so a drifted tree never builds without the hook.
# Layout test = target kind (SHARED proxy), not anchor presence: post-merge master carries
# BOTH source-list anchors, and the hook must join EDPE_DXGI there, not EDPE_CORE.
_cml_text = (_cml := tree / "CMakeLists.txt").read_text(encoding="utf-8")
_hook_srcs = "    src/debug_hook.cpp\n    src/debug_dred.cpp\n"
_cml_text = tree.joinpath("CMakeLists.txt").read_text(encoding="utf-8")
_hook_srcs = "    src/debug_hook.cpp\n    src/debug_dred.cpp\n"
_dxgi_shared = re.search(r"add_library\(\s*EDPE_DXGI\s+SHARED", _cml_text) is not None
if _dxgi_shared and _cml_text.count("    src/dxgi_proxy.def\n") == 1:
    if _hook_srcs not in _cml_text:
        edit("CMakeLists.txt", [("    src/dxgi_proxy.def\n", _hook_srcs + "    src/dxgi_proxy.def\n")])
        _cml_text = tree.joinpath("CMakeLists.txt").read_text(encoding="utf-8")  # hook sources now in the list
elif not _dxgi_shared and _cml_text.count("    src/version.cpp\n") == 1:
    if _hook_srcs not in _cml_text:
        edit("CMakeLists.txt", [("    src/version.cpp\n", "    src/version.cpp\n" + _hook_srcs)])
        _cml_text = tree.joinpath("CMakeLists.txt").read_text(encoding="utf-8")  # hook sources now in the list
else:
    sys.exit("no CMake source-list anchor (EDPE_DXGI SHARED + dxgi_proxy.def / EDPE_CORE version.cpp) in CMakeLists.txt")
# FSR4 API probe: the hook's AMD-provider introspection compiles against FSR4 methods
# (setFsr4Selected & co) that only exist on feat/FSR4 and its descendants. Define the gate
# from the tree itself so pre-FSR4 bases build with honest stubs instead of failing.
_fsr4_hdr = tree / "src" / "amd_fsr4_engine.h"
_has_fsr4 = _fsr4_hdr.exists() or "setFsr4Selected" in (tree / "src" / "upscaler_backend.h").read_text(encoding="utf-8")
_fsr4_def = "EDPE_DEBUG_HAS_FSR4=1" if _has_fsr4 else None
# Inject the define into whichever proxy target carries the hook sources (SHARED FSR4 layout
# = EDPE_DXGI, static master layout = EDPE_CORE). No-op when the define is not needed.
if _fsr4_def:
    # Inject into whichever target actually compiles debug_hook.cpp. The define must NOT land
    # inside an `if(OPTION)` block (e.g. the EDPE_CRASH_TEST guard): then it only compiles
    # when that option is on, and the hook's FSR4 introspection silently becomes stubs.
    # Prefer appending to the target's own add_library source list with a generator-free form:
    # re-declare compile definitions right after the add_library(...) that carries the hook.
    _hook_target = None
    for _t in ("EDPE_DXGI", "EDPE_CORE"):
        # non-greedy body: stop at the first ')' that ends the add_library source list
        _m = re.search(r"add_library\(\s*%s\b([^)]*)\)" % _t, _cml_text)
        if _m and "debug_hook.cpp" in _m.group(1):
            _hook_target = _t
            break
    if _hook_target is None:
        sys.exit("no target compiles debug_hook.cpp; cannot gate EDPE_DEBUG_HAS_FSR4")
    if _fsr4_def in _cml_text and re.search(
            r"target_compile_definitions\(\s*%s\b[^)]*%s[^)]*\)\n" % (_hook_target, re.escape(_fsr4_def)),
            _cml_text):
        pass  # already applied by a previous run: skip, do not duplicate the line
    else:
        _anchor = re.search(r"(add_library\(\s*%s\b[^)]*\)\n)" % _hook_target, _cml_text)
        if not _anchor:
            sys.exit("no add_library anchor for %s" % _hook_target)
        edit("CMakeLists.txt", [(_anchor.group(1),
            _anchor.group(1) + "target_compile_definitions(%s PRIVATE %s)\n" % (_hook_target, _fsr4_def))])
    _cml_text = tree.joinpath("CMakeLists.txt").read_text(encoding="utf-8")  # refresh for later probes
    # Hard verify: the define must be on the hook target OUTSIDE any if() block.
    _applied = False
    for _m in re.finditer(r"target_compile_definitions\(\s*%s\b[^)]*%s[^)]*\)" % (_hook_target, re.escape(_fsr4_def)), _cml_text):
        _before = _cml_text[:_m.start()].splitlines()
        _depth = sum(1 for l in _before if re.match(r"\s*if\s*\(", l)) - sum(1 for l in _before if re.match(r"\s*endif\s*\(", l))
        if _depth == 0:
            _applied = True
    if not _applied:
        sys.exit("EDPE_DEBUG_HAS_FSR4 is not at file scope for %s (inside an if block)" % _hook_target)
# debug_hook.cpp includes imgui.h and the proxy target needs EDPE_IMGUI's include dirs.
# master/rehearsal: EDPE_IMGUI is defined below EDPE_CORE, so add an explicit forward
# link (idempotent: rehearsal@e04f0f7 already carries the linked line). feat/FSR4: the
# proxy target already links EDPE_IMGUI PRIVATE, nothing to do.
_plain = "target_link_libraries(EDPE_CORE PUBLIC d3dcompiler dbghelp)\n"
_linked = "target_link_libraries(EDPE_CORE PUBLIC d3dcompiler dbghelp EDPE_IMGUI)\n"
_dxgi_imgui = "target_link_libraries(EDPE_DXGI PRIVATE EDPE_IMGUI"
if _plain in _cml_text:
    edit("CMakeLists.txt", [(_plain, _linked)])
elif _linked not in _cml_text and _dxgi_imgui not in _cml_text:
    sys.exit("anchor count 0 (need 1) in CMakeLists.txt: %r" % (_plain[:70],))
# DRED (Device Removed Extended Data) for the bridge's D3D12 devices: forced on before each device is created, devices
# registered after creation, polled once per frame from EdpeDebugTick. The calls are inline no-ops until debug_dred.cpp
# is linked, so test targets that compile d3d12_bridge.cpp are unaffected.
edit("src/d3d12_bridge.cpp", [
    ('#include "log.h"\n#include "renderdoc_support.h"\n',
     '#include "debug_dred.h"\n#include "log.h"\n#include "renderdoc_support.h"\n'),
    # Legacy pre-f3a4fd3 anchor (deviceFactory_->CreateDevice): removed upstream in f3a4fd3,
    # which replaced factory device creation with the system createDevice fn-ptr below.
    ("    hr = createDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device12_));\n",
     "    EdpeDredEnableForSystem(d3d12Module_);\n"
     "    hr = createDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device12_));\n"),
    ("    queue_->GetTimestampFrequency(&timestampFrequency_);\n",
     "    queue_->GetTimestampFrequency(&timestampFrequency_);\n"
     "    EdpeDredRegister(device12_.Get(), d3d11Device);\n"),
    ("void D3D11D3D12Bridge::shutdown() {\n",
     "void D3D11D3D12Bridge::shutdown() {\n    EdpeDredUnregister(device12_.Get());\n"),
])
edit("src/ui.cpp", [
    ('#include "ui.h"\n', '#include "ui.h"\n#include "debug_hook.h"\n'),
    ("    } // if (draw_menu)\n\n\n    ImGui::Render();\n",
     "    } // if (draw_menu)\n\n    EdpeDebugFrame(cfg.devMode, draw_menu);\n\n    ImGui::Render();\n"),
    # Anchor on the early-return body, not just the if: EdpeDebugTick must run every frame
    # (it logs timeline markers and polls DRED), so it goes before the return, not inside
    # the branch. The if-line alone would match a drifted tree and silently skip the tick.
    # show_menu is the frame's UI state (menu_visible.load() above): pass it so the marker
    # line and the module agree on one value instead of racing a second read.
    ("    if (!show_menu && !show_perf && !show_debug_view) {\n        std::lock_guard lock(input_mutex);\n",
     "    EdpeDebugTick(cfg.devMode, show_menu);\n    if (!show_menu && !show_perf && !show_debug_view) {\n        std::lock_guard lock(input_mutex);\n"),
])
# Log every ResizeBuffers call from the game, so a test can see whether a window change (for example a frame change
# after frame generation teardown, or a switch between windowed and fullscreen) made the game resize its swap chain.
edit("src/dxgi_observer.cpp", [
    ("    UINT width, UINT height, DXGI_FORMAT format, UINT flags) {\n    UiOnResize(swap_chain);\n",
     "    UINT width, UINT height, DXGI_FORMAT format, UINT flags) {\n"
     "    {\n"
     "        wchar_t rmsg[160]{};\n"
     "        swprintf_s(rmsg, L\"EDPE debug: game ResizeBuffers count=%u size=%ux%u format=%d flags=0x%X\",\n"
     "                   buffer_count, width, height, static_cast<int>(format), flags);\n"
     "        EdpeLog(rmsg);\n"
     "    }\n"
     "    UiOnResize(swap_chain);\n"),
])
# Bounce-state summary: EdpeDebugBounceSummary is declared in context_census.h and defined in
# context_census.cpp on tracked refs (EDPE_BUILD_PROBES). Pre-test-module bases have no such
# definition, so inject one at file scope right before ContextCensusOnPresent: the census object
# lives in an anonymous namespace there, so the hook cannot read it directly. The injected
# function owns its own CbMapBounce instance and reads only the counters that survive reset();
# mode/autoState/lastTripReason read 0 (Default), which is honest for a process-wide marker line
# and never touches game state.
edit("src/context_census.cpp", [
    ("void ContextCensusOnPresent(IDXGISwapChain* swap_chain, unsigned long long frame, UINT flags) {\n",
     "void EdpeDebugBounceSummary(wchar_t* out, size_t count) {\n"
     "    static edpe::CbMapBounce s_edpeDebugBounce;\n"
     "    swprintf_s(out, count, L\"bounce(mode=%d auto=%d tripped=%d reason=%d bounced=%llu flushed=%llu open=%zu)\",\n"
     "               static_cast<int>(s_edpeDebugBounce.mode()), static_cast<int>(s_edpeDebugBounce.autoState()),\n"
     "               s_edpeDebugBounce.isTripped() ? 1 : 0, static_cast<int>(s_edpeDebugBounce.lastTripReason()),\n"
     "               static_cast<unsigned long long>(s_edpeDebugBounce.bouncedMapCount()),\n"
     "               static_cast<unsigned long long>(s_edpeDebugBounce.flushedUnmapCount()), s_edpeDebugBounce.openSlotCount());\n"
     "}\n\n"
     "void ContextCensusOnPresent(IDXGISwapChain* swap_chain, unsigned long long frame, UINT flags) {\n"),
])
# Forensics (opt-in, --forensics): PerfTracker::onPresentStart once wrote through a garbage historyIndex_. The guard logs the
# corrupt values and the bounce state and recovers instead of crashing, so the log survives.
if forensics:
  edit("src/perf_overlay.cpp", [
    ('#include "perf_overlay.h"\n', '#include "perf_overlay.h"\n#include "debug_hook.h"\n'),
    ("    frametimeHistory_[historyIndex_] = sample;\n",
     "    if (historyIndex_ >= kFrametimeHistorySize || historyCount_ > kFrametimeHistorySize) {\n"
     "        wchar_t bounce[200]{}, cmsg[512]{};\n"
     "        EdpeDebugBounceSummary(bounce, 200);\n"
     "        swprintf_s(cmsg, L\"EDPE debug: PerfTracker memory is corrupt this=%p historyIndex=0x%zx historyCount=0x%zx %ls\",\n"
     "                   static_cast<void*>(this), historyIndex_, historyCount_, bounce);\n"
     "        EdpeLog(cmsg);\n"
     "        EdpeLogFlush();\n"
     "        historyIndex_ = 0;\n"
     "        historyCount_ = 0;\n"
     "    }\n"
     "    frametimeHistory_[historyIndex_] = sample;\n"),
])
print("hook applied to", tree)
