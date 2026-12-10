// Developer-only D3D12 DRED (Device Removed Extended Data) logging for the D3D11-D3D12 bridge
// devices. Built into EDPE_DXGI only with -DEDPE_BUILD_TEST_MODULE=ON; d3d12_bridge.cpp calls the
// inline helpers below and they do nothing when the translation unit is absent, so test targets
// that compile d3d12_bridge.cpp without this file still link.
//
// Gated at runtime by [Test] Dred in edpe.ini (default 0 = off). The hook reads the key once at
// init and only calls the enable/register/unregister/poll helpers when it is on, so an off run
// makes no DRED calls at all. The checkbox in the developer test window toggles the same key
// live: EdpeDebugDredEnabled() re-reads it every frame, so the toggle takes effect immediately.
//
// See tools/test_module/README.md.
#pragma once

#include <windows.h>
#include <d3d11.h>
#include <d3d12.h>

// True when [Test] Dred is on. Re-reads the ini every frame (the checkbox writes it), so a
// change applies without a restart. The file read is cheap: one small ini, once per frame.
bool EdpeDebugDredEnabled();

struct EdpeDredFns {
    void (*enableFactory)(ID3D12DeviceFactory*) = nullptr;
    void (*enableSystem)(HMODULE) = nullptr;
    void (*registerDevice)(ID3D12Device*, ID3D11Device*) = nullptr;
    void (*unregisterDevice)(ID3D12Device*) = nullptr;
};
inline EdpeDredFns g_edpeDredFns;

// The ini lives beside dxgi.dll (the game folder), read by the hook in debug_hook.cpp.
inline const wchar_t* g_edpeDredIniPath = nullptr;

inline bool EdpeDebugDredEnabled() {
    if (!g_edpeDredIniPath) return false;
    return GetPrivateProfileIntW(L"Test", L"Dred", 0, g_edpeDredIniPath) != 0;
}

inline void EdpeDredEnableForFactory(ID3D12DeviceFactory* factory) {
    if (EdpeDebugDredEnabled() && g_edpeDredFns.enableFactory) g_edpeDredFns.enableFactory(factory);
}
inline void EdpeDredEnableForSystem(HMODULE d3d12) {
    if (EdpeDebugDredEnabled() && g_edpeDredFns.enableSystem) g_edpeDredFns.enableSystem(d3d12);
}
inline void EdpeDredRegister(ID3D12Device* device12, ID3D11Device* device11) {
    if (EdpeDebugDredEnabled() && g_edpeDredFns.registerDevice) g_edpeDredFns.registerDevice(device12, device11);
}
inline void EdpeDredUnregister(ID3D12Device* device12) {
    if (EdpeDebugDredEnabled() && g_edpeDredFns.unregisterDevice) g_edpeDredFns.unregisterDevice(device12);
}

// Once per presented frame (from EdpeDebugTick): logs the removal reason, the DRED breadcrumbs
// and the page-fault allocation the first time a registered device reports it was removed.
void EdpeDredPoll();
