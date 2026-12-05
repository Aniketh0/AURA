#include "OsCompatibilityProbe.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <appmodel.h>
#include <shlobj.h>

namespace aura::platform::windows {

namespace {
using RtlGetVersionFn = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
} // namespace

OsVersionInfo OsCompatibilityProbe::QueryOsVersion() noexcept {
    OsVersionInfo out{};
    if (HMODULE ntdll = ::GetModuleHandleW(L"ntdll.dll")) {
        auto fn = reinterpret_cast<RtlGetVersionFn>(::GetProcAddress(ntdll, "RtlGetVersion"));
        if (fn != nullptr) {
            RTL_OSVERSIONINFOW rovi{};
            rovi.dwOSVersionInfoSize = sizeof(rovi);
            if (fn(&rovi) == 0) {
                out.major = rovi.dwMajorVersion;
                out.minor = rovi.dwMinorVersion;
                out.build = rovi.dwBuildNumber;
            }
        }
    }
    return out;
}

bool OsCompatibilityProbe::HasPackageIdentity() noexcept {
    UINT32 length = 0;
    const LONG rc = ::GetCurrentPackageFullName(&length, nullptr);
    return rc != APPMODEL_ERROR_NO_PACKAGE;
}

std::string OsCompatibilityProbe::QueryPackageFamilyName() {
    UINT32 length = 0;
    const LONG rc = ::GetCurrentPackageFamilyName(&length, nullptr);
    if (rc != ERROR_INSUFFICIENT_BUFFER || length == 0) {
        return {};
    }
    std::wstring wide(length, L'\0');
    if (::GetCurrentPackageFamilyName(&length, wide.data()) != ERROR_SUCCESS) {
        return {};
    }
    if (!wide.empty() && wide.back() == L'\0') {
        wide.pop_back();
    }
    const int utf8Len = ::WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (utf8Len <= 0) return {};
    std::string utf8(static_cast<std::size_t>(utf8Len), '\0');
    ::WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), utf8Len, nullptr, nullptr);
    return utf8;
}

bool OsCompatibilityProbe::IsSystemReducedMotionEnabled() noexcept {
    BOOL clientAreaAnimation = TRUE;
    if (::SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &clientAreaAnimation, 0)) {
        return clientAreaAnimation == FALSE;
    }
    return false;
}

bool OsCompatibilityProbe::IsHighContrastEnabled() noexcept {
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    if (::SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0)) {
        return (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    }
    return false;
}

std::filesystem::path OsCompatibilityProbe::ResolveConfigDirectory() {
    PWSTR localAppData = nullptr;
    if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &localAppData)) &&
        localAppData != nullptr) {
        std::filesystem::path base(localAppData);
        ::CoTaskMemFree(localAppData);
        return base / L"AURA";
    }
    return std::filesystem::current_path() / "AURA_Data";
}

} // namespace aura::platform::windows
#endif
