#include "SettingsWindowController.h"
#include "../Themes/WinUiBrushPalette.h"

#ifdef _WIN32
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#endif

namespace aura::ui {

SettingsWindowController::SettingsWindowController(SettingsDependencies deps)
    : deps_(std::move(deps)) {}

void SettingsWindowController::ShowOrActivate() {
#ifdef _WIN32
    if (!window_) {
        BuildShell();
    }
    window_.Activate();
#endif
}

void SettingsWindowController::CloseIfOpen() noexcept {
#ifdef _WIN32
    if (window_) {
        try { window_.Close(); } catch (...) {}
        window_ = nullptr;
    }
#endif
}

#ifdef _WIN32
namespace {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

StackPanel CreatePageScaffold(const wchar_t* heading, const wchar_t* subtitle) {
    StackPanel sp;
    sp.Spacing(16.0);
    sp.Padding(ThicknessHelper::FromLengths(28.0, 22.0, 28.0, 32.0));

    TextBlock h;
    h.Text(heading);
    h.FontSize(24.0);
    sp.Children().Append(h);

    TextBlock sub;
    sub.Text(subtitle);
    sub.FontSize(13.0);
    sub.Opacity(0.72);
    sub.TextWrapping(TextWrapping::Wrap);
    sp.Children().Append(sub);

    return sp;
}

Border CreateSettingCard(const UIElement& inner) {
    Border card;
    card.CornerRadius(CornerRadiusHelper::FromUniformRadius(10.0));
    card.Padding(ThicknessHelper::FromLengths(16.0, 14.0, 16.0, 14.0));
    card.Background(WinUiBrushPalette::CreateSolidBrush({24, 27, 36, 235}));
    card.BorderBrush(WinUiBrushPalette::CreateSolidBrush({255, 255, 255, 22}));
    card.BorderThickness(ThicknessHelper::FromUniformLength(1.0));
    card.Child(inner);
    return card;
}

} // namespace

void SettingsWindowController::BuildShell() {
    using namespace winrt::Microsoft::UI::Xaml;
    using namespace winrt::Microsoft::UI::Xaml::Controls;

    window_ = Window();
    window_.Title(L"AURA Settings — Windows Interaction Layer");
    window_.SystemBackdrop(Media::MicaBackdrop());

    window_.Closed([this](const auto&, const auto&) {
        window_ = nullptr;
        pageHost_ = nullptr;
        livePreviewHost_ = nullptr;
    });

    NavigationView nav;
    nav.IsBackButtonVisible(NavigationViewBackButtonVisible::Collapsed);
    nav.IsSettingsVisible(false);
    nav.PaneDisplayMode(NavigationViewPaneDisplayMode::Left);
    nav.OpenPaneLength(236.0);

    auto addNav = [&](const wchar_t* content, const wchar_t* tag) {
        NavigationViewItem item;
        item.Content(winrt::box_value(winrt::hstring(content)));
        item.Tag(winrt::box_value(winrt::hstring(tag)));
        nav.MenuItems().Append(item);
    };

    // All 12 required Settings sections
    addNav(L"General", L"general");
    addNav(L"Display Mode", L"display_mode");
    addNav(L"Appearance", L"appearance");
    addNav(L"Animation", L"animation");
    addNav(L"Activities", L"activities");
    addNav(L"Media", L"media");
    addNav(L"Notifications", L"notifications");
    addNav(L"Position & Displays", L"displays");
    addNav(L"Permissions", L"permissions");
    addNav(L"Startup", L"startup");
    addNav(L"Diagnostics", L"diagnostics");
    addNav(L"About", L"about");

    Grid rightPane;
    RowDefinition rPreview; rPreview.Height(GridLengthHelper::Auto());
    RowDefinition rContent; rContent.Height(GridLengthHelper::FromValueAndType(1.0, GridUnitType::Star));
    rightPane.RowDefinitions().Append(rPreview);
    rightPane.RowDefinitions().Append(rContent);

    livePreviewHost_ = Border();
    livePreviewHost_.Margin(ThicknessHelper::FromLengths(28.0, 18.0, 28.0, 0.0));

    ScrollViewer scroller;
    pageHost_ = ContentControl();
    pageHost_.HorizontalContentAlignment(HorizontalAlignment::Stretch);
    scroller.Content(pageHost_);

    Grid::SetRow(livePreviewHost_, 0);
    Grid::SetRow(scroller, 1);
    rightPane.Children().Append(livePreviewHost_);
    rightPane.Children().Append(scroller);

    nav.Content(rightPane);
    nav.SelectionChanged([this](const NavigationView&, const NavigationViewSelectionChangedEventArgs& args) {
        if (auto item = args.SelectedItem().try_as<NavigationViewItem>()) {
            const auto tag = winrt::unbox_value_or<winrt::hstring>(item.Tag(), L"general");
            NavigateToSection(winrt::to_string(tag));
        }
    });

    if (nav.MenuItems().Size() > 0) {
        nav.SelectedItem(nav.MenuItems().GetAt(0));
    }

    window_.Content(nav);
    NavigateToSection("general");
}

void SettingsWindowController::CommitConfigChange(const aura::core::AuraConfig& updated) {
    aura::core::AuraConfig clean = updated;
    clean.ValidateAndClamp();

    if (deps_.modeManager) {
        deps_.modeManager->ApplyConfiguration(clean);
    }
    if (deps_.settingsStore) {
        deps_.settingsStore->Save(clean);
    }
    if (deps_.onConfigApplied) {
        deps_.onConfigApplied(clean);
    }
    RefreshLivePreviewBanner();
}

void SettingsWindowController::RefreshLivePreviewBanner() {
    if (!livePreviewHost_ || !deps_.modeManager) return;
    if (activeSectionTag_ == "display_mode" ||
        activeSectionTag_ == "appearance" ||
        activeSectionTag_ == "animation") {
        livePreviewHost_.Visibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
        livePreviewHost_.Child(BuildLivePreviewCard(deps_.modeManager->CurrentConfiguration()));
    } else {
        livePreviewHost_.Visibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
    }
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildLivePreviewCard(
    const aura::core::AuraConfig& cfg) {
    using namespace winrt::Microsoft::UI::Xaml;
    using namespace winrt::Microsoft::UI::Xaml::Controls;

    const auto tokens = deps_.themeEngine
        ? deps_.themeEngine->Resolve(cfg.theme, true)
        : aura::core::ThemeEngine::CreateObsidianPreset();

    Grid stage;
    stage.Height(112.0);
    stage.CornerRadius(CornerRadiusHelper::FromUniformRadius(12.0));
    stage.Background(WinUiBrushPalette::CreateSolidBrush({16, 20, 32, 255}));
    stage.BorderBrush(WinUiBrushPalette::CreateSolidBrush({255, 255, 255, 30}));
    stage.BorderThickness(ThicknessHelper::FromUniformLength(1.0));

    TextBlock badge;
    badge.Text(L"LIVE MODE PREVIEW");
    badge.FontSize(10.5);
    badge.Opacity(0.55);
    badge.Margin(ThicknessHelper::FromLengths(14.0, 10.0, 0.0, 0.0));
    stage.Children().Append(badge);

    Border simSurface;
    simSurface.HorizontalAlignment(HorizontalAlignment::Center);
    simSurface.VerticalAlignment(VerticalAlignment::Top);
    simSurface.Background(WinUiBrushPalette::CreateSurfaceBackgroundBrush(tokens));
    simSurface.BorderBrush(WinUiBrushPalette::CreateSurfaceBorderBrush(tokens));

    if (cfg.displayMode.activeMode == aura::core::DisplayMode::Notch) {
        simSurface.Width(cfg.notch.compactWidthDip);
        simSurface.Height(cfg.notch.compactHeightDip);
        simSurface.Margin(ThicknessHelper::FromLengths(0.0, 0.0, 0.0, 0.0));
        const double br = cfg.notch.bottomCornerRadiusDip;
        simSurface.CornerRadius(CornerRadius{0.0, 0.0, br, br});
        simSurface.BorderThickness(Thickness{tokens.borderThicknessDip, 0.0, tokens.borderThicknessDip, tokens.borderThicknessDip});
    } else {
        simSurface.Width(cfg.island.compactWidthDip);
        simSurface.Height(cfg.island.compactHeightDip);
        simSurface.Margin(ThicknessHelper::FromLengths(0.0, cfg.island.topOffsetDip, 0.0, 0.0));
        const double r = (cfg.island.cornerRadiusOverrideDip >= 0.0f)
            ? cfg.island.cornerRadiusOverrideDip
            : (cfg.island.compactHeightDip * 0.5);
        simSurface.CornerRadius(CornerRadiusHelper::FromUniformRadius(r));
        simSurface.BorderThickness(ThicknessHelper::FromUniformLength(tokens.borderThicknessDip));
    }

    TextBlock sampleTxt;
    sampleTxt.Text(winrt::to_hstring("♫  AURA · " + tokens.displayName));
    sampleTxt.FontSize(12.0);
    sampleTxt.HorizontalAlignment(HorizontalAlignment::Center);
    sampleTxt.VerticalAlignment(VerticalAlignment::Center);
    sampleTxt.Foreground(WinUiBrushPalette::CreateSolidBrush(tokens.textPrimary));
    simSurface.Child(sampleTxt);

    stage.Children().Append(simSurface);
    return stage;
}

void SettingsWindowController::NavigateToSection(const std::string& tag) {
    activeSectionTag_ = tag;
    RefreshLivePreviewBanner();
    if (!pageHost_) return;

    if (tag == "display_mode") pageHost_.Content(BuildDisplayModePage());
    else if (tag == "appearance") pageHost_.Content(BuildAppearancePage());
    else if (tag == "animation") pageHost_.Content(BuildAnimationPage());
    else if (tag == "activities") pageHost_.Content(BuildActivitiesPage());
    else if (tag == "media") pageHost_.Content(BuildMediaPage());
    else if (tag == "notifications") pageHost_.Content(BuildNotificationsPage());
    else if (tag == "displays") pageHost_.Content(BuildPositionAndDisplaysPage());
    else if (tag == "permissions") pageHost_.Content(BuildPermissionsPage());
    else if (tag == "startup") pageHost_.Content(BuildStartupPage());
    else if (tag == "diagnostics") pageHost_.Content(BuildDiagnosticsPage());
    else if (tag == "about") pageHost_.Content(BuildAboutPage());
    else pageHost_.Content(BuildGeneralPage());
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildGeneralPage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"General",
        L"Configure everyday interaction behavior, hover previews, click-outside dismissal, and emergency exit.");
    const auto cfg = deps_.modeManager->CurrentConfiguration();

    ToggleSwitch hoverToggle;
    hoverToggle.Header(winrt::box_value(L"Expand preview when hovering with mouse/touchpad"));
    hoverToggle.IsOn(cfg.general.hoverToExpand);
    hoverToggle.Toggled([this, hoverToggle](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.general.hoverToExpand = hoverToggle.IsOn();
        CommitConfigChange(c);
    });
    page.Children().Append(CreateSettingCard(hoverToggle));

    ToggleSwitch dismissToggle;
    dismissToggle.Header(winrt::box_value(L"Dismiss expanded interactive panel when clicking outside"));
    dismissToggle.IsOn(cfg.general.clickOutsideToDismiss);
    dismissToggle.Toggled([this, dismissToggle](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.general.clickOutsideToDismiss = dismissToggle.IsOn();
        CommitConfigChange(c);
    });
    page.Children().Append(CreateSettingCard(dismissToggle));

    ToggleSwitch dragToggle;
    dragToggle.Header(winrt::box_value(L"Enable horizontal drag repositioning mode"));
    dragToggle.IsOn(cfg.general.allowDragReposition);
    dragToggle.Toggled([this, dragToggle](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.general.allowDragReposition = dragToggle.IsOn();
        CommitConfigChange(c);
    });
    page.Children().Append(CreateSettingCard(dragToggle));

    TextBlock emergencyNote;
    emergencyNote.Text(L"Emergency Exit Shortcut: Ctrl + Alt + Shift + F12 (terminates AURA cleanly at any time without modifying Explorer or taskbar settings).");
    emergencyNote.TextWrapping(winrt::Microsoft::UI::Xaml::TextWrapping::Wrap);
    page.Children().Append(CreateSettingCard(emergencyNote));

    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildDisplayModePage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"Display Mode",
        L"Switch instantaneously between Dynamic Island Mode and Notch Mode. Each mode preserves its own dimensions and behavior.");
    const auto cfg = deps_.modeManager->CurrentConfiguration();

    StackPanel modeRow;
    modeRow.Orientation(Orientation::Horizontal);
    modeRow.Spacing(12.0);

    Button islandBtn;
    islandBtn.Content(winrt::box_value(L"Dynamic Island Mode (Floating Capsule)"));
    islandBtn.Click([this](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.displayMode.activeMode = aura::core::DisplayMode::DynamicIsland;
        CommitConfigChange(c);
        NavigateToSection("display_mode");
    });

    Button notchBtn;
    notchBtn.Content(winrt::box_value(L"Notch Mode (Top-Bezel Anchored)"));
    notchBtn.Click([this](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.displayMode.activeMode = aura::core::DisplayMode::Notch;
        CommitConfigChange(c);
        NavigateToSection("display_mode");
    });

    modeRow.Children().Append(islandBtn);
    modeRow.Children().Append(notchBtn);
    page.Children().Append(CreateSettingCard(modeRow));

    if (cfg.displayMode.activeMode == aura::core::DisplayMode::Notch) {
        StackPanel notchDims;
        notchDims.Spacing(10.0);

        Slider wSlider;
        wSlider.Header(winrt::box_value(L"Notch Compact Width (DIP)"));
        wSlider.Minimum(120.0); wSlider.Maximum(420.0); wSlider.Value(cfg.notch.compactWidthDip);
        wSlider.ValueChanged([this](const auto&, const Primitives::RangeBaseValueChangedEventArgs& e) {
            auto c = deps_.modeManager->CurrentConfiguration();
            c.notch.compactWidthDip = static_cast<float>(e.NewValue());
            CommitConfigChange(c);
        });

        Slider hSlider;
        hSlider.Header(winrt::box_value(L"Notch Depth / Height (DIP)"));
        hSlider.Minimum(22.0); hSlider.Maximum(64.0); hSlider.Value(cfg.notch.compactHeightDip);
        hSlider.ValueChanged([this](const auto&, const Primitives::RangeBaseValueChangedEventArgs& e) {
            auto c = deps_.modeManager->CurrentConfiguration();
            c.notch.compactHeightDip = static_cast<float>(e.NewValue());
            CommitConfigChange(c);
        });

        Slider rSlider;
        rSlider.Header(winrt::box_value(L"Notch Bottom Corner Radius (DIP)"));
        rSlider.Minimum(0.0); rSlider.Maximum(32.0); rSlider.Value(cfg.notch.bottomCornerRadiusDip);
        rSlider.ValueChanged([this](const auto&, const Primitives::RangeBaseValueChangedEventArgs& e) {
            auto c = deps_.modeManager->CurrentConfiguration();
            c.notch.bottomCornerRadiusDip = static_cast<float>(e.NewValue());
            CommitConfigChange(c);
        });

        notchDims.Children().Append(wSlider);
        notchDims.Children().Append(hSlider);
        notchDims.Children().Append(rSlider);
        page.Children().Append(CreateSettingCard(notchDims));
    } else {
        StackPanel islDims;
        islDims.Spacing(10.0);

        Slider wSlider;
        wSlider.Header(winrt::box_value(L"Dynamic Island Idle Width (DIP)"));
        wSlider.Minimum(80.0); wSlider.Maximum(260.0); wSlider.Value(cfg.island.idleWidthDip);
        wSlider.ValueChanged([this](const auto&, const Primitives::RangeBaseValueChangedEventArgs& e) {
            auto c = deps_.modeManager->CurrentConfiguration();
            c.island.idleWidthDip = static_cast<float>(e.NewValue());
            CommitConfigChange(c);
        });

        Slider topSlider;
        topSlider.Header(winrt::box_value(L"Floating Top Offset from Screen Edge (DIP)"));
        topSlider.Minimum(4.0); topSlider.Maximum(48.0); topSlider.Value(cfg.island.topOffsetDip);
        topSlider.ValueChanged([this](const auto&, const Primitives::RangeBaseValueChangedEventArgs& e) {
            auto c = deps_.modeManager->CurrentConfiguration();
            c.island.topOffsetDip = static_cast<float>(e.NewValue());
            CommitConfigChange(c);
        });

        islDims.Children().Append(wSlider);
        islDims.Children().Append(topSlider);
        page.Children().Append(CreateSettingCard(islDims));
    }

    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildAppearancePage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"Appearance & Themes",
        L"Select from Obsidian, Glass, Neon, or Minimal presets and fine-tune opacity, blur, and border elevation.");
    const auto cfg = deps_.modeManager->CurrentConfiguration();

    StackPanel themeBtns;
    themeBtns.Orientation(Orientation::Horizontal);
    themeBtns.Spacing(10.0);

    for (const auto& preset : deps_.themeEngine->ListThemes()) {
        Button b;
        b.Content(winrt::box_value(winrt::to_hstring(preset.displayName)));
        b.Click([this, id = preset.themeId](const auto&, const auto&) {
            auto c = deps_.modeManager->CurrentConfiguration();
            c.theme.activeThemeId = id;
            CommitConfigChange(c);
        });
        themeBtns.Children().Append(b);
    }
    page.Children().Append(CreateSettingCard(themeBtns));

    Slider opSlider;
    opSlider.Header(winrt::box_value(L"Surface Opacity Multiplier"));
    opSlider.Minimum(0.40); opSlider.Maximum(1.0); opSlider.StepFrequency(0.02);
    opSlider.Value(cfg.theme.overrides.opacityMultiplier);
    opSlider.ValueChanged([this](const auto&, const Primitives::RangeBaseValueChangedEventArgs& e) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.theme.overrides.opacityMultiplier = static_cast<float>(e.NewValue());
        CommitConfigChange(c);
    });
    page.Children().Append(CreateSettingCard(opSlider));

    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildAnimationPage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"Animation & Physics",
        L"Customize spring response, damping ratio, global speed, and reduced-motion accessibility.");
    const auto cfg = deps_.modeManager->CurrentConfiguration();

    StackPanel animBox;
    animBox.Spacing(12.0);

    Slider respSlider;
    respSlider.Header(winrt::box_value(L"Spring Response Time (Seconds — Lower is Snappier)"));
    respSlider.Minimum(0.12); respSlider.Maximum(0.75); respSlider.StepFrequency(0.02);
    respSlider.Value(cfg.island.springResponseSeconds);
    respSlider.ValueChanged([this](const auto&, const Primitives::RangeBaseValueChangedEventArgs& e) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.island.springResponseSeconds = static_cast<float>(e.NewValue());
        CommitConfigChange(c);
    });

    Slider dampSlider;
    dampSlider.Header(winrt::box_value(L"Spring Damping Ratio (0.6 = Bouncy, 1.0 = Critically Damped)"));
    dampSlider.Minimum(0.50); dampSlider.Maximum(1.10); dampSlider.StepFrequency(0.02);
    dampSlider.Value(cfg.island.springDampingRatio);
    dampSlider.ValueChanged([this](const auto&, const Primitives::RangeBaseValueChangedEventArgs& e) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.island.springDampingRatio = static_cast<float>(e.NewValue());
        CommitConfigChange(c);
    });

    ToggleSwitch reducedToggle;
    reducedToggle.Header(winrt::box_value(L"Force Reduced Motion (Instant Transitions)"));
    reducedToggle.IsOn(cfg.animation.forceReducedMotion);
    reducedToggle.Toggled([this, reducedToggle](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.animation.forceReducedMotion = reducedToggle.IsOn();
        CommitConfigChange(c);
    });

    animBox.Children().Append(respSlider);
    animBox.Children().Append(dampSlider);
    animBox.Children().Append(reducedToggle);
    page.Children().Append(CreateSettingCard(animBox));
    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildActivitiesPage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"Live Activities",
        L"Control which live activities appear in AURA and how transient overlays yield back to persistent activities.");
    const auto cfg = deps_.modeManager->CurrentConfiguration();

    StackPanel list;
    list.Spacing(10.0);

    ToggleSwitch volSwitch;
    volSwitch.Header(winrt::box_value(L"System Master Volume & Mute Feedback"));
    volSwitch.IsOn(cfg.activities.enableVolume);
    volSwitch.Toggled([this, volSwitch](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.activities.enableVolume = volSwitch.IsOn();
        CommitConfigChange(c);
    });

    ToggleSwitch timerSwitch;
    timerSwitch.Header(winrt::box_value(L"Internal Focus & Countdown Timers"));
    timerSwitch.IsOn(cfg.activities.enableTimer);
    timerSwitch.Toggled([this, timerSwitch](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.activities.enableTimer = timerSwitch.IsOn();
        CommitConfigChange(c);
    });

    list.Children().Append(volSwitch);
    list.Children().Append(timerSwitch);
    page.Children().Append(CreateSettingCard(list));
    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildMediaPage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"Media Integration",
        L"Integrates natively with Windows Global System Media Transport Controls (GSMTC) for Spotify, browsers, VLC, and Windows Media Player.");
    const auto cfg = deps_.modeManager->CurrentConfiguration();

    ToggleSwitch mediaSwitch;
    mediaSwitch.Header(winrt::box_value(L"Enable Windows Media Session Integration"));
    mediaSwitch.IsOn(cfg.activities.enableMedia);
    mediaSwitch.Toggled([this, mediaSwitch](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.activities.enableMedia = mediaSwitch.IsOn();
        CommitConfigChange(c);
    });
    page.Children().Append(CreateSettingCard(mediaSwitch));
    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildNotificationsPage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"Notifications",
        L"Configure toast notification previews and privacy masking. Notification access is strictly opt-in and local.");
    const auto cfg = deps_.modeManager->CurrentConfiguration();

    StackPanel box;
    box.Spacing(12.0);

    ToggleSwitch enableNotif;
    enableNotif.Header(winrt::box_value(L"Show incoming Windows Toast Notifications in AURA"));
    enableNotif.IsOn(cfg.notifications.listenerEnabled);
    enableNotif.Toggled([this, enableNotif](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.notifications.listenerEnabled = enableNotif.IsOn();
        CommitConfigChange(c);
    });

    ToggleSwitch bodyPreview;
    bodyPreview.Header(winrt::box_value(L"Show message body preview (turn off to hide private message contents)"));
    bodyPreview.IsOn(cfg.notifications.showBodyPreview);
    bodyPreview.Toggled([this, bodyPreview](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        c.notifications.showBodyPreview = bodyPreview.IsOn();
        CommitConfigChange(c);
    });

    box.Children().Append(enableNotif);
    box.Children().Append(bodyPreview);
    page.Children().Append(CreateSettingCard(box));
    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildPositionAndDisplaysPage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"Position & Displays",
        L"Select the target monitor and configure how AURA behaves during fullscreen applications, videos, and games.");
    const auto cfg = deps_.modeManager->CurrentConfiguration();

    if (deps_.displayService) {
        StackPanel monList;
        monList.Spacing(8.0);
        TextBlock lbl;
        lbl.Text(L"Target Display:");
        monList.Children().Append(lbl);

        for (const auto& mon : deps_.displayService->EnumerateMonitors()) {
            Button pickBtn;
            pickBtn.Content(winrt::box_value(winrt::to_hstring(mon.friendlyName + "  [" + mon.monitorId + "]")));
            pickBtn.Click([this, id = mon.monitorId](const auto&, const auto&) {
                auto c = deps_.modeManager->CurrentConfiguration();
                c.display.preferredMonitorId = id;
                CommitConfigChange(c);
            });
            monList.Children().Append(pickBtn);
        }
        page.Children().Append(CreateSettingCard(monList));
    }

    ComboBox fsCombo;
    fsCombo.Header(winrt::box_value(L"Fullscreen Suppression Policy (Maximized windows never hide AURA)"));
    fsCombo.Items().Append(winrt::box_value(L"Hide in Fullscreen Apps, Videos & Games"));
    fsCombo.Items().Append(winrt::box_value(L"Hide Only in Fullscreen Games & Presentations"));
    fsCombo.Items().Append(winrt::box_value(L"Always Show"));
    fsCombo.SelectedIndex(
        cfg.display.fullscreenPolicy == aura::core::FullscreenBehaviorPolicy::AlwaysShow ? 2 :
        (cfg.display.fullscreenPolicy == aura::core::FullscreenBehaviorPolicy::HideInGamesAndPresentations ? 1 : 0));
    fsCombo.SelectionChanged([this, fsCombo](const auto&, const auto&) {
        auto c = deps_.modeManager->CurrentConfiguration();
        const int idx = fsCombo.SelectedIndex();
        c.display.fullscreenPolicy = (idx == 2)
            ? aura::core::FullscreenBehaviorPolicy::AlwaysShow
            : ((idx == 1) ? aura::core::FullscreenBehaviorPolicy::HideInGamesAndPresentations
                          : aura::core::FullscreenBehaviorPolicy::HideInFullscreenApps);
        CommitConfigChange(c);
    });
    page.Children().Append(CreateSettingCard(fsCombo));
    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildPermissionsPage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"Permissions",
        L"Review Windows capability permissions. AURA never bypasses OS consent dialogs.");

    StackPanel pBox;
    pBox.Spacing(10.0);

    std::wstring statusStr = L"Status: Unknown";
    if (deps_.notificationService) {
        switch (deps_.notificationService->QueryAccessState()) {
            case aura::core::NotificationAccessState::Allowed:
                statusStr = L"Notification Listener Permission: Allowed";
                break;
            case aura::core::NotificationAccessState::Denied:
                statusStr = L"Notification Listener Permission: Denied (Re-enable in Windows Settings -> Privacy & security -> Notifications)";
                break;
            case aura::core::NotificationAccessState::UnpackagedUnavailable:
                statusStr = L"Notification Listener Permission: Unavailable in unpackaged build (Install signed MSIX package to enable)";
                break;
            default:
                statusStr = L"Notification Listener Permission: Not yet requested";
                break;
        }
    }

    TextBlock stText;
    stText.Text(statusStr);
    stText.TextWrapping(winrt::Microsoft::UI::Xaml::TextWrapping::Wrap);
    pBox.Children().Append(stText);

    Button reqBtn;
    reqBtn.Content(winrt::box_value(L"Request Notification Access Permission"));
    reqBtn.Click([this](const auto&, const auto&) {
        if (deps_.notificationService) {
            (void)deps_.notificationService->RequestAccess();
            NavigateToSection("permissions");
        }
    });
    pBox.Children().Append(reqBtn);

    page.Children().Append(CreateSettingCard(pBox));
    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildStartupPage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"Startup",
        L"Launch AURA automatically when you sign in to Windows using the official MSIX StartupTask API.");

    StackPanel box;
    box.Spacing(10.0);

    const auto state = deps_.startupService
        ? deps_.startupService->QueryState()
        : aura::core::StartupRegistrationState::UnavailableUnpackaged;

    ToggleSwitch startupSwitch;
    startupSwitch.Header(winrt::box_value(L"Start AURA automatically at Windows sign-in"));
    startupSwitch.IsOn(state == aura::core::StartupRegistrationState::Enabled ||
                       state == aura::core::StartupRegistrationState::EnabledByPolicy);
    startupSwitch.IsEnabled(state == aura::core::StartupRegistrationState::Enabled ||
                            state == aura::core::StartupRegistrationState::Disabled);
    startupSwitch.Toggled([this, startupSwitch](const auto&, const auto&) {
        if (deps_.startupService) {
            (void)deps_.startupService->SetEnabled(startupSwitch.IsOn());
            NavigateToSection("startup");
        }
    });
    box.Children().Append(startupSwitch);

    if (state == aura::core::StartupRegistrationState::DisabledByUserInTaskManager) {
        TextBlock hint;
        hint.Text(L"Startup was disabled in Windows Task Manager -> Startup apps. Re-enable AURA in Windows Settings -> Apps -> Startup.");
        hint.TextWrapping(winrt::Microsoft::UI::Xaml::TextWrapping::Wrap);
        box.Children().Append(hint);
    } else if (state == aura::core::StartupRegistrationState::UnavailableUnpackaged) {
        TextBlock hint;
        hint.Text(L"Running unpackaged development build: install the MSIX package to register clean Windows StartupTask launch.");
        hint.TextWrapping(winrt::Microsoft::UI::Xaml::TextWrapping::Wrap);
        box.Children().Append(hint);
    }

    page.Children().Append(CreateSettingCard(box));
    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildDiagnosticsPage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"Diagnostics",
        L"Real-time operational health, memory working set, CPU usage, and provider status (strictly free of personal notification/media text).");

    std::string summary = "Diagnostics collector unavailable.";
    if (deps_.diagnostics && deps_.modeManager && deps_.orchestrator) {
        const auto frame = deps_.modeManager->CurrentFrame();
        const auto snap = deps_.orchestrator->Snapshot();
        const auto report = deps_.diagnostics->BuildReport(
            frame.mode,
            frame.visualState,
            frame.animatedFrame.settled,
            snap.activePersistentPool.size(),
            snap.queuedTransientCount,
            snap.revision,
            deps_.orchestrator->ProviderHealth());
        summary = deps_.diagnostics->FormatPlainTextSummary(report);
    }

    TextBlock mono;
    mono.Text(winrt::to_hstring(summary));
    mono.FontFamily(winrt::Microsoft::UI::Xaml::Media::FontFamily(L"Consolas"));
    mono.FontSize(12.0);
    mono.IsTextSelectionEnabled(true);
    mono.TextWrapping(winrt::Microsoft::UI::Xaml::TextWrapping::Wrap);

    page.Children().Append(CreateSettingCard(mono));
    return page;
}

winrt::Microsoft::UI::Xaml::UIElement SettingsWindowController::BuildAboutPage() {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    auto page = CreatePageScaffold(
        L"About AURA",
        L"AURA v1.0.0 — A New Way to Experience Windows");

    TextBlock info;
    info.Text(
        L"Product Category: Native Windows Desktop Experience Application\n"
        L"Architecture: C++20 · C++/WinRT · WinUI 3 · Windows App SDK 2.6.5 · DirectComposition\n"
        L"License: MIT License (Free and Open Source)\n"
        L"Privacy Guarantee: 100% Local Operation · Zero AI · Zero Telemetry · Non-Invasive Overlay");
    info.TextWrapping(winrt::Microsoft::UI::Xaml::TextWrapping::Wrap);
    page.Children().Append(CreateSettingCard(info));
    return page;
}
#endif

} // namespace aura::ui
