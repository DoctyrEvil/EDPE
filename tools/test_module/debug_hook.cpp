// Host side of the EDPE developer test module. See tools/test_module/README.md and
// edpe_debug_api.h. Compiled into EDPE_DXGI only with -DEDPE_BUILD_TEST_MODULE=ON; release builds
// contain none of this. The module (edpe_debug.dll) is a separate target from the same folder.
#include "debug_hook.h"
#include "debug_dred.h"

#include "context_census.h"
#include "edpe_debug_api.h"
#include "config.h"
#include "fg_integration.h"
#include "log.h"
#include "temporal_inputs.h"
#include "ui.h"
#include "upscaler_backend.h"

#include <windows.h>

#include <filesystem>
#include <string>

#include "imgui.h"

namespace {

edpe::UpscalerManager& mgr() { return edpe::UpscalerManager::instance(); }

int hostSelectProvider(int provider) {
    auto& m = mgr();
    if (!m.isBackendAvailable(edpe::UpscalerBackend::AmdFsr)) return 0;
    if (m.getBackend() != edpe::UpscalerBackend::AmdFsr) m.setBackend(edpe::UpscalerBackend::AmdFsr);
#ifdef EDPE_DEBUG_HAS_FSR4
    m.setFsr4Selected(provider == EDPE_DEBUG_PROVIDER_FSR4);
#else
    // No FSR4 API in this tree (pre-FSR4 master): FSR3.1.2 is the only AMD provider;
    // an FSR4 request cannot be honored and must report failure, not pretend success.
    if (provider == EDPE_DEBUG_PROVIDER_FSR4) return 0;
#endif
    return 1;
}

void* hostCurrentImguiContext() { return ImGui::GetCurrentContext(); }

int hostSelectBackend(int backend) {
    auto& m = mgr();
    const auto b = static_cast<edpe::UpscalerBackend>(backend);
    if (b != edpe::UpscalerBackend::None && !m.isBackendAvailable(b)) return 0;
    return m.setBackend(b) ? 1 : 0;
}

int hostIsBackendAvailable(int backend) {
    const auto b = static_cast<edpe::UpscalerBackend>(backend);
    return (b == edpe::UpscalerBackend::None || mgr().isBackendAvailable(b)) ? 1 : 0;
}

const wchar_t* hostBackendUnavailableReason(int backend) {
    return mgr().getBackendUnavailableReason(static_cast<edpe::UpscalerBackend>(backend));
}

void hostGetRenderSize(int* rw, int* rh, int* ow, int* oh) {
    const auto& d = mgr().getDiagnostics();
    if (rw) *rw = static_cast<int>(d.renderWidth);
    if (rh) *rh = static_cast<int>(d.renderHeight);
    if (ow) *ow = static_cast<int>(d.outputWidth);
    if (oh) *oh = static_cast<int>(d.outputHeight);
}

int hostSelectMode(int mode) {
    if (mode < 1 || mode > 5) return 0;
    return mgr().setMode(static_cast<edpe::UpscaleMode>(mode)) ? 1 : 0;
}

void hostGetState(int* backend, int* mode, int* fsr4Wanted) {
    auto& m = mgr();
    if (backend) *backend = static_cast<int>(m.getBackend());
    if (mode) *mode = static_cast<int>(m.getMode());
#ifdef EDPE_DEBUG_HAS_FSR4
    if (fsr4Wanted) *fsr4Wanted = m.isFsr4Selected() ? 1 : 0;
#else
    if (fsr4Wanted) *fsr4Wanted = 0;  // no FSR4 selection exists in this tree
#endif
}

void hostSetState(int backend, int mode, int fsr4Wanted) {
    auto& m = mgr();
#ifdef EDPE_DEBUG_HAS_FSR4
    m.setFsr4Selected(fsr4Wanted != 0);
#else
    (void)fsr4Wanted;  // no FSR4 selection exists in this tree
#endif
    m.setBackend(static_cast<edpe::UpscalerBackend>(backend));
    m.setMode(static_cast<edpe::UpscaleMode>(mode));
}

#ifdef EDPE_DEBUG_HAS_FSR4
int hostIsFsr4Available() { return mgr().isFsr4Available() ? 1 : 0; }
int hostIsFsr4Running() { return mgr().isFsr4Running() ? 1 : 0; }
#else
int hostIsFsr4Available() { return 0; }  // no FSR4 API in this tree
int hostIsFsr4Running() { return 0; }
#endif
int hostHasEvaluated() { return mgr().hasEvaluated() ? 1 : 0; }
int hostSetFrameGenBackend(int backend) {
    if (backend < 0 || backend > 2) return 0;
    auto& cfg = edpe::Config::instance();
    cfg.frameGenBackend = backend;
    edpe::FgRuntime::instance().applyConfig(cfg.frameGenBackend, cfg.frameGenMultiplier, cfg.frameGenDynamicMfg,
                                            cfg.frameGenDynamicTargetFps, cfg.frameGenReflexBoost);
    return 1;
}

void hostGetFrameGenState(int* configured, int* active, int* pausedForMenu, float* renderedFps, float* presentedFps) {
    const auto t = edpe::FgRuntime::instance().telemetry();
    if (configured) *configured = static_cast<int>(t.configuredBackend);
    if (active) *active = t.active ? 1 : 0;
    if (pausedForMenu) *pausedForMenu = t.pausedForMenu ? 1 : 0;
    if (renderedFps) *renderedFps = t.renderedFps;
    if (presentedFps) *presentedFps = t.presentedFps;
}

int hostMenuVisible() { return UiMenuVisible() ? 1 : 0; }
int hostIsFrameGenActive() { return edpe::FgRuntime::instance().telemetry().active ? 1 : 0; }
void hostDescribeProvider(char* buffer, uint32_t size) {
    if (!buffer || size == 0) return;
#ifdef EDPE_DEBUG_HAS_FSR4
    snprintf(buffer, size, "%s", mgr().describeAmdProvider().c_str());
#else
    snprintf(buffer, size, "%s", "FSR3.1.2");  // only AMD provider in pre-FSR4 trees
#endif
}
#ifdef EDPE_DEBUG_HAS_FSR4
const wchar_t* hostFsr4UnavailableReason() { return mgr().getFsr4UnavailableReason(); }
#else
const wchar_t* hostFsr4UnavailableReason() { return L"FSR4 not built into this EDPE"; }
#endif
float hostGpuTimeMs() { return mgr().getBackendGpuTimeMs(mgr().getBackend()); }
void hostLog(const wchar_t* message) { EdpeLog(message); }

struct Loaded {
    bool tried = false;
    HMODULE dll = nullptr;
    EdpeDebugModule module{};
    bool ok = false;
} g;

std::filesystem::path hostDirectory() {
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&hostDirectory), &self);
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(self, path, MAX_PATH);
    return std::filesystem::path(path).parent_path();
}

void tryLoad() {
    g.tried = true;
    const auto file = hostDirectory() / L"edpe_debug.dll";
    std::error_code ec;
    if (!std::filesystem::exists(file, ec)) return;

    // LOAD_WITH_ALTERED_SEARCH_PATH: edpe_debug.dll sits beside dxgi.dll (the game folder), not
    // on the default search path for a DLL loaded by full path. The flag makes Windows resolve its
    // imports (imgui, d3d12) from that folder first. Safe because the only DLLs in the game folder
    // are EDPE's own (dxgi.dll, edpe_debug.dll, the SDK runtimes); nothing else lives there.
    g.dll = LoadLibraryExW(file.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!g.dll) {
        EdpeLog(L"EDPE debug: edpe_debug.dll found but failed to load");
        return;
    }
    auto init = reinterpret_cast<EdpeDebugInitFn>(GetProcAddress(g.dll, EDPE_DEBUG_INIT_NAME));
    if (!init) {
        EdpeLog(L"EDPE debug: edpe_debug.dll has no EdpeDebugInit export");
        return;
    }

    EdpeDebugHost host{};
    host.version = EDPE_DEBUG_API_VERSION;
    host.size = sizeof(host);
    host.imguiContext = ImGui::GetCurrentContext();
    ImGui::GetAllocatorFunctions(&host.imguiAlloc, &host.imguiFree, &host.imguiAllocUser);
    host.currentImguiContext = hostCurrentImguiContext;
    host.selectProvider = hostSelectProvider;
    host.selectBackend = hostSelectBackend;
    host.selectMode = hostSelectMode;
    host.isBackendAvailable = hostIsBackendAvailable;
    host.backendUnavailableReason = hostBackendUnavailableReason;
    host.getRenderSize = hostGetRenderSize;
    host.getState = hostGetState;
    host.setState = hostSetState;
    host.isFsr4Available = hostIsFsr4Available;
    host.isFsr4Running = hostIsFsr4Running;
    host.hasEvaluated = hostHasEvaluated;
    host.isFrameGenActive = hostIsFrameGenActive;
    host.setFrameGenBackend = hostSetFrameGenBackend;
    host.getFrameGenState = hostGetFrameGenState;
    host.menuVisible = hostMenuVisible;
    host.describeProvider = hostDescribeProvider;
    host.fsr4UnavailableReason = hostFsr4UnavailableReason;
    host.gpuTimeMs = hostGpuTimeMs;
    host.log = hostLog;

    g.module.size = sizeof(g.module);
    if (!init(&host, &g.module) || g.module.version != EDPE_DEBUG_API_VERSION ||
        g.module.size < sizeof(g.module) || !g.module.frame) {
        EdpeLog(L"EDPE debug: module refused to initialize or reports a different API version");
        return;
    }
    g.ok = true;
    EdpeLog(L"EDPE debug: edpe_debug.dll loaded (developer test build)");
}

// Timeline markers for edpe.log, whose own lines carry no time: once a second (and at once when
// frame generation turns on or off) log local time, frame count, frame generation state and the
// active AMD provider. The bounce counters come from EdpeDebugBounceSummary (context_census.cpp):
// it reads the process-wide bounce object, so a marker shows whether map-bounce is tripped mid-test.
void logTimeline(bool menuVisible) {
    static LARGE_INTEGER freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
    static LARGE_INTEGER last{};
    static unsigned long long frames = 0;
    static int lastFg = -1;
    static int lastMenu = -1;
    ++frames;

    const auto tel = edpe::FgRuntime::instance().telemetry();
    const int fg = tel.active ? 1 : 0;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const int menu = menuVisible ? 1 : 0;
    const bool changed = (fg != lastFg) || (menu != lastMenu);
    if (!changed && last.QuadPart != 0 && now.QuadPart - last.QuadPart < freq.QuadPart) return;
    last = now;
    lastFg = fg;
    lastMenu = menu;

#ifdef EDPE_DEBUG_HAS_FSR4
    const std::string provider = mgr().describeAmdProvider();
#else
    const std::string provider = "FSR3.1.2";  // only AMD provider in pre-FSR4 trees
#endif
    // Bounce counters come from the census object via EdpeDebugBounceSummary (context_census.h).
    // Tracked builds always link it: debug_hook.cpp is added to EDPE_DXGI in the same
    // if(EDPE_BUILD_TEST_MODULE) block that adds EdpeDebugBounceSummary to context_census.cpp, so no
    // #ifdef here. On pre-test-module bases the census file has no such function, and those bases
    // are built by apply_hook.py, which injects its own definition into context_census.cpp (the
    // census object lives in an anonymous namespace there, so the hook cannot read it directly).
    wchar_t bounce[200]{};
    EdpeDebugBounceSummary(bounce, 200);
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t msg[480];
    swprintf_s(msg, L"EDPE debug: marker %02d:%02d:%02d.%03d frames=%llu fg=%d menu=%d%ls provider=%hs %ls", st.wHour, st.wMinute,
               st.wSecond, st.wMilliseconds, frames, fg, menu, changed ? L" (changed)" : L"", provider.c_str(), bounce);
    EdpeLog(msg);
}

} // namespace

void EdpeDebugTick(bool devMode, bool menuVisible) {
    if (!devMode) return;
    if (!g.tried) tryLoad();
    logTimeline(menuVisible);
    EdpeDredPoll();
    if (g.ok && g.module.tick) g.module.tick();
}

void EdpeDebugFrame(bool devMode, bool menuVisible) {
    if (!devMode) return;
    if (!g.tried) tryLoad();
    if (g.ok) g.module.frame(menuVisible ? 1 : 0);
}
