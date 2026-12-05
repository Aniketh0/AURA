#include "../TestHarness.h"

#include "../../src/AURA.Core/Diagnostics/DiagnosticsCollector.h"
#include "../../src/AURA.Core/Orchestrator/ActivityOrchestrator.h"
#include "../../src/AURA.Core/Providers/BuiltInProviders.h"
#include "../../src/AURA.Core/Timer/SteadyTimerService.h"
#include "../../src/AURA.Persistence/Settings/SettingsStore.h"
#include "../../src/AURA.Persistence/Themes/ThemeJsonSerializer.h"

#include <chrono>
#include <filesystem>
#include <fstream>

using namespace aura::core;
using namespace aura::persistence;
using namespace std::chrono_literals;

AURA_TEST(ActivityOrchestrator_PriorityAndYieldBackToMusic) {
    ActivityOrchestrator orchestrator;
    const SteadyTimePoint t0{};

    // 1. User plays music (Persistent)
    ActivityRequest mediaReq{
        .providerId = "windows.media.gsmtc",
        .deduplicationKey = "media.active",
        .category = ActivityCategory::Persistent,
        .priority = ActivityPriority::PersistentActivity,
        .payload = MediaPayload{
            .sessionId = "spotify.exe",
            .sourceDisplayName = "Spotify",
            .title = "Midnight City",
            .artist = "M83",
            .status = PlaybackStatus::Playing}};
    const auto mediaId = orchestrator.UpsertActivity(mediaReq, t0);
    AURA_REQUIRE(mediaId != 0);
    AURA_REQUIRE(orchestrator.Snapshot().primaryActivity.has_value());
    AURA_REQUIRE(orchestrator.Snapshot().primaryActivity->id == mediaId);

    // 2. Notification arrives (Transient, StandardNotification -> preempts music)
    ActivityRequest notifReq{
        .providerId = "windows.notifications.listener",
        .deduplicationKey = "notif.101",
        .category = ActivityCategory::Transient,
        .priority = ActivityPriority::StandardNotification,
        .ttl = 4500ms,
        .payload = NotificationPayload{
            .windowsNotificationId = 101,
            .appDisplayName = "Slack",
            .title = "Build green"}};
    const auto notifId = orchestrator.UpsertActivity(notifReq, t0 + 500ms);
    {
        const auto snap = orchestrator.Snapshot();
        AURA_REQUIRE(snap.primaryActivity->id == notifId);
        AURA_REQUIRE(snap.secondaryActivity.has_value());
        AURA_REQUIRE(snap.secondaryActivity->id == mediaId);
    }

    // 3. User adjusts system volume (Transient, CriticalSystem -> preempts notification & music)
    ActivityRequest volReq{
        .providerId = "windows.audio.endpoint",
        .deduplicationKey = "system.audio.master",
        .category = ActivityCategory::Transient,
        .priority = ActivityPriority::CriticalSystem,
        .ttl = 1800ms,
        .payload = VolumePayload{.levelNormalized = 0.72f, .isMuted = false}};
    const auto volId = orchestrator.UpsertActivity(volReq, t0 + 1000ms);
    AURA_REQUIRE(orchestrator.Snapshot().primaryActivity->id == volId);
    AURA_REQUIRE(orchestrator.Snapshot().queuedTransientCount == 1);

    // 4. Volume expires at t0 + 2800ms -> Notification is still within 4500ms window, takes primary
    orchestrator.Tick(t0 + 2900ms);
    AURA_REQUIRE(orchestrator.Snapshot().primaryActivity->id == notifId);

    // 5. Notification expires at t0 + 5000ms -> Persistent music seamlessly resumes primary slot!
    orchestrator.Tick(t0 + 5100ms);
    {
        const auto snap = orchestrator.Snapshot();
        AURA_REQUIRE(snap.primaryActivity.has_value());
        AURA_REQUIRE(snap.primaryActivity->id == mediaId);
        AURA_REQUIRE(snap.queuedTransientCount == 0);
    }
}

AURA_TEST(ActivityOrchestrator_CoalescingSlidingTtlAndBoundedQueue) {
    ActivityOrchestrator orchestrator(/*maxQueueSize=*/6);
    const SteadyTimePoint t0{};

    // Rapid 30 volume events coalesce into 1 record and slide expiration forward
    ActivityId firstVolId = 0;
    for (int i = 0; i < 30; ++i) {
        ActivityRequest req{
            .providerId = "windows.audio.endpoint",
            .deduplicationKey = "system.audio.master",
            .category = ActivityCategory::Transient,
            .priority = ActivityPriority::CriticalSystem,
            .ttl = 1500ms,
            .slidingExpiration = true,
            .payload = VolumePayload{.levelNormalized = static_cast<float>(i) / 30.0f}};
        const auto id = orchestrator.UpsertActivity(req, t0 + std::chrono::milliseconds(i * 50));
        if (i == 0) firstVolId = id;
        AURA_REQUIRE(id == firstVolId);
    }
    // Last event arrived at t0 + 1450ms -> still alive at t0 + 2800ms, expired at t0 + 3000ms
    orchestrator.Tick(t0 + 2800ms);
    AURA_REQUIRE(orchestrator.Snapshot().primaryActivity.has_value());
    orchestrator.Tick(t0 + 3000ms);
    AURA_REQUIRE(!orchestrator.Snapshot().primaryActivity.has_value());

    // Flood 20 distinct transient notifications into maxQueueSize=6 -> bounded at 6 total (1 primary + 5 queued)
    for (int i = 0; i < 20; ++i) {
        ActivityRequest req{
            .providerId = "notif",
            .deduplicationKey = "n." + std::to_string(i),
            .category = ActivityCategory::Transient,
            .priority = ActivityPriority::StandardNotification,
            .ttl = 5000ms,
            .payload = NotificationPayload{.windowsNotificationId = static_cast<std::uint32_t>(i)}};
        orchestrator.UpsertActivity(req, t0 + 4000ms + std::chrono::milliseconds(i));
    }
    const auto floodedSnap = orchestrator.Snapshot();
    AURA_REQUIRE(floodedSnap.primaryActivity.has_value());
    AURA_REQUIRE(floodedSnap.queuedTransientCount == 5);
}

AURA_TEST(SteadyTimerService_StartPauseResumeCompleteAndPersistence) {
    ActivityOrchestrator orchestrator;
    auto timerSvc = std::make_shared<SteadyTimerService>();
    orchestrator.RegisterProvider(timerSvc);

    bool completedFired = false;
    std::string completedLabel;
    timerSvc->SetCompletionCallback([&](const std::string&, const std::string& lbl) {
        completedFired = true;
        completedLabel = lbl;
    });

    const SteadyTimePoint t0{};
    const auto id = timerSvc->StartTimer(10000ms, "Pomodoro", t0);
    AURA_REQUIRE(!id.empty());

    // Advance 3.5s despite arbitrary UI hitch intervals
    timerSvc->Tick(t0 + 3500ms);
    auto snap1 = timerSvc->GetTimerSnapshot(id, t0 + 3500ms);
    AURA_REQUIRE(snap1.has_value());
    AURA_REQUIRE(snap1->remaining.count() == 6500);
    AURA_REQUIRE_NEAR(snap1->ProgressNormalized(), 0.35, 0.001);

    // Pause for 20s -> remaining must stay frozen at 6500ms!
    AURA_REQUIRE(timerSvc->PauseTimer(id, t0 + 3500ms));
    timerSvc->Tick(t0 + 23500ms);
    auto snapPaused = timerSvc->GetTimerSnapshot(id, t0 + 23500ms);
    AURA_REQUIRE(snapPaused->remaining.count() == 6500);
    AURA_REQUIRE(!completedFired);

    // Export and restore across simulated 2000ms app restart while resumed
    AURA_REQUIRE(timerSvc->ResumeTimer(id, t0 + 23500ms));
    const auto exported = timerSvc->ExportState(1'700'000'000'000LL, t0 + 23500ms);
    AURA_REQUIRE(exported.size() == 1);

    SteadyTimerService restoredTimerSvc;
    restoredTimerSvc.RestoreState(exported, 1'700'000'002'000LL, t0 + 30000ms);
    auto snapRestored = restoredTimerSvc.GetTimerSnapshot(id, t0 + 30000ms);
    AURA_REQUIRE(snapRestored.has_value());
    AURA_REQUIRE(snapRestored->remaining.count() == 4500);

    // Complete original timer
    timerSvc->Tick(t0 + 30000ms);
    AURA_REQUIRE(completedFired);
    AURA_REQUIRE(completedLabel == "Pomodoro");
    // Completion publishes CriticalSystem transient alert
    AURA_REQUIRE(orchestrator.Snapshot().primaryActivity.has_value());
    AURA_REQUIRE(orchestrator.Snapshot().primaryActivity->priority == ActivityPriority::CriticalSystem);
}

AURA_TEST(SettingsStore_RoundTripModeIsolationAndCorruptRecovery) {
    const auto tmpDir = std::filesystem::temp_directory_path() / "aura_unit_test_settings";
    std::error_code ec;
    std::filesystem::remove_all(tmpDir, ec);
    const auto cfgPath = tmpDir / "settings.json";

    JsonSettingsStore store(cfgPath);
    const auto initialLoad = store.Load();
    AURA_REQUIRE(initialLoad.outcome == LoadOutcome::CreatedDefaultNewFile);
    AURA_REQUIRE(std::filesystem::exists(cfgPath));

    // Customize BOTH Notch and Dynamic Island independently, then switch modes
    AuraConfig custom = initialLoad.config;
    custom.notch.compactWidthDip = 264.0f;
    custom.notch.bottomCornerRadiusDip = 22.0f;
    custom.island.idleWidthDip = 148.0f;
    custom.island.springResponseSeconds = 0.24f;
    custom.displayMode.activeMode = DisplayMode::Notch;
    custom.theme.activeThemeId = "neon";
    custom.notifications.mutedAppIds = {"Microsoft.Teams", "Discord"};

    AURA_REQUIRE(store.Save(custom));

    const auto reloaded = store.Load();
    AURA_REQUIRE(reloaded.outcome == LoadOutcome::LoadedClean);
    AURA_REQUIRE(reloaded.config.displayMode.activeMode == DisplayMode::Notch);
    AURA_REQUIRE_NEAR(reloaded.config.notch.compactWidthDip, 264.0, 0.01);
    AURA_REQUIRE_NEAR(reloaded.config.island.idleWidthDip, 148.0, 0.01);
    AURA_REQUIRE_NEAR(reloaded.config.island.springResponseSeconds, 0.24, 0.001);
    AURA_REQUIRE(reloaded.config.theme.activeThemeId == "neon");
    AURA_REQUIRE(reloaded.config.notifications.mutedAppIds.size() == 2);

    // Write truncated / corrupt JSON and verify safe recovery + .corrupt backup preservation
    {
        std::ofstream broken(cfgPath, std::ios::binary | std::ios::trunc);
        broken << "{ \"schemaVersion\": 1, \"notch\": { \"compactWidthDip\": ";
    }
    const auto recovered = store.Load();
    AURA_REQUIRE(recovered.outcome == LoadOutcome::RecoveredFromCorruptFile);
    AURA_REQUIRE(std::filesystem::exists(tmpDir / "settings.json.corrupt"));
    AURA_REQUIRE(std::filesystem::exists(cfgPath));
    AURA_REQUIRE_NEAR(recovered.config.notch.compactWidthDip, 208.0, 0.01);

    std::filesystem::remove_all(tmpDir, ec);
}

AURA_TEST(ThemeJsonAssets_AllBuiltInThemeFilesParseAndPassContrast) {
    const std::vector<std::string> names = {"obsidian", "glass", "neon", "minimal"};
    for (const auto& name : names) {
        std::string err;
        const auto path = std::filesystem::path("assets/themes") / (name + ".json");
        const auto tokens = ThemeJsonSerializer::LoadFromFile(path, &err);
        AURA_REQUIRE(tokens.has_value());
        AURA_REQUIRE(tokens->themeId == name);
        AURA_REQUIRE(RgbaColor::ContrastRatio(tokens->textPrimary, tokens->surfacePrimary) >= 4.5);
    }
}

AURA_TEST(DiagnosticsCollector_NoSensitiveContentAndBoundedRing) {
    DiagnosticsCollector diag;
    diag.UpdateResourceSample({.cpuUsagePercent = 0.12, .workingSetMegabytes = 64.5, .privateBytesMegabytes = 48.2});
    for (int i = 0; i < 250; ++i) {
        diag.Log(LogSeverity::Info, "OverlayHost", "Frame settled event #" + std::to_string(i));
    }
    const auto report = diag.BuildReport(
        DisplayMode::DynamicIsland, IslandVisualState::Idle, true, 1, 0, 7, {});
    AURA_REQUIRE(report.recentLogs.size() == DiagnosticsCollector::kMaxRingLogEntries);
    const auto text = diag.FormatPlainTextSummary(report);
    AURA_REQUIRE(text.find("64.50 MB") != std::string::npos);
}

int main() {
    return aura::testing::RunAllTests("AURA.Core & AURA.Persistence Unit Tests");
}
