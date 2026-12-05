#include "ActivityContentPresenter.h"
#include "../Themes/WinUiBrushPalette.h"

#include <chrono>
#include <cstdio>
#include <ctime>

#ifdef _WIN32
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.Storage.Streams.h>
#endif

namespace aura::ui {

ActivityContentPresenter::ActivityContentPresenter(
    std::shared_ptr<aura::core::IActivityOrchestrator> orchestrator,
    std::shared_ptr<aura::core::SteadyTimerService> timerService,
    std::function<void()> onOpenSettingsRequested)
    : orchestrator_(std::move(orchestrator)),
      timerService_(std::move(timerService)),
      onOpenSettingsRequested_(std::move(onOpenSettingsRequested)) {
#ifdef _WIN32
    rootGrid_ = winrt::Microsoft::UI::Xaml::Controls::Grid();
    rootGrid_.HorizontalAlignment(winrt::Microsoft::UI::Xaml::HorizontalAlignment::Stretch);
    rootGrid_.VerticalAlignment(winrt::Microsoft::UI::Xaml::VerticalAlignment::Stretch);
#endif
}

std::string ActivityContentPresenter::FormatDurationMmSs(std::chrono::milliseconds duration) {
    const auto totalSec = std::max<std::int64_t>(0, duration.count() / 1000);
    const auto hrs = totalSec / 3600;
    const auto mins = (totalSec % 3600) / 60;
    const auto secs = totalSec % 60;
    char buf[32]{};
    if (hrs > 0) {
        std::snprintf(buf, sizeof(buf), "%lld:%02lld:%02lld",
                      static_cast<long long>(hrs),
                      static_cast<long long>(mins),
                      static_cast<long long>(secs));
    } else {
        std::snprintf(buf, sizeof(buf), "%02lld:%02lld",
                      static_cast<long long>(mins),
                      static_cast<long long>(secs));
    }
    return std::string(buf);
}

#ifdef _WIN32
namespace {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

Button CreateActionButton(
    const wchar_t* label,
    const aura::core::DesignTokens& tokens,
    bool accentHighlight = false) {
    Button btn;
    btn.Content(winrt::box_value(winrt::hstring(label)));
    btn.CornerRadius(CornerRadiusHelper::FromUniformRadius(14.0));
    btn.Padding(ThicknessHelper::FromLengths(11.0, 5.0, 11.0, 5.0));
    btn.BorderThickness(ThicknessHelper::FromUniformLength(0.0));
    btn.Background(WinUiBrushPalette::CreateSolidBrush(
        accentHighlight ? tokens.accentPrimary : tokens.surfaceInteractiveHover));
    btn.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.textPrimary));
    return btn;
}

winrt::fire_and_forget LoadArtworkIntoImageAsync(
    Image targetImage,
    std::vector<std::uint8_t> bytes) {
    if (bytes.empty() || !targetImage) co_return;
    try {
        winrt::Windows::Storage::Streams::InMemoryRandomAccessStream stream;
        winrt::Windows::Storage::Streams::DataWriter writer(stream);
        writer.WriteBytes(bytes);
        co_await writer.StoreAsync();
        writer.DetachStream();
        stream.Seek(0);

        Media::Imaging::BitmapImage bmp;
        bmp.DecodePixelWidth(64);
        co_await bmp.SetSourceAsync(stream);
        targetImage.Source(bmp);
    } catch (...) {
        // Gracefully ignore corrupt/unsupported stream bytes
    }
}

std::wstring CurrentLocalClockHHMM() {
    const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm localTm{};
    localtime_s(&localTm, &now);
    wchar_t buf[16]{};
    std::swprintf(buf, 16, L"%02d:%02d", localTm.tm_hour, localTm.tm_min);
    return std::wstring(buf);
}

} // namespace

void ActivityContentPresenter::UpdatePresentation(
    const aura::core::PresentationFrame& frame,
    const aura::core::AuraConfig& config) {
    if (!rootGrid_) return;

    if (frame.visualState == aura::core::IslandVisualState::HiddenFullscreen) {
        rootGrid_.Children().Clear();
        lastState_ = frame.visualState;
        return;
    }

    // Avoid tearing down interactive sliders on steady idle frames when nothing changed
    if (frame.activities.revision == lastRenderedRevision_ &&
        frame.visualState == lastState_ &&
        frame.resolvedTheme.themeId == lastThemeId_ &&
        rootGrid_.Children().Size() > 0 &&
        frame.visualState != aura::core::IslandVisualState::Compact) {
        return;
    }

    lastRenderedRevision_ = frame.activities.revision;
    lastState_ = frame.visualState;
    lastThemeId_ = frame.resolvedTheme.themeId;

    rootGrid_.Children().Clear();

    switch (frame.visualState) {
        case aura::core::IslandVisualState::Idle:
            BuildIdleView(frame, config);
            break;
        case aura::core::IslandVisualState::Compact:
            BuildCompactView(frame);
            break;
        case aura::core::IslandVisualState::Expanded:
            BuildExpandedOrInteractiveView(frame, false);
            break;
        case aura::core::IslandVisualState::Interactive:
            BuildExpandedOrInteractiveView(frame, true);
            break;
        default:
            break;
    }
}

void ActivityContentPresenter::BuildIdleView(
    const aura::core::PresentationFrame& frame,
    const aura::core::AuraConfig& config) {
    if (frame.targetGeometry.hoverStripOnly) {
        return;
    }

    StackPanel row;
    row.Orientation(Orientation::Horizontal);
    row.HorizontalAlignment(HorizontalAlignment::Center);
    row.VerticalAlignment(VerticalAlignment::Center);
    row.Spacing(8.0);

    if (frame.mode == aura::core::DisplayMode::Notch && config.notch.showIdleStatusDot) {
        Border dot;
        dot.Width(6.0);
        dot.Height(6.0);
        dot.CornerRadius(CornerRadiusHelper::FromUniformRadius(3.0));
        dot.Background(WinUiBrushPalette::CreateSolidBrush(frame.resolvedTheme.accentPrimary));
        row.Children().Append(dot);
    }

    if (frame.mode == aura::core::DisplayMode::Notch && config.notch.showIdleClock) {
        TextBlock clockTxt;
        clockTxt.Text(CurrentLocalClockHHMM());
        clockTxt.FontSize(11.5);
        clockTxt.Foreground(WinUiBrushPalette::CreateSolidBrush(frame.resolvedTheme.textSecondary));
        row.Children().Append(clockTxt);
    } else if (frame.mode == aura::core::DisplayMode::DynamicIsland) {
        Border pillAccent;
        pillAccent.Width(22.0);
        pillAccent.Height(4.0);
        pillAccent.Opacity(0.45);
        pillAccent.CornerRadius(CornerRadiusHelper::FromUniformRadius(2.0));
        pillAccent.Background(WinUiBrushPalette::CreateSolidBrush(frame.resolvedTheme.textMuted));
        row.Children().Append(pillAccent);
    }

    rootGrid_.Children().Append(row);
}

void ActivityContentPresenter::BuildCompactView(const aura::core::PresentationFrame& frame) {
    if (!frame.activities.primaryActivity.has_value()) return;
    const auto& act = *frame.activities.primaryActivity;
    const auto& tok = frame.resolvedTheme;

    Grid bar;
    bar.Padding(ThicknessHelper::FromLengths(12.0, 0.0, 12.0, 0.0));
    ColumnDefinition cLeft;
    cLeft.Width(GridLengthHelper::Auto());
    ColumnDefinition cMid;
    cMid.Width(GridLengthHelper::FromValueAndType(1.0, GridUnitType::Star));
    ColumnDefinition cRight;
    cRight.Width(GridLengthHelper::Auto());
    bar.ColumnDefinitions().Append(cLeft);
    bar.ColumnDefinitions().Append(cMid);
    bar.ColumnDefinitions().Append(cRight);

    TextBlock leftBadge;
    leftBadge.VerticalAlignment(VerticalAlignment::Center);
    leftBadge.FontSize(12.0);
    leftBadge.Foreground(WinUiBrushPalette::CreateSolidBrush(tok.accentPrimary));

    TextBlock centerTitle;
    centerTitle.VerticalAlignment(VerticalAlignment::Center);
    centerTitle.Margin(ThicknessHelper::FromLengths(8.0, 0.0, 8.0, 0.0));
    centerTitle.FontSize(12.0);
    centerTitle.TextTrimming(TextTrimming::CharacterEllipsis);
    centerTitle.MaxLines(1);
    centerTitle.Foreground(WinUiBrushPalette::CreateSolidBrush(tok.textPrimary));

    TextBlock rightMetric;
    rightMetric.VerticalAlignment(VerticalAlignment::Center);
    rightMetric.FontSize(11.5);
    rightMetric.Foreground(WinUiBrushPalette::CreateSolidBrush(tok.textSecondary));

    std::visit([&](const auto& p) {
        using T = std::decay_t<decltype(p)>;
        if constexpr (std::is_same_v<T, aura::core::MediaPayload>) {
            leftBadge.Text(p.status == aura::core::PlaybackStatus::Playing ? L"♫" : L"⏸");
            centerTitle.Text(winrt::to_hstring(p.title));
            rightMetric.Text(winrt::to_hstring(p.artist));
        } else if constexpr (std::is_same_v<T, aura::core::VolumePayload>) {
            leftBadge.Text(p.isMuted ? L"🔇" : L"🔊");
            centerTitle.Text(winrt::to_hstring(p.endpointName));
            const int pct = static_cast<int>(std::lround(p.levelNormalized * 100.0f));
            rightMetric.Text(p.isMuted ? L"Muted" : winrt::to_hstring(std::to_string(pct) + "%"));
        } else if constexpr (std::is_same_v<T, aura::core::TimerPayload>) {
            leftBadge.Text(L"⏱");
            centerTitle.Text(winrt::to_hstring(p.label));
            rightMetric.Text(winrt::to_hstring(FormatDurationMmSs(p.remaining)));
        } else if constexpr (std::is_same_v<T, aura::core::NotificationPayload>) {
            leftBadge.Text(L"🔔");
            centerTitle.Text(winrt::to_hstring(p.title));
            rightMetric.Text(winrt::to_hstring(p.appDisplayName));
        } else if constexpr (std::is_same_v<T, aura::core::ProgressPayload>) {
            leftBadge.Text(L"⟳");
            centerTitle.Text(winrt::to_hstring(p.title));
            const int pct = static_cast<int>(std::lround(p.progressNormalized * 100.0f));
            rightMetric.Text(winrt::to_hstring(std::to_string(pct) + "%"));
        }
    }, act.payload);

    Grid::SetColumn(leftBadge, 0);
    Grid::SetColumn(centerTitle, 1);
    Grid::SetColumn(rightMetric, 2);
    bar.Children().Append(leftBadge);
    bar.Children().Append(centerTitle);
    bar.Children().Append(rightMetric);

    rootGrid_.Children().Append(bar);
}

void ActivityContentPresenter::BuildExpandedOrInteractiveView(
    const aura::core::PresentationFrame& frame,
    bool interactive) {
    const auto& tok = frame.resolvedTheme;

    StackPanel container;
    container.Orientation(Orientation::Vertical);
    container.Padding(ThicknessHelper::FromLengths(16.0, 12.0, 16.0, 12.0));
    container.Spacing(10.0);
    container.VerticalAlignment(VerticalAlignment::Center);

    if (!frame.activities.primaryActivity.has_value()) {
        PopulateQuickIdleLauncher(container, tok);
        rootGrid_.Children().Append(container);
        return;
    }

    const auto& rec = *frame.activities.primaryActivity;
    std::visit([&](const auto& p) {
        using T = std::decay_t<decltype(p)>;
        if constexpr (std::is_same_v<T, aura::core::MediaPayload>) {
            PopulateMediaInteractive(container, rec, p, tok, interactive);
        } else if constexpr (std::is_same_v<T, aura::core::VolumePayload>) {
            PopulateVolumeInteractive(container, p, tok, interactive);
        } else if constexpr (std::is_same_v<T, aura::core::TimerPayload>) {
            PopulateTimerInteractive(container, p, tok, interactive);
        } else if constexpr (std::is_same_v<T, aura::core::NotificationPayload>) {
            PopulateNotificationInteractive(container, p, tok, interactive);
        } else if constexpr (std::is_same_v<T, aura::core::ProgressPayload>) {
            TextBlock title;
            title.Text(winrt::to_hstring(p.title));
            title.FontSize(13.5);
            title.Foreground(WinUiBrushPalette::CreateSolidBrush(tok.textPrimary));
            container.Children().Append(title);

            ProgressBar bar;
            bar.Minimum(0.0);
            bar.Maximum(1.0);
            bar.Value(p.progressNormalized);
            bar.IsIndeterminate(p.indeterminate);
            container.Children().Append(bar);
        }
    }, rec.payload);

    rootGrid_.Children().Append(container);
}

void ActivityContentPresenter::PopulateMediaInteractive(
    const StackPanel& host,
    const aura::core::ActivityRecord& rec,
    const aura::core::MediaPayload& media,
    const aura::core::DesignTokens& tokens,
    bool interactive) {
    Grid topRow;
    ColumnDefinition colArt; colArt.Width(GridLengthHelper::Auto());
    ColumnDefinition colMeta; colMeta.Width(GridLengthHelper::FromValueAndType(1.0, GridUnitType::Star));
    ColumnDefinition colGear; colGear.Width(GridLengthHelper::Auto());
    topRow.ColumnDefinitions().Append(colArt);
    topRow.ColumnDefinitions().Append(colMeta);
    topRow.ColumnDefinitions().Append(colGear);

    Border artFrame;
    artFrame.Width(46.0);
    artFrame.Height(46.0);
    artFrame.CornerRadius(CornerRadiusHelper::FromUniformRadius(10.0));
    artFrame.Background(WinUiBrushPalette::CreateSolidBrush(tokens.surfaceElevated));
    if (!media.artworkPngOrJpeg.empty()) {
        Image img;
        img.Stretch(Media::Stretch::UniformToFill);
        LoadArtworkIntoImageAsync(img, media.artworkPngOrJpeg);
        artFrame.Child(img);
    } else {
        TextBlock fallbackGlyph;
        fallbackGlyph.Text(L"♫");
        fallbackGlyph.FontSize(18.0);
        fallbackGlyph.HorizontalAlignment(HorizontalAlignment::Center);
        fallbackGlyph.VerticalAlignment(VerticalAlignment::Center);
        fallbackGlyph.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.accentPrimary));
        artFrame.Child(fallbackGlyph);
    }

    StackPanel meta;
    meta.Margin(ThicknessHelper::FromLengths(12.0, 0.0, 8.0, 0.0));
    meta.VerticalAlignment(VerticalAlignment::Center);

    TextBlock title;
    title.Text(winrt::to_hstring(media.title));
    title.FontSize(13.5);
    title.MaxLines(1);
    title.TextTrimming(TextTrimming::CharacterEllipsis);
    title.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.textPrimary));

    TextBlock subtitle;
    const std::string sub = media.artist.empty()
        ? media.sourceDisplayName
        : (media.artist + " · " + media.sourceDisplayName);
    subtitle.Text(winrt::to_hstring(sub));
    subtitle.FontSize(11.5);
    subtitle.MaxLines(1);
    subtitle.TextTrimming(TextTrimming::CharacterEllipsis);
    subtitle.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.textSecondary));

    meta.Children().Append(title);
    meta.Children().Append(subtitle);

    Grid::SetColumn(artFrame, 0);
    Grid::SetColumn(meta, 1);
    topRow.Children().Append(artFrame);
    topRow.Children().Append(meta);

    if (interactive && onOpenSettingsRequested_) {
        auto settingsBtn = CreateActionButton(L"⚙", tokens);
        settingsBtn.Click([cb = onOpenSettingsRequested_](const auto&, const auto&) { cb(); });
        Grid::SetColumn(settingsBtn, 2);
        topRow.Children().Append(settingsBtn);
    }

    host.Children().Append(topRow);

    if (!interactive) return;

    if (media.duration.count() > 0) {
        Slider seek;
        seek.Minimum(0.0);
        seek.Maximum(static_cast<double>(media.duration.count()));
        seek.Value(static_cast<double>(media.position.count()));
        seek.IsEnabled(media.canSeek);
        if (media.canSeek && orchestrator_) {
            seek.PointerCaptureLost([orch = orchestrator_, sid = media.sessionId, seek](const auto&, const auto&) {
                orch->DispatchAction({
                    .providerId = "windows.media.gsmtc",
                    .kind = aura::core::ActivityActionKind::MediaSeekToMs,
                    .numericArgument = seek.Value(),
                    .stringArgument = sid});
            });
        }
        host.Children().Append(seek);
    }

    StackPanel controls;
    controls.Orientation(Orientation::Horizontal);
    controls.HorizontalAlignment(HorizontalAlignment::Center);
    controls.Spacing(10.0);

    auto prevBtn = CreateActionButton(L"⏮", tokens);
    prevBtn.IsEnabled(media.canPrevious);
    prevBtn.Click([orch = orchestrator_, sid = media.sessionId](const auto&, const auto&) {
        if (orch) {
            orch->DispatchAction({
                .providerId = "windows.media.gsmtc",
                .kind = aura::core::ActivityActionKind::MediaPrevious,
                .stringArgument = sid});
        }
    });

    const bool playing = (media.status == aura::core::PlaybackStatus::Playing);
    auto playPauseBtn = CreateActionButton(playing ? L"⏸ Pause" : L"▶ Play", tokens, true);
    playPauseBtn.Click([orch = orchestrator_, sid = media.sessionId](const auto&, const auto&) {
        if (orch) {
            orch->DispatchAction({
                .providerId = "windows.media.gsmtc",
                .kind = aura::core::ActivityActionKind::MediaTogglePlayPause,
                .stringArgument = sid});
        }
    });

    auto nextBtn = CreateActionButton(L"⏭", tokens);
    nextBtn.IsEnabled(media.canNext);
    nextBtn.Click([orch = orchestrator_, sid = media.sessionId](const auto&, const auto&) {
        if (orch) {
            orch->DispatchAction({
                .providerId = "windows.media.gsmtc",
                .kind = aura::core::ActivityActionKind::MediaNext,
                .stringArgument = sid});
        }
    });

    controls.Children().Append(prevBtn);
    controls.Children().Append(playPauseBtn);
    controls.Children().Append(nextBtn);

    // Multi-session cycle button when >= 2 media apps are open simultaneously
    if (media.availableSessions.size() > 1) {
        std::string nextSid = media.availableSessions.front().sessionId;
        for (std::size_t i = 0; i < media.availableSessions.size(); ++i) {
            if (media.availableSessions[i].isCurrent) {
                nextSid = media.availableSessions[(i + 1) % media.availableSessions.size()].sessionId;
                break;
            }
        }
        auto switchBtn = CreateActionButton(L"⇄ Source", tokens);
        switchBtn.Click([orch = orchestrator_, nextSid](const auto&, const auto&) {
            if (orch) {
                orch->DispatchAction({
                    .providerId = "windows.media.gsmtc",
                    .kind = aura::core::ActivityActionKind::MediaSelectSession,
                    .stringArgument = nextSid});
            }
        });
        controls.Children().Append(switchBtn);
    }

    const bool isPinned = (rec.category == aura::core::ActivityCategory::Pinned);
    auto pinBtn = CreateActionButton(isPinned ? L"📌 Pinned" : L"📌", tokens);
    pinBtn.Click([orch = orchestrator_, id = rec.id, isPinned](const auto&, const auto&) {
        if (orch) {
            orch->SetPinned(id, !isPinned, aura::core::SteadyClock::now());
        }
    });
    controls.Children().Append(pinBtn);

    host.Children().Append(controls);
}

void ActivityContentPresenter::PopulateVolumeInteractive(
    const StackPanel& host,
    const aura::core::VolumePayload& vol,
    const aura::core::DesignTokens& tokens,
    bool interactive) {
    StackPanel header;
    header.Orientation(Orientation::Horizontal);
    header.Spacing(10.0);

    const int pct = static_cast<int>(std::lround(vol.levelNormalized * 100.0f));
    TextBlock label;
    label.Text(winrt::to_hstring(
        (vol.isMuted ? "Muted — " : (std::to_string(pct) + "% — ")) + vol.endpointName));
    label.FontSize(13.0);
    label.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.textPrimary));
    header.Children().Append(label);
    host.Children().Append(header);

    Slider volSlider;
    volSlider.Minimum(0.0);
    volSlider.Maximum(100.0);
    volSlider.Value(vol.levelNormalized * 100.0);
    volSlider.IsEnabled(interactive);
    if (interactive && orchestrator_) {
        volSlider.ValueChanged([orch = orchestrator_](const auto&, const Primitives::RangeBaseValueChangedEventArgs& e) {
            orch->DispatchAction({
                .providerId = "windows.audio.endpoint",
                .kind = aura::core::ActivityActionKind::AudioSetVolumeNormalized,
                .numericArgument = e.NewValue() / 100.0});
        });

        auto muteBtn = CreateActionButton(vol.isMuted ? L"Unmute" : L"Mute", tokens);
        muteBtn.Click([orch = orchestrator_](const auto&, const auto&) {
            orch->DispatchAction({
                .providerId = "windows.audio.endpoint",
                .kind = aura::core::ActivityActionKind::AudioToggleMute});
        });
        host.Children().Append(volSlider);
        host.Children().Append(muteBtn);
    } else {
        host.Children().Append(volSlider);
    }
}

void ActivityContentPresenter::PopulateTimerInteractive(
    const StackPanel& host,
    const aura::core::TimerPayload& timer,
    const aura::core::DesignTokens& tokens,
    bool interactive) {
    TextBlock header;
    header.Text(winrt::to_hstring(timer.label + "  ·  " + FormatDurationMmSs(timer.remaining)));
    header.FontSize(15.0);
    header.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.textPrimary));
    host.Children().Append(header);

    ProgressBar prog;
    prog.Minimum(0.0);
    prog.Maximum(1.0);
    prog.Value(timer.ProgressNormalized());
    host.Children().Append(prog);

    if (!interactive) return;

    StackPanel btns;
    btns.Orientation(Orientation::Horizontal);
    btns.Spacing(8.0);

    const bool running = (timer.state == aura::core::TimerRunState::Running);
    auto toggleBtn = CreateActionButton(running ? L"Pause" : L"Resume", tokens, true);
    toggleBtn.Click([orch = orchestrator_, tid = timer.timerId, running](const auto&, const auto&) {
        if (orch) {
            orch->DispatchAction({
                .providerId = "aura.timer",
                .kind = running ? aura::core::ActivityActionKind::TimerPause
                                : aura::core::ActivityActionKind::TimerResume,
                .stringArgument = tid});
        }
    });

    auto plusBtn = CreateActionButton(L"+1m", tokens);
    plusBtn.Click([orch = orchestrator_, tid = timer.timerId](const auto&, const auto&) {
        if (orch) {
            orch->DispatchAction({
                .providerId = "aura.timer",
                .kind = aura::core::ActivityActionKind::TimerAddOneMinute,
                .stringArgument = tid});
        }
    });

    auto cancelBtn = CreateActionButton(L"Cancel", tokens);
    cancelBtn.Click([orch = orchestrator_, tid = timer.timerId](const auto&, const auto&) {
        if (orch) {
            orch->DispatchAction({
                .providerId = "aura.timer",
                .kind = aura::core::ActivityActionKind::TimerCancel,
                .stringArgument = tid});
        }
    });

    btns.Children().Append(toggleBtn);
    btns.Children().Append(plusBtn);
    btns.Children().Append(cancelBtn);
    host.Children().Append(btns);
}

void ActivityContentPresenter::PopulateNotificationInteractive(
    const StackPanel& host,
    const aura::core::NotificationPayload& notif,
    const aura::core::DesignTokens& tokens,
    bool interactive) {
    TextBlock appHeader;
    appHeader.Text(winrt::to_hstring(notif.appDisplayName));
    appHeader.FontSize(11.0);
    appHeader.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.accentPrimary));

    TextBlock title;
    title.Text(winrt::to_hstring(notif.title));
    title.FontSize(13.5);
    title.MaxLines(1);
    title.TextTrimming(TextTrimming::CharacterEllipsis);
    title.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.textPrimary));

    TextBlock body;
    body.Text(winrt::to_hstring(notif.bodyPreview));
    body.FontSize(12.0);
    body.MaxLines(2);
    body.TextWrapping(TextWrapping::Wrap);
    body.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.textSecondary));

    host.Children().Append(appHeader);
    host.Children().Append(title);
    host.Children().Append(body);

    if (interactive && orchestrator_) {
        auto dismissBtn = CreateActionButton(L"Dismiss", tokens);
        dismissBtn.Click([orch = orchestrator_, nid = notif.windowsNotificationId](const auto&, const auto&) {
            orch->DispatchAction({
                .providerId = "windows.notifications.listener",
                .kind = aura::core::ActivityActionKind::NotificationDismiss,
                .numericArgument = static_cast<double>(nid)});
        });
        host.Children().Append(dismissBtn);
    }
}

void ActivityContentPresenter::PopulateQuickIdleLauncher(
    const StackPanel& host,
    const aura::core::DesignTokens& tokens) {
    TextBlock greeting;
    greeting.Text(L"AURA — Quick Timer & Controls");
    greeting.FontSize(13.0);
    greeting.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.textPrimary));
    host.Children().Append(greeting);

    StackPanel row;
    row.Orientation(Orientation::Horizontal);
    row.Spacing(8.0);

    auto startTimerBtn = [&](const wchar_t* label, int minutes, const char* timerName) {
        auto b = CreateActionButton(label, tokens);
        b.Click([ts = timerService_, minutes, timerName](const auto&, const auto&) {
            if (ts) {
                ts->StartTimer(std::chrono::minutes{minutes}, timerName);
            }
        });
        return b;
    };

    row.Children().Append(startTimerBtn(L"⏱ 5m", 5, "5m Timer"));
    row.Children().Append(startTimerBtn(L"⏱ 15m", 15, "15m Timer"));
    row.Children().Append(startTimerBtn(L"⏱ 25m Focus", 25, "Focus Session"));

    if (onOpenSettingsRequested_) {
        auto cfgBtn = CreateActionButton(L"⚙ Settings", tokens, true);
        cfgBtn.Click([cb = onOpenSettingsRequested_](const auto&, const auto&) { cb(); });
        row.Children().Append(cfgBtn);
    }

    host.Children().Append(row);
}
#endif

} // namespace aura::ui
