#include "SettingsStore.h"

#include <fstream>
#include <sstream>

namespace aura::persistence {

namespace {

bool ReadBool(const JsonValue* obj, std::string_view key, bool def) noexcept {
    if (!obj) return def;
    if (const auto* v = obj->Find(key)) return v->AsBool(def);
    return def;
}

float ReadFloat(const JsonValue* obj, std::string_view key, float def) noexcept {
    if (!obj) return def;
    if (const auto* v = obj->Find(key)) return v->AsFloat(def);
    return def;
}

std::uint32_t ReadUInt32(const JsonValue* obj, std::string_view key, std::uint32_t def) noexcept {
    if (!obj) return def;
    if (const auto* v = obj->Find(key)) return v->AsUInt32(def);
    return def;
}

std::int64_t ReadInt64(const JsonValue* obj, std::string_view key, std::int64_t def) noexcept {
    if (!obj) return def;
    if (const auto* v = obj->Find(key)) return v->AsInt64(def);
    return def;
}

std::string ReadString(const JsonValue* obj, std::string_view key, std::string def) {
    if (!obj) return def;
    if (const auto* v = obj->Find(key)) return v->AsString(std::move(def));
    return def;
}

} // namespace

JsonSettingsStore::JsonSettingsStore(std::filesystem::path settingsFilePath)
    : filePath_(std::move(settingsFilePath)) {}

JsonValue JsonSettingsStore::SerializeToJson(const aura::core::AuraConfig& config) {
    using namespace aura::core;
    JsonValue::Object root;
    root["schemaVersion"] = config.schemaVersion;

    // 1. GeneralSettings
    JsonValue::Object gen;
    gen["hoverToExpand"] = config.general.hoverToExpand;
    gen["hoverExpandDelayMs"] = config.general.hoverExpandDelayMs;
    gen["clickOutsideToDismiss"] = config.general.clickOutsideToDismiss;
    gen["allowDragReposition"] = config.general.allowDragReposition;
    gen["enableDiagnosticsOverlay"] = config.general.enableDiagnosticsOverlay;
    JsonValue::Object hk;
    hk["ctrl"] = config.general.emergencyExitShortcut.ctrl;
    hk["alt"] = config.general.emergencyExitShortcut.alt;
    hk["shift"] = config.general.emergencyExitShortcut.shift;
    hk["virtualKey"] = config.general.emergencyExitShortcut.virtualKey;
    gen["emergencyExitShortcut"] = std::move(hk);
    root["general"] = std::move(gen);

    // 2. DisplayModeSettings
    JsonValue::Object dm;
    dm["activeMode"] = ToString(config.displayMode.activeMode);
    root["displayMode"] = std::move(dm);

    // 3. NotchSettings (independent!)
    JsonValue::Object notch;
    notch["compactWidthDip"] = config.notch.compactWidthDip;
    notch["compactHeightDip"] = config.notch.compactHeightDip;
    notch["expandedWidthDip"] = config.notch.expandedWidthDip;
    notch["expandedHeightDip"] = config.notch.expandedHeightDip;
    notch["bottomCornerRadiusDip"] = config.notch.bottomCornerRadiusDip;
    notch["topShoulderFilletDip"] = config.notch.topShoulderFilletDip;
    notch["backgroundColorHex"] = config.notch.backgroundColorHex;
    notch["opacity"] = config.notch.opacity;
    notch["blurIntensity"] = config.notch.blurIntensity;
    notch["borderColorHex"] = config.notch.borderColorHex;
    notch["borderThicknessDip"] = config.notch.borderThicknessDip;
    notch["shadowIntensity"] = config.notch.shadowIntensity;
    notch["horizontalAlignment"] = ToString(config.notch.horizontalAlignment);
    notch["customHorizontalOffsetDip"] = config.notch.customHorizontalOffsetDip;
    notch["idlePolicy"] = ToString(config.notch.idlePolicy);
    notch["showIdleClock"] = config.notch.showIdleClock;
    notch["showIdleStatusDot"] = config.notch.showIdleStatusDot;
    notch["expansionDurationMs"] = config.notch.expansionDurationMs;
    notch["collapseDurationMs"] = config.notch.collapseDurationMs;
    root["notch"] = std::move(notch);

    // 4. DynamicIslandSettings (independent!)
    JsonValue::Object isl;
    isl["idleWidthDip"] = config.island.idleWidthDip;
    isl["idleHeightDip"] = config.island.idleHeightDip;
    isl["compactWidthDip"] = config.island.compactWidthDip;
    isl["compactHeightDip"] = config.island.compactHeightDip;
    isl["expandedWidthDip"] = config.island.expandedWidthDip;
    isl["expandedHeightDip"] = config.island.expandedHeightDip;
    isl["interactiveWidthDip"] = config.island.interactiveWidthDip;
    isl["interactiveHeightDip"] = config.island.interactiveHeightDip;
    isl["topOffsetDip"] = config.island.topOffsetDip;
    isl["cornerRadiusOverrideDip"] = config.island.cornerRadiusOverrideDip;
    isl["contentPaddingDip"] = config.island.contentPaddingDip;
    isl["backgroundColorHex"] = config.island.backgroundColorHex;
    isl["accentColorHex"] = config.island.accentColorHex;
    isl["opacity"] = config.island.opacity;
    isl["blurIntensity"] = config.island.blurIntensity;
    isl["borderColorHex"] = config.island.borderColorHex;
    isl["borderThicknessDip"] = config.island.borderThicknessDip;
    isl["shadowIntensity"] = config.island.shadowIntensity;
    isl["horizontalAlignment"] = ToString(config.island.horizontalAlignment);
    isl["customHorizontalOffsetDip"] = config.island.customHorizontalOffsetDip;
    isl["idlePolicy"] = ToString(config.island.idlePolicy);
    isl["springResponseSeconds"] = config.island.springResponseSeconds;
    isl["springDampingRatio"] = config.island.springDampingRatio;
    isl["easing"] = ToString(config.island.easing);
    root["dynamicIsland"] = std::move(isl);

    // 5. ThemeSettings
    JsonValue::Object th;
    th["activeThemeId"] = config.theme.activeThemeId;
    JsonValue::Object ov;
    ov["useCustomBackground"] = config.theme.overrides.useCustomBackground;
    ov["customBackgroundHex"] = config.theme.overrides.customBackgroundHex;
    ov["useCustomAccent"] = config.theme.overrides.useCustomAccent;
    ov["customAccentHex"] = config.theme.overrides.customAccentHex;
    ov["useCustomText"] = config.theme.overrides.useCustomText;
    ov["customTextHex"] = config.theme.overrides.customTextHex;
    ov["useCustomBorder"] = config.theme.overrides.useCustomBorder;
    ov["customBorderHex"] = config.theme.overrides.customBorderHex;
    ov["opacityMultiplier"] = config.theme.overrides.opacityMultiplier;
    ov["blurOverride"] = config.theme.overrides.blurOverride;
    ov["shadowOverride"] = config.theme.overrides.shadowOverride;
    th["overrides"] = std::move(ov);
    root["theme"] = std::move(th);

    // 6. ActivitySettings
    JsonValue::Object act;
    act["enableMedia"] = config.activities.enableMedia;
    act["enableVolume"] = config.activities.enableVolume;
    act["enableTimer"] = config.activities.enableTimer;
    act["enableNotifications"] = config.activities.enableNotifications;
    act["enableProgress"] = config.activities.enableProgress;
    act["volumeHudDurationMs"] = config.activities.volumeHudDurationMs;
    act["notificationDurationMs"] = config.activities.notificationDurationMs;
    act["volumeYieldsToPersistent"] = config.activities.volumeYieldsToPersistent;
    root["activities"] = std::move(act);

    // 7. NotificationSettings
    JsonValue::Object notif;
    notif["listenerEnabled"] = config.notifications.listenerEnabled;
    notif["showBodyPreview"] = config.notifications.showBodyPreview;
    notif["hideWhenScreenLocked"] = config.notifications.hideWhenScreenLocked;
    JsonValue::Array muted;
    for (const auto& appId : config.notifications.mutedAppIds) {
        muted.emplace_back(appId);
    }
    notif["mutedAppIds"] = std::move(muted);
    root["notifications"] = std::move(notif);

    // 8. AnimationSettings
    JsonValue::Object anim;
    anim["globalSpeedMultiplier"] = config.animation.globalSpeedMultiplier;
    anim["respectSystemReducedMotion"] = config.animation.respectSystemReducedMotion;
    anim["forceReducedMotion"] = config.animation.forceReducedMotion;
    anim["defaultEasing"] = ToString(config.animation.defaultEasing);
    root["animation"] = std::move(anim);

    // 9. DisplaySettings
    JsonValue::Object disp;
    disp["preferredMonitorId"] = config.display.preferredMonitorId;
    disp["fullscreenPolicy"] = ToString(config.display.fullscreenPolicy);
    disp["highDpiCrispPixelSnap"] = config.display.highDpiCrispPixelSnap;
    root["display"] = std::move(disp);

    // Persisted active/paused timers
    JsonValue::Array timers;
    for (const auto& t : config.persistedTimers) {
        JsonValue::Object item;
        item["timerId"] = t.timerId;
        item["label"] = t.label;
        item["totalDurationMs"] = t.totalDurationMs;
        item["remainingMsAtSave"] = t.remainingMsAtSave;
        item["savedEpochMs"] = t.savedEpochMs;
        item["wasRunning"] = t.wasRunning;
        timers.emplace_back(std::move(item));
    }
    root["persistedTimers"] = std::move(timers);

    return JsonValue(std::move(root));
}

aura::core::AuraConfig JsonSettingsStore::DeserializeFromJson(
    const JsonValue& root,
    bool* migratedOrClampedOut) {
    using namespace aura::core;
    AuraConfig cfg{};
    bool migrated = false;

    if (!root.IsObject()) {
        if (migratedOrClampedOut) *migratedOrClampedOut = true;
        return cfg;
    }

    const std::uint32_t incomingSchema = ReadUInt32(&root, "schemaVersion", 0);
    if (incomingSchema != kCurrentConfigSchemaVersion) {
        // v0 -> v1 migration support: legacy flat "mode" key if present
        if (const auto* legacyMode = root.Find("mode"); legacyMode && legacyMode->IsString()) {
            cfg.displayMode.activeMode = ParseDisplayMode(legacyMode->AsString());
        }
        cfg.schemaVersion = kCurrentConfigSchemaVersion;
        migrated = true;
    }

    if (const auto* gen = root.Find("general")) {
        cfg.general.hoverToExpand = ReadBool(gen, "hoverToExpand", cfg.general.hoverToExpand);
        cfg.general.hoverExpandDelayMs = ReadUInt32(gen, "hoverExpandDelayMs", cfg.general.hoverExpandDelayMs);
        cfg.general.clickOutsideToDismiss = ReadBool(gen, "clickOutsideToDismiss", cfg.general.clickOutsideToDismiss);
        cfg.general.allowDragReposition = ReadBool(gen, "allowDragReposition", cfg.general.allowDragReposition);
        cfg.general.enableDiagnosticsOverlay = ReadBool(gen, "enableDiagnosticsOverlay", cfg.general.enableDiagnosticsOverlay);
        if (const auto* hk = gen->Find("emergencyExitShortcut")) {
            cfg.general.emergencyExitShortcut.ctrl = ReadBool(hk, "ctrl", true);
            cfg.general.emergencyExitShortcut.alt = ReadBool(hk, "alt", true);
            cfg.general.emergencyExitShortcut.shift = ReadBool(hk, "shift", true);
            cfg.general.emergencyExitShortcut.virtualKey = ReadUInt32(hk, "virtualKey", 0x7B);
        }
    }

    if (const auto* dm = root.Find("displayMode")) {
        cfg.displayMode.activeMode = ParseDisplayMode(
            ReadString(dm, "activeMode", "dynamic_island"));
    }

    if (const auto* notch = root.Find("notch")) {
        cfg.notch.compactWidthDip = ReadFloat(notch, "compactWidthDip", cfg.notch.compactWidthDip);
        cfg.notch.compactHeightDip = ReadFloat(notch, "compactHeightDip", cfg.notch.compactHeightDip);
        cfg.notch.expandedWidthDip = ReadFloat(notch, "expandedWidthDip", cfg.notch.expandedWidthDip);
        cfg.notch.expandedHeightDip = ReadFloat(notch, "expandedHeightDip", cfg.notch.expandedHeightDip);
        cfg.notch.bottomCornerRadiusDip = ReadFloat(notch, "bottomCornerRadiusDip", cfg.notch.bottomCornerRadiusDip);
        cfg.notch.topShoulderFilletDip = ReadFloat(notch, "topShoulderFilletDip", cfg.notch.topShoulderFilletDip);
        cfg.notch.backgroundColorHex = ReadString(notch, "backgroundColorHex", cfg.notch.backgroundColorHex);
        cfg.notch.opacity = ReadFloat(notch, "opacity", cfg.notch.opacity);
        cfg.notch.blurIntensity = ReadFloat(notch, "blurIntensity", cfg.notch.blurIntensity);
        cfg.notch.borderColorHex = ReadString(notch, "borderColorHex", cfg.notch.borderColorHex);
        cfg.notch.borderThicknessDip = ReadFloat(notch, "borderThicknessDip", cfg.notch.borderThicknessDip);
        cfg.notch.shadowIntensity = ReadFloat(notch, "shadowIntensity", cfg.notch.shadowIntensity);
        cfg.notch.horizontalAlignment = ParseHorizontalAlignment(
            ReadString(notch, "horizontalAlignment", "center"));
        cfg.notch.customHorizontalOffsetDip = ReadFloat(notch, "customHorizontalOffsetDip", 0.0f);
        cfg.notch.idlePolicy = ParseIdleVisibilityPolicy(ReadString(notch, "idlePolicy", "always_visible"));
        cfg.notch.showIdleClock = ReadBool(notch, "showIdleClock", true);
        cfg.notch.showIdleStatusDot = ReadBool(notch, "showIdleStatusDot", true);
        cfg.notch.expansionDurationMs = ReadUInt32(notch, "expansionDurationMs", cfg.notch.expansionDurationMs);
        cfg.notch.collapseDurationMs = ReadUInt32(notch, "collapseDurationMs", cfg.notch.collapseDurationMs);
    }

    if (const auto* isl = root.Find("dynamicIsland")) {
        cfg.island.idleWidthDip = ReadFloat(isl, "idleWidthDip", cfg.island.idleWidthDip);
        cfg.island.idleHeightDip = ReadFloat(isl, "idleHeightDip", cfg.island.idleHeightDip);
        cfg.island.compactWidthDip = ReadFloat(isl, "compactWidthDip", cfg.island.compactWidthDip);
        cfg.island.compactHeightDip = ReadFloat(isl, "compactHeightDip", cfg.island.compactHeightDip);
        cfg.island.expandedWidthDip = ReadFloat(isl, "expandedWidthDip", cfg.island.expandedWidthDip);
        cfg.island.expandedHeightDip = ReadFloat(isl, "expandedHeightDip", cfg.island.expandedHeightDip);
        cfg.island.interactiveWidthDip = ReadFloat(isl, "interactiveWidthDip", cfg.island.interactiveWidthDip);
        cfg.island.interactiveHeightDip = ReadFloat(isl, "interactiveHeightDip", cfg.island.interactiveHeightDip);
        cfg.island.topOffsetDip = ReadFloat(isl, "topOffsetDip", cfg.island.topOffsetDip);
        cfg.island.cornerRadiusOverrideDip = ReadFloat(isl, "cornerRadiusOverrideDip", -1.0f);
        cfg.island.contentPaddingDip = ReadFloat(isl, "contentPaddingDip", cfg.island.contentPaddingDip);
        cfg.island.backgroundColorHex = ReadString(isl, "backgroundColorHex", cfg.island.backgroundColorHex);
        cfg.island.accentColorHex = ReadString(isl, "accentColorHex", cfg.island.accentColorHex);
        cfg.island.opacity = ReadFloat(isl, "opacity", cfg.island.opacity);
        cfg.island.blurIntensity = ReadFloat(isl, "blurIntensity", cfg.island.blurIntensity);
        cfg.island.borderColorHex = ReadString(isl, "borderColorHex", cfg.island.borderColorHex);
        cfg.island.borderThicknessDip = ReadFloat(isl, "borderThicknessDip", cfg.island.borderThicknessDip);
        cfg.island.shadowIntensity = ReadFloat(isl, "shadowIntensity", cfg.island.shadowIntensity);
        cfg.island.horizontalAlignment = ParseHorizontalAlignment(
            ReadString(isl, "horizontalAlignment", "center"));
        cfg.island.customHorizontalOffsetDip = ReadFloat(isl, "customHorizontalOffsetDip", 0.0f);
        cfg.island.idlePolicy = ParseIdleVisibilityPolicy(ReadString(isl, "idlePolicy", "always_visible"));
        cfg.island.springResponseSeconds = ReadFloat(isl, "springResponseSeconds", cfg.island.springResponseSeconds);
        cfg.island.springDampingRatio = ReadFloat(isl, "springDampingRatio", cfg.island.springDampingRatio);
        cfg.island.easing = ParseEasingStyle(ReadString(isl, "easing", "spring_natural"));
    }

    if (const auto* th = root.Find("theme")) {
        cfg.theme.activeThemeId = ReadString(th, "activeThemeId", cfg.theme.activeThemeId);
        if (const auto* ov = th->Find("overrides")) {
            cfg.theme.overrides.useCustomBackground = ReadBool(ov, "useCustomBackground", false);
            cfg.theme.overrides.customBackgroundHex = ReadString(ov, "customBackgroundHex", cfg.theme.overrides.customBackgroundHex);
            cfg.theme.overrides.useCustomAccent = ReadBool(ov, "useCustomAccent", false);
            cfg.theme.overrides.customAccentHex = ReadString(ov, "customAccentHex", cfg.theme.overrides.customAccentHex);
            cfg.theme.overrides.useCustomText = ReadBool(ov, "useCustomText", false);
            cfg.theme.overrides.customTextHex = ReadString(ov, "customTextHex", cfg.theme.overrides.customTextHex);
            cfg.theme.overrides.useCustomBorder = ReadBool(ov, "useCustomBorder", false);
            cfg.theme.overrides.customBorderHex = ReadString(ov, "customBorderHex", cfg.theme.overrides.customBorderHex);
            cfg.theme.overrides.opacityMultiplier = ReadFloat(ov, "opacityMultiplier", 1.0f);
            cfg.theme.overrides.blurOverride = ReadFloat(ov, "blurOverride", -1.0f);
            cfg.theme.overrides.shadowOverride = ReadFloat(ov, "shadowOverride", -1.0f);
        }
    }

    if (const auto* act = root.Find("activities")) {
        cfg.activities.enableMedia = ReadBool(act, "enableMedia", true);
        cfg.activities.enableVolume = ReadBool(act, "enableVolume", true);
        cfg.activities.enableTimer = ReadBool(act, "enableTimer", true);
        cfg.activities.enableNotifications = ReadBool(act, "enableNotifications", true);
        cfg.activities.enableProgress = ReadBool(act, "enableProgress", true);
        cfg.activities.volumeHudDurationMs = ReadUInt32(act, "volumeHudDurationMs", cfg.activities.volumeHudDurationMs);
        cfg.activities.notificationDurationMs = ReadUInt32(act, "notificationDurationMs", cfg.activities.notificationDurationMs);
        cfg.activities.volumeYieldsToPersistent = ReadBool(act, "volumeYieldsToPersistent", true);
    }

    if (const auto* notif = root.Find("notifications")) {
        cfg.notifications.listenerEnabled = ReadBool(notif, "listenerEnabled", false);
        cfg.notifications.showBodyPreview = ReadBool(notif, "showBodyPreview", true);
        cfg.notifications.hideWhenScreenLocked = ReadBool(notif, "hideWhenScreenLocked", true);
        if (const auto* mutedVal = notif->Find("mutedAppIds")) {
            if (const auto* arr = mutedVal->AsArrayPtr()) {
                for (const auto& elem : *arr) {
                    if (elem.IsString() && !elem.AsString().empty()) {
                        cfg.notifications.mutedAppIds.push_back(elem.AsString());
                    }
                }
            }
        }
    }

    if (const auto* anim = root.Find("animation")) {
        cfg.animation.globalSpeedMultiplier = ReadFloat(anim, "globalSpeedMultiplier", 1.0f);
        cfg.animation.respectSystemReducedMotion = ReadBool(anim, "respectSystemReducedMotion", true);
        cfg.animation.forceReducedMotion = ReadBool(anim, "forceReducedMotion", false);
        cfg.animation.defaultEasing = ParseEasingStyle(ReadString(anim, "defaultEasing", "spring_natural"));
    }

    if (const auto* disp = root.Find("display")) {
        cfg.display.preferredMonitorId = ReadString(disp, "preferredMonitorId", "");
        cfg.display.fullscreenPolicy = ParseFullscreenPolicy(
            ReadString(disp, "fullscreenPolicy", "hide_in_fullscreen_apps"));
        cfg.display.highDpiCrispPixelSnap = ReadBool(disp, "highDpiCrispPixelSnap", true);
    }

    if (const auto* ptVal = root.Find("persistedTimers")) {
        if (const auto* arr = ptVal->AsArrayPtr()) {
            for (const auto& elem : *arr) {
                if (!elem.IsObject()) continue;
                PersistedTimerRecord rec{};
                rec.timerId = ReadString(&elem, "timerId", "");
                rec.label = ReadString(&elem, "label", "Timer");
                rec.totalDurationMs = ReadInt64(&elem, "totalDurationMs", 0);
                rec.remainingMsAtSave = ReadInt64(&elem, "remainingMsAtSave", 0);
                rec.savedEpochMs = ReadInt64(&elem, "savedEpochMs", 0);
                rec.wasRunning = ReadBool(&elem, "wasRunning", false);
                if (rec.totalDurationMs > 0) {
                    cfg.persistedTimers.push_back(std::move(rec));
                }
            }
        }
    }

    const bool validUnchanged = cfg.ValidateAndClamp();
    if (migratedOrClampedOut != nullptr) {
        *migratedOrClampedOut = migrated || !validUnchanged;
    }
    return cfg;
}

SettingsLoadResult JsonSettingsStore::Load() {
    std::unique_lock lock(ioMutex_);
    SettingsLoadResult res{};

    std::error_code ec;
    if (!std::filesystem::exists(filePath_, ec)) {
        lock.unlock();
        Save(res.config);
        res.outcome = LoadOutcome::CreatedDefaultNewFile;
        res.diagnosticNote = "Initialized default AURA configuration";
        return res;
    }

    std::ifstream in(filePath_, std::ios::binary);
    if (!in.is_open()) {
        res.outcome = LoadOutcome::RecoveredFromCorruptFile;
        res.diagnosticNote = "Failed to open configuration file; using safe defaults";
        return res;
    }

    std::ostringstream buffer;
    buffer << in.rdbuf();
    in.close();

    std::string parseErr;
    const auto parsed = JsonValue::Parse(buffer.str(), &parseErr);
    if (!parsed.has_value() || !parsed->IsObject()) {
        // Preserve corrupt file for user inspection instead of destroying it, then write fresh defaults
        auto backupPath = filePath_;
        backupPath += ".corrupt";
        std::filesystem::rename(filePath_, backupPath, ec);
        lock.unlock();
        Save(res.config);
        res.outcome = LoadOutcome::RecoveredFromCorruptFile;
        res.diagnosticNote = "Recovered from invalid JSON config (backed up .corrupt): " + parseErr;
        return res;
    }

    bool migratedOrClamped = false;
    res.config = DeserializeFromJson(*parsed, &migratedOrClamped);
    if (migratedOrClamped) {
        lock.unlock();
        Save(res.config);
        res.outcome = LoadOutcome::MigratedAndClamped;
        res.diagnosticNote = "Configuration migrated/clamped to schema v1";
    } else {
        res.outcome = LoadOutcome::LoadedClean;
        res.diagnosticNote = "Configuration loaded cleanly";
    }
    return res;
}

bool JsonSettingsStore::Save(const aura::core::AuraConfig& config, std::string* errorOut) {
    aura::core::AuraConfig validated = config;
    validated.ValidateAndClamp();
    const std::string payload = SerializeToJson(validated).Dump(2);

    std::scoped_lock lock(ioMutex_);
    std::error_code ec;
    if (filePath_.has_parent_path()) {
        std::filesystem::create_directories(filePath_.parent_path(), ec);
    }

    // Atomic write-then-replace via sibling .tmp file
    auto tempPath = filePath_;
    tempPath += ".tmp";
    {
        std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            if (errorOut) *errorOut = "Unable to open temporary settings file for atomic write";
            return false;
        }
        out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        out.flush();
        if (!out.good()) {
            if (errorOut) *errorOut = "I/O failure while flushing temporary settings file";
            return false;
        }
    }

    std::filesystem::rename(tempPath, filePath_, ec);
    if (ec) {
        // On Windows, std::filesystem::rename may fail if destination exists on older CRT builds;
        // fallback to remove + rename cleanly.
        std::filesystem::remove(filePath_, ec);
        ec.clear();
        std::filesystem::rename(tempPath, filePath_, ec);
        if (ec) {
            if (errorOut) *errorOut = "Failed to commit settings file: " + ec.message();
            return false;
        }
    }
    return true;
}

} // namespace aura::persistence
