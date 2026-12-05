#include "CoreAudioEndpointService.h"

#ifdef _WIN32
#include <initguid.h>
#include <functiondiscoverykeys_devpkey.h>
#include <propvarutil.h>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "propsys.lib")

namespace aura::platform::windows {

namespace {

// {8E42B917-5D24-4A1D-9A7C-A02A1A0D1001} — Identifies volume changes initiated by AURA's own slider
constexpr GUID kAuraVolumeEventContext = {
    0x8e42b917, 0x5d24, 0x4a1d, {0x9a, 0x7c, 0xa0, 0x2a, 0x1a, 0x0d, 0x10, 0x01}};

std::string WideToUtf8Audio(const wchar_t* w) {
    if (!w || *w == L'\0') return "System Audio";
    const int n = ::WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return "System Audio";
    std::string out(static_cast<std::size_t>(n - 1), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), n - 1, nullptr, nullptr);
    return out;
}

class EndpointVolumeCallbackImpl final : public IAudioEndpointVolumeCallback {
public:
    explicit EndpointVolumeCallbackImpl(CoreAudioEndpointService* owner) noexcept : owner_(owner) {}

    ULONG STDMETHODCALLTYPE AddRef() noexcept override {
        return ++refCount_;
    }

    ULONG STDMETHODCALLTYPE Release() noexcept override {
        const ULONG rem = --refCount_;
        if (rem == 0) delete this;
        return rem;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) noexcept override {
        if (!ppvObject) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IAudioEndpointVolumeCallback)) {
            *ppvObject = static_cast<IAudioEndpointVolumeCallback*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA pNotify) noexcept override {
        if (!pNotify) return E_INVALIDARG;
        CoreAudioEndpointService* owner = owner_.load(std::memory_order_acquire);
        if (owner != nullptr) {
            const bool selfInit = ::IsEqualGUID(pNotify->guidEventContext, kAuraVolumeEventContext) != FALSE;
            owner->HandleEndpointNotify(pNotify->fMasterVolume, pNotify->bMuted != FALSE, selfInit);
        }
        return S_OK;
    }

    void DetachOwner() noexcept {
        owner_.store(nullptr, std::memory_order_release);
    }

private:
    std::atomic<ULONG> refCount_{1};
    std::atomic<CoreAudioEndpointService*> owner_;
};

class DeviceNotificationClientImpl final : public IMMNotificationClient {
public:
    explicit DeviceNotificationClientImpl(CoreAudioEndpointService* owner) noexcept : owner_(owner) {}

    ULONG STDMETHODCALLTYPE AddRef() noexcept override { return ++refCount_; }
    ULONG STDMETHODCALLTYPE Release() noexcept override {
        const ULONG rem = --refCount_;
        if (rem == 0) delete this;
        return rem;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) noexcept override {
        if (!ppvObject) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IMMNotificationClient)) {
            *ppvObject = static_cast<IMMNotificationClient*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) noexcept override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) noexcept override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) noexcept override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) noexcept override { return S_OK; }

    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(
        EDataFlow flow,
        ERole role,
        LPCWSTR /*pwstrDefaultDeviceId*/) noexcept override {
        if (flow == eRender && (role == eMultimedia || role == eConsole)) {
            if (auto* owner = owner_.load(std::memory_order_acquire)) {
                owner->HandleDefaultEndpointChanged();
            }
        }
        return S_OK;
    }

    void DetachOwner() noexcept {
        owner_.store(nullptr, std::memory_order_release);
    }

private:
    std::atomic<ULONG> refCount_{1};
    std::atomic<CoreAudioEndpointService*> owner_;
};

} // namespace

CoreAudioEndpointService::CoreAudioEndpointService() = default;

CoreAudioEndpointService::~CoreAudioEndpointService() {
    Stop();
}

bool CoreAudioEndpointService::Start(VolumeCallback onVolumeChanged) {
    std::scoped_lock lock(mutex_);
    callback_ = std::move(onVolumeChanged);

    HRESULT hr = ::CoCreateInstance(
        __uuidof(MMDeviceEnumerator),
        nullptr,
        CLSCTX_INPROC_SERVER,
        __uuidof(IMMDeviceEnumerator),
        enumerator_.put_void());
    if (FAILED(hr) || !enumerator_) {
        status_ = aura::core::ProviderHealthStatus::Degraded;
        statusDetail_ = "Failed to instantiate MMDeviceEnumerator";
        ++errorCount_;
        return false;
    }

    auto* rawDevClient = new DeviceNotificationClientImpl(this);
    deviceClient_.attach(rawDevClient);
    if (SUCCEEDED(enumerator_->RegisterEndpointNotificationCallback(deviceClient_.get()))) {
        deviceClientRegistered_ = true;
    }

    return BindDefaultRenderEndpointLocked();
}

bool CoreAudioEndpointService::BindDefaultRenderEndpointLocked() {
    UnbindEndpointLocked();
    if (!enumerator_) return false;

    winrt::com_ptr<IMMDevice> defaultDevice;
    HRESULT hr = enumerator_->GetDefaultAudioEndpoint(eRender, eMultimedia, defaultDevice.put());
    if (FAILED(hr) || !defaultDevice) {
        // Zero audio endpoints attached (e.g., unplugged DAC / headless desktop) — graceful degraded state!
        status_ = aura::core::ProviderHealthStatus::Degraded;
        statusDetail_ = "No active audio output endpoint connected";
        activeEndpointName_ = "No Output Device";
        return false;
    }

    // Read friendly endpoint name
    winrt::com_ptr<IPropertyStore> props;
    if (SUCCEEDED(defaultDevice->OpenPropertyStore(STGM_READ, props.put())) && props) {
        PROPVARIANT varName{};
        ::PropVariantInit(&varName);
        if (SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName, &varName)) && varName.vt == VT_LPWSTR) {
            activeEndpointName_ = WideToUtf8Audio(varName.pwszVal);
        }
        ::PropVariantClear(&varName);
    }

    hr = defaultDevice->Activate(
        __uuidof(IAudioEndpointVolume),
        CLSCTX_INPROC_SERVER,
        nullptr,
        endpointVolume_.put_void());
    if (FAILED(hr) || !endpointVolume_) {
        status_ = aura::core::ProviderHealthStatus::Degraded;
        statusDetail_ = "Failed to activate IAudioEndpointVolume";
        ++errorCount_;
        return false;
    }

    float lvl = 0.5f;
    BOOL muted = FALSE;
    (void)endpointVolume_->GetMasterVolumeLevelScalar(&lvl);
    (void)endpointVolume_->GetMute(&muted);
    cachedLevel_ = lvl;
    cachedMuted_ = (muted != FALSE);

    auto* rawVolCb = new EndpointVolumeCallbackImpl(this);
    volumeCallback_.attach(rawVolCb);
    if (SUCCEEDED(endpointVolume_->RegisterControlChangeNotify(volumeCallback_.get()))) {
        volumeCallbackRegistered_ = true;
        status_ = aura::core::ProviderHealthStatus::Healthy;
        statusDetail_ = "Subscribed to Core Audio endpoint callbacks";
        return true;
    }

    status_ = aura::core::ProviderHealthStatus::Degraded;
    statusDetail_ = "Failed to register endpoint volume callback";
    return false;
}

void CoreAudioEndpointService::UnbindEndpointLocked() noexcept {
    if (endpointVolume_ && volumeCallback_ && volumeCallbackRegistered_) {
        (void)endpointVolume_->UnregisterControlChangeNotify(volumeCallback_.get());
        volumeCallbackRegistered_ = false;
    }
    if (volumeCallback_) {
        static_cast<EndpointVolumeCallbackImpl*>(volumeCallback_.get())->DetachOwner();
        volumeCallback_ = nullptr;
    }
    endpointVolume_ = nullptr;
}

void CoreAudioEndpointService::Stop() noexcept {
    std::scoped_lock lock(mutex_);
    callback_ = nullptr;
    UnbindEndpointLocked();

    if (enumerator_ && deviceClient_ && deviceClientRegistered_) {
        (void)enumerator_->UnregisterEndpointNotificationCallback(deviceClient_.get());
        deviceClientRegistered_ = false;
    }
    if (deviceClient_) {
        static_cast<DeviceNotificationClientImpl*>(deviceClient_.get())->DetachOwner();
        deviceClient_ = nullptr;
    }
    enumerator_ = nullptr;
    status_ = aura::core::ProviderHealthStatus::Stopped;
    statusDetail_ = "Stopped";
}

void CoreAudioEndpointService::HandleEndpointNotify(float level, bool muted, bool selfInitiated) {
    VolumeCallback cb;
    aura::core::VolumePayload payload{};
    {
        std::scoped_lock lock(mutex_);
        cachedLevel_ = level;
        cachedMuted_ = muted;
        payload = {level, muted, activeEndpointName_};
        cb = callback_;
    }
    if (cb) {
        cb(payload, selfInitiated);
    }
}

void CoreAudioEndpointService::HandleDefaultEndpointChanged() {
    VolumeCallback cb;
    aura::core::VolumePayload payload{};
    bool bound = false;
    {
        std::scoped_lock lock(mutex_);
        bound = BindDefaultRenderEndpointLocked();
        payload = {cachedLevel_, cachedMuted_, activeEndpointName_};
        cb = callback_;
    }
    if (bound && cb) {
        cb(payload, false);
    }
}

aura::core::ProviderHealthSnapshot CoreAudioEndpointService::Health() const {
    std::scoped_lock lock(mutex_);
    return {"windows.audio.endpoint", status_, statusDetail_, 0, errorCount_};
}

aura::core::VolumePayload CoreAudioEndpointService::CurrentVolume() const {
    std::scoped_lock lock(mutex_);
    return {cachedLevel_, cachedMuted_, activeEndpointName_};
}

bool CoreAudioEndpointService::SetMasterVolume(float levelNormalized) {
    std::scoped_lock lock(mutex_);
    if (!endpointVolume_) return false;
    const float clamped = (levelNormalized < 0.0f) ? 0.0f : ((levelNormalized > 1.0f) ? 1.0f : levelNormalized);
    return SUCCEEDED(endpointVolume_->SetMasterVolumeLevelScalar(clamped, &kAuraVolumeEventContext));
}

bool CoreAudioEndpointService::SetMute(bool muted) {
    std::scoped_lock lock(mutex_);
    if (!endpointVolume_) return false;
    return SUCCEEDED(endpointVolume_->SetMute(muted ? TRUE : FALSE, &kAuraVolumeEventContext));
}

bool CoreAudioEndpointService::ToggleMute() {
    bool cur = false;
    {
        std::scoped_lock lock(mutex_);
        cur = cachedMuted_;
    }
    return SetMute(!cur);
}

} // namespace aura::platform::windows
#endif
