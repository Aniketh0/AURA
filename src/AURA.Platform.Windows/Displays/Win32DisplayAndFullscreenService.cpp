#include "Win32DisplayAndFullscreenService.h"

#ifdef _WIN32
#include <shellapi.h>
#include <shellscalingapi.h>

#pragma comment(lib, "shcore.lib")
#pragma comment(lib, "shell32.lib")

namespace aura::platform::windows {

namespace {

std::mutex g_winEventInstanceMutex;
Win32DisplayAndFullscreenService* g_activeDisplayService = nullptr;

std::string WideToUtf8(const wchar_t* wstr) {
    if (!wstr || *wstr == L'\0') return {};
    const int len = ::WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return {};
    std::string out(static_cast<std::size_t>(len - 1), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, wstr, -1, out.data(), len - 1, nullptr, nullptr);
    return out;
}

BOOL CALLBACK MonitorEnumProc(HMONITOR hMon, HDC /*hdc*/, LPRECT /*lprc*/, LPARAM dwData) {
    auto* list = reinterpret_cast<std::vector<aura::core::MonitorDescriptor>*>(dwData);
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (!::GetMonitorInfoW(hMon, &mi)) {
        return TRUE;
    }

    UINT dpiX = 96;
    UINT dpiY = 96;
    if (FAILED(::GetDpiForMonitor(hMon, MDT_EFFECTIVE_DPI, &dpiX, &dpiY))) {
        dpiX = 96;
        dpiY = 96;
    }

    std::uint32_t rotationDeg = 0;
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (::EnumDisplaySettingsExW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm, 0)) {
        switch (dm.dmDisplayOrientation) {
            case DMDO_90: rotationDeg = 90; break;
            case DMDO_180: rotationDeg = 180; break;
            case DMDO_270: rotationDeg = 270; break;
            default: rotationDeg = 0; break;
        }
    }

    const std::string devId = WideToUtf8(mi.szDevice);
    const std::int32_t w = mi.rcMonitor.right - mi.rcMonitor.left;
    const std::int32_t h = mi.rcMonitor.bottom - mi.rcMonitor.top;
    const bool primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;

    aura::core::MonitorDescriptor desc{};
    desc.monitorId = devId;
    desc.friendlyName = (primary ? "Primary Display (" : "Secondary Display (") +
                        std::to_string(w) + "x" + std::to_string(h) + " @ " +
                        std::to_string((dpiX * 100) / 96) + "%)";
    desc.isPrimary = primary;
    desc.bounds = {mi.rcMonitor.left, mi.rcMonitor.top, w, h};
    desc.workArea = {
        mi.rcWork.left,
        mi.rcWork.top,
        mi.rcWork.right - mi.rcWork.left,
        mi.rcWork.bottom - mi.rcWork.top};
    desc.dpiX = dpiX;
    desc.dpiY = dpiY;
    desc.rotationDegrees = rotationDeg;

    list->push_back(std::move(desc));
    return TRUE;
}

aura::core::OsNotificationState QueryShellNotificationState() noexcept {
    QUERY_USER_NOTIFICATION_STATE quns = QUNS_ACCEPTS_NOTIFICATIONS;
    if (SUCCEEDED(::SHQueryUserNotificationState(&quns))) {
        switch (quns) {
            case QUNS_NOT_PRESENT:
                return aura::core::OsNotificationState::AppNotPresent;
            case QUNS_BUSY:
                return aura::core::OsNotificationState::BusyFullscreenApp;
            case QUNS_RUNNING_D3D_FULL_SCREEN:
                return aura::core::OsNotificationState::RunningD3dFullscreen;
            case QUNS_PRESENTATION_MODE:
                return aura::core::OsNotificationState::PresentationMode;
            case QUNS_QUIET_TIME:
                return aura::core::OsNotificationState::QuietTime;
            case QUNS_ACCEPTS_NOTIFICATIONS:
            default:
                return aura::core::OsNotificationState::AcceptsNotifications;
        }
    }
    return aura::core::OsNotificationState::AcceptsNotifications;
}

} // namespace

Win32DisplayAndFullscreenService::~Win32DisplayAndFullscreenService() {
    StopMonitoring();
}

void Win32DisplayAndFullscreenService::RegisterAuraWindowHandle(void* hwnd) noexcept {
    if (!hwnd) return;
    std::scoped_lock lock(mutex_);
    ownHwnds_.push_back(hwnd);
}

std::vector<aura::core::MonitorDescriptor> Win32DisplayAndFullscreenService::EnumerateMonitors() const {
    std::vector<aura::core::MonitorDescriptor> out;
    ::EnumDisplayMonitors(nullptr, nullptr, &MonitorEnumProc, reinterpret_cast<LPARAM>(&out));
    return out;
}

aura::core::ForegroundWindowObservation Win32DisplayAndFullscreenService::QueryForegroundObservation() const {
    aura::core::ForegroundWindowObservation obs{};
    obs.osState = QueryShellNotificationState();

    HWND fg = ::GetForegroundWindow();
    if (fg == nullptr || !::IsWindowVisible(fg)) {
        obs.hasForegroundWindow = false;
        return obs;
    }
    obs.hasForegroundWindow = true;

    {
        std::scoped_lock lock(mutex_);
        for (void* own : ownHwnds_) {
            if (fg == static_cast<HWND>(own)) {
                obs.isAuraOwnWindow = true;
                return obs;
            }
        }
    }

    wchar_t className[64]{};
    if (::GetClassNameW(fg, className, 64) > 0) {
        if (wcscmp(className, L"Progman") == 0 ||
            wcscmp(className, L"WorkerW") == 0 ||
            wcscmp(className, L"Shell_TrayWnd") == 0 ||
            wcscmp(className, L"Shell_SecondaryTrayWnd") == 0) {
            obs.isDesktopOrShellWindow = true;
            return obs;
        }
    }

    const LONG_PTR style = ::GetWindowLongPtrW(fg, GWL_STYLE);
    obs.isMaximizedStyle = (style & WS_MAXIMIZE) != 0;
    obs.hasCaptionOrThickFrame = (style & (WS_CAPTION | WS_THICKFRAME)) != 0;

    RECT rc{};
    if (::GetWindowRect(fg, &rc)) {
        obs.windowBounds = {rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top};
    }
    return obs;
}

void Win32DisplayAndFullscreenService::StartMonitoring(
    TopologyChangedCallback onTopologyChanged,
    ForegroundChangedCallback onForegroundChanged) {
    {
        std::scoped_lock lock(mutex_);
        topologyCb_ = std::move(onTopologyChanged);
        foregroundCb_ = std::move(onForegroundChanged);
    }
    {
        std::scoped_lock lock(g_winEventInstanceMutex);
        g_activeDisplayService = this;
    }

    foregroundHook_ = ::SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND,
        EVENT_SYSTEM_FOREGROUND,
        nullptr,
        &Win32DisplayAndFullscreenService::WinEventProc,
        0,
        0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

    locationHook_ = ::SetWinEventHook(
        EVENT_OBJECT_LOCATIONCHANGE,
        EVENT_OBJECT_LOCATIONCHANGE,
        nullptr,
        &Win32DisplayAndFullscreenService::WinEventProc,
        0,
        0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
}

void Win32DisplayAndFullscreenService::StopMonitoring() noexcept {
    if (foregroundHook_ != nullptr) {
        ::UnhookWinEvent(foregroundHook_);
        foregroundHook_ = nullptr;
    }
    if (locationHook_ != nullptr) {
        ::UnhookWinEvent(locationHook_);
        locationHook_ = nullptr;
    }
    {
        std::scoped_lock lock(g_winEventInstanceMutex);
        if (g_activeDisplayService == this) {
            g_activeDisplayService = nullptr;
        }
    }
    std::scoped_lock lock(mutex_);
    topologyCb_ = nullptr;
    foregroundCb_ = nullptr;
}

void Win32DisplayAndFullscreenService::NotifyDisplayTopologyChanged() {
    TopologyChangedCallback cb;
    {
        std::scoped_lock lock(mutex_);
        cb = topologyCb_;
    }
    if (cb) {
        cb(EnumerateMonitors());
    }
}

void CALLBACK Win32DisplayAndFullscreenService::WinEventProc(
    HWINEVENTHOOK /*hWinEventHook*/,
    DWORD event,
    HWND hwnd,
    LONG idObject,
    LONG idChild,
    DWORD /*idEventThread*/,
    DWORD /*dwmsEventTime*/) noexcept {
    if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF || hwnd == nullptr) {
        return;
    }
    if (event == EVENT_OBJECT_LOCATIONCHANGE && hwnd != ::GetForegroundWindow()) {
        return;
    }

    Win32DisplayAndFullscreenService* svc = nullptr;
    {
        std::scoped_lock lock(g_winEventInstanceMutex);
        svc = g_activeDisplayService;
    }
    if (!svc) return;

    ForegroundChangedCallback cb;
    {
        std::scoped_lock lock(svc->mutex_);
        cb = svc->foregroundCb_;
    }
    if (cb) {
        cb(svc->QueryForegroundObservation());
    }
}

} // namespace aura::platform::windows
#endif
