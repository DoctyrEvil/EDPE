// scene_token_test.cpp — CPU unit tests for the paired scene-CB map token (F1, card
// fix/starvation-scene-token). Mirrors the SceneTokenSlot protocol from src/context_census.cpp
// (inline primitives only — NOT the hook path, which needs a live observed device context).
// T1a: store/consume-once. T1b: age >= 2 stale + counter (age 0/1 pass).
// T1c: clear-before-early-return. Plus two-thread token handoff.
#include <atomic>
#include <cstdio>
#include <thread>

namespace {

using Resource = void*;  // stands in for ID3D11Resource*

// Exact copy of the census slot shape (src/context_census.cpp SceneTokenSlot).
struct SceneTokenSlot {
    std::atomic<Resource> resource{nullptr};
    std::atomic<void*> ptr{nullptr};
    std::atomic<unsigned> byteWidth{0};
    std::atomic<unsigned long long> mapFrame{0};
    std::atomic<bool> valid{false};
};

std::atomic<unsigned> g_stale{0};

// Map-side store: payload relaxed, valid release LAST (census observedMap is_scene_cb branch).
void slotStore(SceneTokenSlot& slot, Resource res, void* ptr, unsigned bytes,
    unsigned long long mapFrame) {
    slot.resource.store(res, std::memory_order_relaxed);
    slot.ptr.store(ptr, std::memory_order_relaxed);
    slot.byteWidth.store(bytes, std::memory_order_relaxed);
    slot.mapFrame.store(mapFrame, std::memory_order_relaxed);
    slot.valid.store(true, std::memory_order_release);
}

// Unmap-side consume: ONLY on pop miss + resource==target; acquire-exchange = consume-once;
// freshness cur_frame <= mapFrame + 1, else stale counter only (noMapped stays precise).
bool slotConsume(SceneTokenSlot& slot, Resource res, Resource target,
    unsigned long long cur_frame, void** outPtr, unsigned* outBytes) {
    if (res != target) return false;
    if (slot.valid.exchange(false, std::memory_order_acquire)) {
        const unsigned long long slotFrame = slot.mapFrame.load(std::memory_order_relaxed);
        if (cur_frame <= slotFrame + 1ull) {
            *outPtr = slot.ptr.load(std::memory_order_relaxed);
            *outBytes = slot.byteWidth.load(std::memory_order_relaxed);
            return true;
        }
        g_stale.fetch_add(1, std::memory_order_relaxed);
    }
    return false;
}

// F1b: clear = statement #1, before the epoch bump and before a count==0 early-return.
std::atomic<unsigned long long> g_epoch{0};
std::atomic<unsigned> g_trackedCount{0};
void clearTracked(SceneTokenSlot& slot) {
    slot.valid.store(false, std::memory_order_release);  // statement #1
    g_epoch.fetch_add(1, std::memory_order_release);
    if (g_trackedCount.load(std::memory_order_acquire) == 0) return;
    // (full tracked-array clear elided — not exercised here)
}

int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}

} // namespace

int main() {
    int dummy = 0;
    Resource target = &dummy;
    Resource decoy = &failures;

    // T1a: store/consume-once — second consume must miss even though payload still present.
    {
        SceneTokenSlot slot;
        slotStore(slot, target, reinterpret_cast<void*>(0x1000), 640, 100ull);
        void* ptr = nullptr; unsigned bytes = 0;
        check(slotConsume(slot, target, target, 100ull, &ptr, &bytes), "T1a first consume hits");
        check(ptr == reinterpret_cast<void*>(0x1000) && bytes == 640, "T1a payload correct");
        void* ptr2 = nullptr; unsigned bytes2 = 0;
        check(!slotConsume(slot, target, target, 100ull, &ptr2, &bytes2), "T1a second consume misses (consume-once)");
        check(g_stale.load() == 0u, "T1a no stale from double-consume");
    }

    // T1b: freshness — age 0/1 pass, age >= 2 discards and counts stale ONLY.
    {
        SceneTokenSlot slot;
        void* ptr = nullptr; unsigned bytes = 0;
        slotStore(slot, target, reinterpret_cast<void*>(0x2000), 640, 50ull);
        check(slotConsume(slot, target, target, 50ull, &ptr, &bytes), "T1b age 0 passes");

        SceneTokenSlot slot2;
        slotStore(slot2, target, reinterpret_cast<void*>(0x3000), 640, 50ull);
        check(slotConsume(slot2, target, target, 51ull, &ptr, &bytes), "T1b age 1 passes");

        SceneTokenSlot slot3;
        const unsigned before = g_stale.load();
        slotStore(slot3, target, reinterpret_cast<void*>(0x4000), 640, 50ull);
        check(!slotConsume(slot3, target, target, 52ull, &ptr, &bytes), "T1b age 2 discards");
        check(g_stale.load() == before + 1u, "T1b stale counter incremented exactly once");
        check(slot3.valid.load() == false, "T1b stale consume still invalidates slot");
    }

    // T1c: clear-before-early-return — count==0 early-return path must still invalidate slot.
    {
        SceneTokenSlot slot;
        g_trackedCount.store(0, std::memory_order_release);  // force the early-return path
        slotStore(slot, target, reinterpret_cast<void*>(0x5000), 640, 10ull);
        clearTracked(slot);
        check(!slot.valid.load(), "T1c slot invalid despite count==0 early-return");
        void* ptr = nullptr; unsigned bytes = 0;
        check(!slotConsume(slot, target, target, 10ull, &ptr, &bytes), "T1c consume misses after clear");
    }

    // Resource-keying: decoy target mismatch never consumes the scene slot.
    {
        SceneTokenSlot slot;
        slotStore(slot, target, reinterpret_cast<void*>(0x6000), 640, 20ull);
        void* ptr = nullptr; unsigned bytes = 0;
        check(!slotConsume(slot, decoy, target, 20ull, &ptr, &bytes), "keying: non-target Unmap misses");
        check(slot.valid.load(), "keying: slot survives non-target Unmap");
    }

    // Two-thread handoff: Map on thread A publishes, Unmap on thread B consumes exactly once.
    {
        SceneTokenSlot slot;
        void* gotPtr = nullptr; unsigned gotBytes = 0; bool consumed = false;
        std::thread mapThread([&] { slotStore(slot, target, reinterpret_cast<void*>(0x7000), 640, 7ull); });
        std::thread unmapThread([&] {
            consumed = slotConsume(slot, target, target, 8ull, &gotPtr, &gotBytes);
        });
        mapThread.join();
        unmapThread.join();
        // Order is nondeterministic; either the Unmap missed (noMapped path, valid stayed true)
        // or it consumed a fully-published payload. It must never see a torn payload.
        check(consumed ? (gotPtr == reinterpret_cast<void*>(0x7000) && gotBytes == 640)
                       : slot.valid.load(),
            "handoff: consume-once or clean miss, never torn");
    }

    if (failures == 0) { std::printf("scene_token_test: all checks passed\n"); return 0; }
    std::printf("scene_token_test: %d failure(s)\n", failures);
    return 1;
}
