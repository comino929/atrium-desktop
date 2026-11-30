// Atrium: the resident process. Owns the glass bar, its popups, the desktop
// widgets, the tray icon and the settings pipe. Explorer's taskbar stays
// unless the user hides it (setting hideTaskbar, shell/system_chrome.h; D37).

#include "app_handlers.h"
#include "app_launch.h"
#include "app_runtime.h"
#include "crash_dump.h"
#include "hardware_profile.h"
#include "host_messages.h"
#include "launch_args.h"
#include "localization.h"
#include "log.h"
#include "render/capture.h"
#include "resource.h"
#include "settings.h"
#include "settings_server.h"
#include "shell/app_registration.h"
#include "shell/system_chrome.h"
#include "shell/task_model.h"
#include "shell/tray_model.h"
#include "shell/update_checker.h"

#include <windows.h>
#include <dbt.h>
#include <shellapi.h>
#include <shlobj.h>

#include <winrt/Windows.Foundation.h>

#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace atrium;

namespace {

LRESULT CALLBACK HostProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (g_app.tasks && g_app.tasks->HandleMessage(m, w, l))
        return 0;
    if (m == g_app.taskbarCreated && m != 0) {
        HandleTaskbarCreated();
        return 0;
    }
    LRESULT result = 0;
    if (HandleUiAndStatusMessage(h, m, w, l, result))
        return result;
    if (HandleSystemAndLifecycleMessage(h, m, w, l, result))
        return result;
    return DefWindowProcW(h, m, w, l);
}

void CreateHostWindow(HINSTANCE instance)
{
    WNDCLASSEXW wc{sizeof(wc)};
    wc.hInstance = instance;
    wc.lpfnWndProc = HostProc;
    wc.lpszClassName = kHostClass;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_ATRIUM));
    RegisterClassExW(&wc);
    g_app.host = CreateWindowExW(WS_EX_TOOLWINDOW, kHostClass, L"Atrium", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    g_app.taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    ChangeWindowMessageFilterEx(g_app.host, g_app.taskbarCreated, MSGFLT_ALLOW, nullptr);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
    SetLanguage(L"auto");
    if (PWSTR profile = nullptr; SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &profile))) {
        SetCurrentDirectoryW(profile);
        CoTaskMemFree(profile);
    }
    int argumentCount = 0;
    auto* startupArguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
    std::vector<std::wstring> args(startupArguments, startupArguments + (startupArguments ? argumentCount : 0));
    LocalFree(static_cast<HLOCAL>(startupArguments));
    const atrium::CoreLaunchOptions launch = atrium::ParseCoreLaunchOptions(args);
    g_app.readyEvent = launch.readyEvent;
    if (const std::optional<int> code = HandleLaunchCommand(launch))
        return *code;
    int instanceExit = 0;
    HANDLE mutex = AcquireInstanceMutex(instanceExit, launch.replace);
    if (!mutex)
        return instanceExit;

    winrt::init_apartment(winrt::apartment_type::single_threaded);
    SetCurrentProcessExplicitAppUserModelID(kAppId);
    g_app.instance = instance;
    Log(L"core: starting");
    if (LowIntegrity())
        Log(L"core: running at low integrity (Atrium.exe has a Low label?): settings cannot be saved, the Windows key is left alone");
    RegisterApplication(ExeDir());
    InstallCrashHandlers(&SystemChrome::EmergencyRestore);
    g_app.chrome = std::make_unique<SystemChrome>();

    CreateHostWindow(instance);

    Settings settings = LoadSettings();
    // This fork's defaults, applied when the key is absent: a fresh settings.json starts in
    // remote-visible mode - no screen capture at all (the glass mirrors the wallpaper), so
    // recording tools and remote-control clients (UU Remote, ToDesk, Sunlogin) see Atrium and
    // the bar costs the least CPU and GPU - and with wallpaper widget glass, which starts no
    // desktop capture session. Once either key is in the file (Settings app, or the JSON by
    // hand) its value wins, so turning the mode off restores live refraction for good.
    const std::wstring settingsText = ReadTextFile(SettingsPath());
    if (settingsText.find(L"\"remoteVisible\"") == std::wstring::npos) {
        settings.remoteVisible = true;
        Log(L"core: fork default: remote-visible glass, no screen capture");
    }
    if (settingsText.find(L"\"widgetBackdrop\"") == std::wstring::npos) {
        settings.widgetBackdrop = L"wallpaper";
        Log(L"core: fork default: wallpaper widget glass, no desktop capture");
    }
    // An upstream release would replace the whole executable and undo this fork: updates stay
    // manual (merge upstream) unless the user turns them back on in Settings.
    if (settingsText.find(L"\"autoUpdate\"") == std::wstring::npos) {
        settings.autoUpdate = false;
        Log(L"core: fork default: auto-update off (an upstream release would replace the fork)");
    }

    // The machine's own limits: an integrated GPU on four threads gets a lighter glass and no
    // live capture. Applied in memory here; the migration below writes it to settings.json once,
    // so a later change in the Settings app (or the JSON by hand) sticks.
    const HardwareProfile hardware = DetectHardwareProfile();
    Log(L"core: hardware: %s", hardware.summary.c_str());
    std::wstring profileNotes;
    const bool profiled = ApplyHardwareProfile(hardware, settings, &profileNotes);
    if (profiled)
        Log(L"core: low-end profile: %s", profileNotes.c_str());

    SetLanguage(settings.language);
    std::thread startupThread = StartLogonUpdate(settings);
    if (!settings.pins) {
        settings.pins = TaskModel::ImportWindowsPins();
        Log(L"core: imported %zu Windows taskbar pins", settings.pins->size());
    }
    // One-time migration for an install that already saved settings.json under upstream:
    // that file carries every key, so the absence defaults above never fire for it. Apply them
    // once, write the result back, and leave a marker so a later "off" in the Settings app (or
    // settings.json) sticks.
    const std::wstring forkMarker = DataDirectory() + L"\\fork-low-footprint.applied";
    if (GetFileAttributesW(forkMarker.c_str()) == INVALID_FILE_ATTRIBUTES) {
        CreateDirectoryW(DataDirectory().c_str(), nullptr);
        bool marked = true;
        const bool existingFile = GetFileAttributesW(SettingsPath().c_str()) != INVALID_FILE_ATTRIBUTES;
        const bool needsDefaults = !settings.remoteVisible || settings.widgetBackdrop != L"wallpaper" || settings.autoUpdate;
        if (existingFile && (needsDefaults || profiled)) {
            settings.remoteVisible = true;
            settings.widgetBackdrop = L"wallpaper";
            settings.autoUpdate = false;
            std::wstring saveError;
            if (SaveSettings(settings, &saveError))
                Log(L"core: fork defaults%s written to settings.json", profiled ? L" and hardware profile" : L"");
            else {
                marked = false;
                Log(L"core: fork defaults could not be saved (%s)", saveError.c_str());
            }
        }
        if (marked && !WriteTextFile(forkMarker, L"1"))
            Log(L"core: fork marker could not be written");
    }
    g_app.capturable = launch.debugCapturable;
    SetRemoteVisible(settings.remoteVisible);
    if (settings.remoteVisible)
        Log(L"core: remote-control mode on: Atrium shows in every capture, the glass shows the wallpaper");

    InitializeSubsystems(instance, settings);
    AddTrayIcon();
    UpdateStatus();
    g_app.brightnessNotify = RegisterPowerSettingNotification(g_app.host, &kBrightnessSetting, DEVICE_NOTIFY_WINDOW_HANDLE);
    DEV_BROADCAST_DEVICEINTERFACE_W volumeInterface{sizeof(DEV_BROADCAST_DEVICEINTERFACE_W)};
    volumeInterface.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
    volumeInterface.dbcc_classguid = kVolumeInterface;
    g_app.usbNotify = RegisterDeviceNotificationW(g_app.host, &volumeInterface, DEVICE_NOTIFY_WINDOW_HANDLE);
    if (!g_app.usbNotify)
        Log(L"usb: could not register for volume notifications (%lu)", GetLastError());
    SetTimer(g_app.host, kStatusTimer, kStatusMs, nullptr);
    g_app.tray->Refresh();
    if (!g_app.readyEvent.empty()) {
        SetTimer(g_app.host, kReadyTimer, 50, nullptr);
        PostMessageW(g_app.host, WM_ATRIUM_SERVER_READY, 0, 0);
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    ShutdownApp(mutex, startupThread);
    return 0;
}
