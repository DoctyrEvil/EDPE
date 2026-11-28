#pragma once

// Developer mode only: on request, saves the contents of the constant buffers EDPE parses in observedUnmap
// (the 5376-byte scene buffer, 208-byte transposed projections and 272-4096-byte camera candidates) for a few
// whole frames, in the order the game unmaps them. Out-of-game benchmarks replay the file so EDPE's parse sees
// the game's real content and change pattern.
//
// Request: create an empty file named edpe_scene_capture.request next to the game executable. EDPE checks for
// it about once a second, deletes it, captures the next kFrames frames, then writes
// edpe-scenecb-<yyyyMMdd-HHmmss>.bin next to the executable and logs the result.
//
// File format (little endian):
//   header  char[8] "EDPESCB1", uint32 version (1), uint32 recordCount
//   record  uint32 frame (0-based within the capture), uint32 sequence (within the frame),
//           uint32 byteWidth, uint32 flags (bit 0: jitter active), then byteWidth bytes
//
// Off unless DEV=1 (cputiming enabled); otherwise each Unmap costs one relaxed atomic load.

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <vector>

#include "cpu_timing.h"
#include "log.h"

namespace edpe::scenecapture {

inline constexpr uint32_t kFrames = 4;
inline constexpr uint32_t kCheckIntervalFrames = 60;
inline constexpr size_t kMaxBytes = 64u * 1024u * 1024u;  // safety cap

struct State {
    std::atomic<bool> active{false};
    uint32_t framesLeft = 0;  // render thread (Present)
    uint32_t frameIndex = 0;
    uint32_t sequence = 0;
    uint32_t presentCounter = 0;
    uint32_t records = 0;
    bool truncated = false;
    std::vector<unsigned char> data;
    std::mutex mutex;
};

inline State& state() {
    static State s;
    return s;
}

inline bool active() { return state().active.load(std::memory_order_relaxed); }

inline std::wstring pathNextToExe(const wchar_t* name) {
    wchar_t path[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!len || len >= MAX_PATH) return name;
    wchar_t* slash = wcsrchr(path, L'\\');
    if (!slash) return name;
    slash[1] = L'\0';
    return std::wstring(path) + name;
}

inline void appendU32(std::vector<unsigned char>& v, uint32_t x) {
    const unsigned char b[4]{static_cast<unsigned char>(x), static_cast<unsigned char>(x >> 8),
                             static_cast<unsigned char>(x >> 16), static_cast<unsigned char>(x >> 24)};
    v.insert(v.end(), b, b + 4);
}

// Called from observedUnmap with the bytes EDPE is about to parse (before EDPE changes them).
inline void record(const void* bytes, uint32_t byteWidth, bool jitterActive) {
    if (!active() || !bytes || byteWidth == 0) return;
    State& s = state();
    std::lock_guard lock(s.mutex);
    if (s.data.size() + 16 + byteWidth > kMaxBytes) {
        s.truncated = true;
        return;
    }
    appendU32(s.data, s.frameIndex);
    appendU32(s.data, s.sequence++);
    appendU32(s.data, byteWidth);
    appendU32(s.data, jitterActive ? 1u : 0u);
    const auto* p = static_cast<const unsigned char*>(bytes);
    s.data.insert(s.data.end(), p, p + byteWidth);
    ++s.records;
}

inline void writeFile() {
    State& s = state();
    SYSTEMTIME t{};
    GetLocalTime(&t);
    wchar_t name[64];
    swprintf_s(name, L"edpe-scenecb-%04u%02u%02u-%02u%02u%02u.bin", t.wYear, t.wMonth, t.wDay, t.wHour,
               t.wMinute, t.wSecond);
    const std::wstring path = pathNextToExe(name);
    std::vector<unsigned char> header;
    header.insert(header.end(), {'E', 'D', 'P', 'E', 'S', 'C', 'B', '1'});
    appendU32(header, 1);
    appendU32(header, s.records);
    bool ok = false;
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        ok = WriteFile(file, header.data(), static_cast<DWORD>(header.size()), &written, nullptr) &&
             WriteFile(file, s.data.data(), static_cast<DWORD>(s.data.size()), &written, nullptr);
        CloseHandle(file);
    }
    wchar_t msg[512];
    swprintf_s(msg, L"EDPE scene capture: %ls %u records (%zu bytes, %u frames%ls) to %ls",
               ok ? L"wrote" : L"FAILED to write", s.records, s.data.size(), kFrames,
               s.truncated ? L", truncated at the size cap" : L"", path.c_str());
    EdpeLog(msg);
    s.data.clear();
    s.data.shrink_to_fit();
    s.records = 0;
    s.truncated = false;
}

// Call once per presented frame on the render thread, after the frame's work.
inline void onPresent() {
    State& s = state();
    if (!cputiming::state().enabled.load(std::memory_order_relaxed)) {
        s.active.store(false, std::memory_order_relaxed);
        return;
    }
    if (s.active.load(std::memory_order_relaxed)) {
        std::lock_guard lock(s.mutex);
        ++s.frameIndex;
        s.sequence = 0;
        if (--s.framesLeft == 0) {
            s.active.store(false, std::memory_order_relaxed);
            writeFile();
        }
        return;
    }
    if (++s.presentCounter < kCheckIntervalFrames) return;
    s.presentCounter = 0;
    const std::wstring request = pathNextToExe(L"edpe_scene_capture.request");
    if (GetFileAttributesW(request.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileW(request.c_str());
    {
        std::lock_guard lock(s.mutex);
        s.data.clear();
        s.data.reserve(16u * 1024u * 1024u);
        s.records = 0;
        s.truncated = false;
        s.frameIndex = 0;
        s.sequence = 0;
        s.framesLeft = kFrames;
    }
    EdpeLog(L"EDPE scene capture: request found, capturing the next frames");
    s.active.store(true, std::memory_order_relaxed);
}

}  // namespace edpe::scenecapture
