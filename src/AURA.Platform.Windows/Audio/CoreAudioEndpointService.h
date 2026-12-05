#pragma once

#include "../../AURA.Core/Providers/ProviderContracts.h"

#include <atomic>
#include <mutex>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <winrt/base.h>
#endif

namespace aura::platform::windows {

class CoreAudioEndpointService final : public aura::core::IAudioService {
public:
    CoreAudioEndpointService();
    ~CoreAudioEndpointService() override;

    bool Start(VolumeCallback onVolumeChanged) override;
    void Stop() noexcept override;
    [[nodiscard]] aura::core::ProviderHealthSnapshot Health() const override;
    [[nodiscard]] aura::core::VolumePayload CurrentVolume() const override;

    bool SetMasterVolume(float levelNormalized) override;
    bool SetMute(bool muted) override;
    bool ToggleMute() override;

    // Invoked by internal COM callbacks on endpoint notifications or default device hot-swap
    void HandleEndpointNotify(float level, bool muted, bool selfInitiated);
    void HandleDefaultEndpointChanged();

private:
#ifdef _WIN32
    bool BindDefaultRenderEndpointLocked();
    void UnbindEndpointLocked() noexcept;

    winrt::com_ptr<IMMDeviceEnumerator> enumerator_{};
    winrt::com_ptr<IMMNotificationClient> deviceClient_{};
    winrt::com_ptr<IAudioEndpointVolume> endpointVolume_{};
    winrt::com_ptr<IAudioEndpointVolumeCallback> volumeCallback_{};
    bool deviceClientRegistered_{false};
    bool volumeCallbackRegistered_{false};
#endif

    mutable std::mutex mutex_;
    VolumeCallback callback_{};
    std::string activeEndpointName_{"System Audio"};
    float cachedLevel_{0.5f};
    bool cachedMuted_{false};
    aura::core::ProviderHealthStatus status_{aura::core::ProviderHealthStatus::Stopped};
    std::string statusDetail_{"Stopped"};
    std::uint64_t errorCount_{0};
};

} // namespace aura::platform::windows
