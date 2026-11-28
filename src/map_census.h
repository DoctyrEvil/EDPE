#pragma once

// Developer mode only: which path each Map and Unmap takes through EDPE's hooks, and what was mapped, counted on
// one frame in cputiming::kSampleInterval (a different frame from the CPU-timed one, so the extra resource queries
// here never land in the timing). Used to give out-of-game benchmarks the game's real buffer mix.
//
// Off unless cputiming is enabled (DEV=1); otherwise each call costs one relaxed atomic load.

#include <d3d11.h>
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cwchar>

#include "cpu_timing.h"

namespace edpe::mapcensus {

// Where observedMap returned.
enum class MapPath : uint32_t {
    NotObserved,     // failed map, other context, hook inactive or inside EDPE's Present work
    JitterOffSkip,   // jitter inactive and the scene buffer already known
    Scene,           // the 5376-byte scene constant buffer
    DotCached,       // camera-candidate constant buffer from the accepted cache
    RejectedCached,  // rejected cache hit
    MissScene,       // classified now: scene buffer
    MissDot,         // classified now: camera candidate
    MissRejected,    // classified now: rejected buffer
    MissNonBuffer,   // classified now: not a buffer
    Count
};

// Where observedUnmap returned.
enum class UnmapPath : uint32_t {
    NotObserved,     // other context, hook inactive, inside EDPE's Present work
    JitterOffEarly,  // jitter inactive for more than 4 frames and not the scene buffer
    RejectedCached,  // rejected cache hit
    NoMapped,        // no tracked mapping for the resource
    TransposeReject, // 208-byte buffer that is not a transposed projection
    AuxReject,       // 272-4096-byte buffer that is not an auxiliary camera
    Full208,         // full transposed-projection path
    FullScene,       // full scene-buffer parse
    FullAux,         // full auxiliary-camera path
    Count
};

// What was mapped (every Map on the observed immediate context, before EDPE's classification).
enum class MapKind : uint32_t {
    CbSmall,     // dynamic constant buffer < 272 bytes, not 192 or 208
    Cb192_208,   // 192- or 208-byte constant buffer
    CbMid,       // 272-4096-byte constant buffer
    Cb5376,      // 5376-byte constant buffer
    CbLarge,     // other constant buffer > 4096 bytes
    Vertex,      // buffer bound as vertex buffer
    Index,       // buffer bound as index buffer
    OtherBuffer, // other buffer (structured, staging, ...)
    Texture,     // any texture
    Count
};

enum class MapType : uint32_t { WriteDiscard, WriteNoOverwrite, Read, Other, Count };

// Where DeferredCb0ViewportJitterScope (run around every immediate-context draw) returned.
enum class JitterScopePath : uint32_t {
    Inactive,      // deferred viewport jitter not active
    Gated,         // upscaler evaluating or evaluated, jitter off, or not this frame
    OtherProjCb,   // bound vertex shader does not take its projection from cb0
    OtherCb0,      // cb0 is not the jittered buffer
    NotShifted,    // reached the viewport check, nothing to shift
    Applied,       // viewports shifted for the draw
    Count
};

// Where the weapon-motion capture check on an immediate-context indexed draw returned.
enum class DrawPath : uint32_t {
    AfterUpscale,      // the upscaler already ran this frame (HUD/UI draws)
    Shape,             // index/instance count outside the capture range
    NoReconstruction,  // no upscaler or frame generation needing motion
    FastSkip,          // [Pipeline] DrawHookFastPath: no viewmodel stencil reference
    NoSceneDepth,      // full path, scene depth not known yet
    FullCheck,         // full path with the capture checks (pipeline-state queries)
    Count
};

struct State {
    std::atomic<bool> censusFrame{false};
    std::atomic<uint32_t> map[static_cast<uint32_t>(MapPath::Count)]{};
    std::atomic<uint32_t> unmap[static_cast<uint32_t>(UnmapPath::Count)]{};
    std::atomic<uint32_t> kind[static_cast<uint32_t>(MapKind::Count)]{};
    std::atomic<uint32_t> type[static_cast<uint32_t>(MapType::Count)]{};
    std::atomic<uint32_t> draw[static_cast<uint32_t>(DrawPath::Count)]{};
    std::atomic<uint32_t> scope[static_cast<uint32_t>(JitterScopePath::Count)]{};
    // Scene constant buffer parse in observedUnmap: count, time (QPC ticks, EDPE's own work on the cached
    // bounce copy, before the forwarded Unmap) and how often each memo level matched.
    std::atomic<uint32_t> sceneParses{0};
    std::atomic<int64_t> sceneTicks{0};
    std::atomic<uint32_t> memoProj{0};
    std::atomic<uint32_t> memoCamProj{0};
    std::atomic<uint32_t> memoWorld{0};
    uint32_t frames = 0;  // census frames in the current window (render thread)
};

inline State& state() {
    static State s;
    return s;
}

inline bool active() { return state().censusFrame.load(std::memory_order_relaxed); }

inline void count(MapPath p) {
    if (active()) state().map[static_cast<uint32_t>(p)].fetch_add(1, std::memory_order_relaxed);
}

inline void countSceneMemo(bool sameProj, bool sameCamProj, bool sameWorld) {
    if (!active()) return;
    State& s = state();
    if (sameProj) s.memoProj.fetch_add(1, std::memory_order_relaxed);
    if (sameCamProj) s.memoCamProj.fetch_add(1, std::memory_order_relaxed);
    if (sameWorld) s.memoWorld.fetch_add(1, std::memory_order_relaxed);
}

// Times the scene-buffer parse on census frames.
class SceneScope {
public:
    SceneScope() : on_(active()) {
        if (on_) start_ = cputiming::now();
    }
    ~SceneScope() {
        if (!on_) return;
        State& s = state();
        s.sceneTicks.fetch_add(cputiming::now() - start_, std::memory_order_relaxed);
        s.sceneParses.fetch_add(1, std::memory_order_relaxed);
    }
    SceneScope(const SceneScope&) = delete;
    SceneScope& operator=(const SceneScope&) = delete;

private:
    int64_t start_ = 0;
    bool on_;
};

inline void count(JitterScopePath p) {
    if (active()) state().scope[static_cast<uint32_t>(p)].fetch_add(1, std::memory_order_relaxed);
}

inline void count(DrawPath p) {
    if (active()) state().draw[static_cast<uint32_t>(p)].fetch_add(1, std::memory_order_relaxed);
}

inline void count(UnmapPath p) {
    if (active()) state().unmap[static_cast<uint32_t>(p)].fetch_add(1, std::memory_order_relaxed);
}

// Records the resource kind and map type. Queries the resource, so call it only when active().
inline void describe(ID3D11Resource* resource, D3D11_MAP mapType) {
    State& s = state();
    MapType t = MapType::Other;
    if (mapType == D3D11_MAP_WRITE_DISCARD) t = MapType::WriteDiscard;
    else if (mapType == D3D11_MAP_WRITE_NO_OVERWRITE) t = MapType::WriteNoOverwrite;
    else if (mapType == D3D11_MAP_READ || mapType == D3D11_MAP_READ_WRITE) t = MapType::Read;
    s.type[static_cast<uint32_t>(t)].fetch_add(1, std::memory_order_relaxed);
    if (!resource) return;
    D3D11_RESOURCE_DIMENSION dim = D3D11_RESOURCE_DIMENSION_UNKNOWN;
    resource->GetType(&dim);
    MapKind k = MapKind::Texture;
    if (dim == D3D11_RESOURCE_DIMENSION_BUFFER) {
        ID3D11Buffer* buffer = nullptr;
        if (FAILED(resource->QueryInterface(__uuidof(ID3D11Buffer), reinterpret_cast<void**>(&buffer)))) return;
        D3D11_BUFFER_DESC d{};
        buffer->GetDesc(&d);
        buffer->Release();
        if (d.BindFlags & D3D11_BIND_CONSTANT_BUFFER) {
            if (d.ByteWidth == 192 || d.ByteWidth == 208) k = MapKind::Cb192_208;
            else if (d.ByteWidth == 5376) k = MapKind::Cb5376;
            else if (d.ByteWidth < 272) k = MapKind::CbSmall;
            else if (d.ByteWidth <= 4096) k = MapKind::CbMid;
            else k = MapKind::CbLarge;
        } else if (d.BindFlags & D3D11_BIND_VERTEX_BUFFER) {
            k = MapKind::Vertex;
        } else if (d.BindFlags & D3D11_BIND_INDEX_BUFFER) {
            k = MapKind::Index;
        } else {
            k = MapKind::OtherBuffer;
        }
    }
    s.kind[static_cast<uint32_t>(k)].fetch_add(1, std::memory_order_relaxed);
}

// Call once per presented frame right after cputiming::endFrame (same window). Moves the census to the frame
// halfway between two timed frames. When `logNow` is true (endFrame just produced its line), fills `out` with the
// per-frame averages and returns true.
inline bool endFrame(bool logNow, wchar_t* out, size_t outCount) {
    State& s = state();
    const auto& t = cputiming::state();
    if (!t.enabled.load(std::memory_order_relaxed)) {
        s.censusFrame.store(false, std::memory_order_relaxed);
        return false;
    }
    if (s.censusFrame.load(std::memory_order_relaxed)) ++s.frames;
    // cputiming has already advanced its frame counter for the next frame.
    s.censusFrame.store(t.frames % cputiming::kSampleInterval == cputiming::kSampleInterval / 2,
                        std::memory_order_relaxed);
    if (!logNow) return false;
    const double n = s.frames ? static_cast<double>(s.frames) : 1.0;
    auto m = [&](MapPath p) { return s.map[static_cast<uint32_t>(p)].exchange(0, std::memory_order_relaxed) / n; };
    auto u = [&](UnmapPath p) { return s.unmap[static_cast<uint32_t>(p)].exchange(0, std::memory_order_relaxed) / n; };
    auto k = [&](MapKind p) { return s.kind[static_cast<uint32_t>(p)].exchange(0, std::memory_order_relaxed) / n; };
    auto y = [&](MapType p) { return s.type[static_cast<uint32_t>(p)].exchange(0, std::memory_order_relaxed) / n; };
    const uint32_t parses = s.sceneParses.exchange(0, std::memory_order_relaxed);
    const int64_t sceneTicks = s.sceneTicks.exchange(0, std::memory_order_relaxed);
    const double sceneNs = parses ? static_cast<double>(sceneTicks) * t.qpcToMs * 1.0e6 / parses : 0.0;
    const double memoProj = s.memoProj.exchange(0, std::memory_order_relaxed) / n;
    const double memoCamProj = s.memoCamProj.exchange(0, std::memory_order_relaxed) / n;
    const double memoWorld = s.memoWorld.exchange(0, std::memory_order_relaxed) / n;
    auto dr = [&](DrawPath p) { return s.draw[static_cast<uint32_t>(p)].exchange(0, std::memory_order_relaxed) / n; };
    const double dAfter = dr(DrawPath::AfterUpscale), dShape = dr(DrawPath::Shape), dNoRec = dr(DrawPath::NoReconstruction),
                 dFast = dr(DrawPath::FastSkip), dNoDepth = dr(DrawPath::NoSceneDepth), dFull = dr(DrawPath::FullCheck);
    auto sc = [&](JitterScopePath p) { return s.scope[static_cast<uint32_t>(p)].exchange(0, std::memory_order_relaxed) / n; };
    const double sInactive = sc(JitterScopePath::Inactive), sGated = sc(JitterScopePath::Gated),
                 sOtherProj = sc(JitterScopePath::OtherProjCb), sOtherCb0 = sc(JitterScopePath::OtherCb0),
                 sNotShifted = sc(JitterScopePath::NotShifted), sApplied = sc(JitterScopePath::Applied);
    const uint32_t frames = s.frames;
    s.frames = 0;
    std::swprintf(out, outCount,
        L"EDPE map census (%u frames, per frame): map [notObserved %.0f jitterOffSkip %.0f scene %.0f dotCached %.0f "
        L"rejectedCached %.0f missScene %.0f missDot %.0f missRejected %.0f missNonBuffer %.0f] "
        L"unmap [notObserved %.0f jitterOffEarly %.0f rejectedCached %.0f noMapped %.0f transposeReject %.0f "
        L"auxReject %.0f full208 %.0f fullScene %.0f fullAux %.0f] "
        L"kind [cbSmall %.0f cb192_208 %.0f cbMid %.0f cb5376 %.0f cbLarge %.0f vertex %.0f index %.0f "
        L"otherBuffer %.0f texture %.0f] type [discard %.0f noOverwrite %.0f read %.0f other %.0f] "
        L"scene [parses %.0f ns/parse %.0f memoProj %.0f memoCamProj %.0f memoWorld %.0f] "
        L"draw [afterUpscale %.0f shape %.0f noReconstruction %.0f fastSkip %.0f noSceneDepth %.0f fullCheck %.0f] "
        L"vpJitter [inactive %.0f gated %.0f otherProjCb %.0f otherCb0 %.0f notShifted %.0f applied %.0f]",
        frames,
        m(MapPath::NotObserved), m(MapPath::JitterOffSkip), m(MapPath::Scene), m(MapPath::DotCached),
        m(MapPath::RejectedCached), m(MapPath::MissScene), m(MapPath::MissDot), m(MapPath::MissRejected),
        m(MapPath::MissNonBuffer),
        u(UnmapPath::NotObserved), u(UnmapPath::JitterOffEarly), u(UnmapPath::RejectedCached),
        u(UnmapPath::NoMapped), u(UnmapPath::TransposeReject), u(UnmapPath::AuxReject), u(UnmapPath::Full208),
        u(UnmapPath::FullScene), u(UnmapPath::FullAux),
        k(MapKind::CbSmall), k(MapKind::Cb192_208), k(MapKind::CbMid), k(MapKind::Cb5376), k(MapKind::CbLarge),
        k(MapKind::Vertex), k(MapKind::Index), k(MapKind::OtherBuffer), k(MapKind::Texture),
        y(MapType::WriteDiscard), y(MapType::WriteNoOverwrite), y(MapType::Read), y(MapType::Other),
        parses / n, sceneNs, memoProj, memoCamProj, memoWorld,
        dAfter, dShape, dNoRec, dFast, dNoDepth, dFull,
        sInactive, sGated, sOtherProj, sOtherCb0, sNotShifted, sApplied);
    return true;
}

}  // namespace edpe::mapcensus
