#include "hardware_profile.h"

#include "log.h"

#include <windows.h>

#include <dxgi1_2.h>

#include <cstdio>
#include <cwchar>

namespace atrium {

namespace {

std::wstring CpuName()
{
    wchar_t buffer[256] = {};
    DWORD bytes = sizeof(buffer);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString", RRF_RT_REG_SZ, nullptr, buffer,
                     &bytes) != ERROR_SUCCESS)
        return L"unknown CPU";
    std::wstring name(buffer);
    while (!name.empty() && name.back() == L' ')
        name.pop_back();
    return name;
}

struct GpuInfo {
    std::wstring name = L"unknown GPU";
    size_t dedicatedBytes = 0;
    bool integrated = false;
};

GpuInfo FirstGpu()
{
    GpuInfo info;
    IDXGIFactory1* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))) || !factory)
        return info;
    for (UINT i = 0;; ++i) {
        IDXGIAdapter1* adapter = nullptr;
        if (factory->EnumAdapters1(i, &adapter) == DXGI_ERROR_NOT_FOUND)
            break;
        if (!adapter)
            break;
        DXGI_ADAPTER_DESC1 desc{};
        const bool ok = SUCCEEDED(adapter->GetDesc1(&desc)) && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE);
        if (ok) {
            info.name = desc.Description;
            info.dedicatedBytes = static_cast<size_t>(desc.DedicatedVideoMemory);
            // Intel/AMD integrated parts report a small slice of system memory as
            // "dedicated"; anything under half a gigabyte behaves like an iGPU here.
            info.integrated = desc.DedicatedVideoMemory < 512ull * 1024 * 1024;
            adapter->Release();
            break;
        }
        adapter->Release();
    }
    factory->Release();
    return info;
}

std::wstring FormatSize(unsigned long long bytes)
{
    wchar_t buffer[64] = {};
    swprintf_s(buffer, L"%.1f GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    return buffer;
}

} // namespace

HardwareProfile DetectHardwareProfile()
{
    HardwareProfile profile;
    const GpuInfo gpu = FirstGpu();
    MEMORYSTATUSEX memory{sizeof(memory)};
    GlobalMemoryStatusEx(&memory);
    const DWORD threads = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);

    wchar_t tail[128] = {};
    swprintf_s(tail, L"%lu threads | %s RAM", threads, FormatSize(memory.ullTotalPhys).c_str());
    profile.summary = CpuName() + L" | " + gpu.name + (gpu.integrated ? L" (integrated)" : L" (discrete)") + L" | " + tail;

    // A four-thread CPU with an integrated GPU is the machine this fork was
    // tuned for (i5-4460 + HD 4600): live capture costs more than the glass is
    // worth there. Six cores or a discrete GPU keep the full picture.
    profile.lowEnd = gpu.integrated && (threads <= 4 || memory.ullTotalPhys <= 8ull * 1024 * 1024 * 1024);
    return profile;
}

bool ApplyHardwareProfile(const HardwareProfile& profile, Settings& s, std::wstring* notes)
{
    if (!profile.lowEnd)
        return false;
    std::wstring changed;
    auto note = [&changed](const wchar_t* what) {
        if (!changed.empty())
            changed += L", ";
        changed += what;
    };
    auto lower = [&note](double& value, double cap, const wchar_t* what) {
        if (value > cap) {
            value = cap;
            note(what);
        }
    };

    // No screen capture at all: the bar mirrors the wallpaper, recording tools
    // and remote-control clients see it, and the GPU does nothing per frame.
    if (!s.remoteVisible) {
        s.remoteVisible = true;
        note(L"remote-visible glass (no screen capture)");
    }
    if (s.widgetBackdrop != L"wallpaper") {
        s.widgetBackdrop = L"wallpaper";
        note(L"widget glass from the wallpaper file");
    }
    if (s.autoUpdate) {
        s.autoUpdate = false;
        note(L"automatic updates off");
    }
    if (s.windowPeek) {
        s.windowPeek = false;
        note(L"window peek off (no DWM thumbnails)");
    }
    if (s.genieMinimize) {
        s.genieMinimize = false;
        note(L"genie minimise off");
    }
    if (s.stageManager) {
        s.stageManager = false;
        note(L"stage manager off");
    }
    // The glass itself: the same shape, a smaller refraction and a softer rim,
    // which is where the per-pixel cost lives on an HD 4600.
    lower(s.blur, 0.40, L"blur 0.40");
    lower(s.refraction, 20.0, L"refraction 20 px");
    lower(s.dispersion, 0.20, L"dispersion 0.20");
    lower(s.highlight, 0.65, L"highlight 0.65");
    lower(s.magnify, 1.50, L"magnify 1.5");
    lower(s.notifyTimeout, 6.0, L"notification timeout 6 s");

    if (notes)
        *notes = changed;
    return !changed.empty();
}

} // namespace atrium
