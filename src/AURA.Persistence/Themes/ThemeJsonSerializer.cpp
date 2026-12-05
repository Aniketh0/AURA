#include "ThemeJsonSerializer.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace aura::persistence {

namespace {

const char* MaterialToString(aura::core::SurfaceMaterialKind m) noexcept {
    switch (m) {
        case aura::core::SurfaceMaterialKind::SolidMatte: return "solid_matte";
        case aura::core::SurfaceMaterialKind::FrostedGlass: return "frosted_glass";
        case aura::core::SurfaceMaterialKind::NeonLuminescent: return "neon_luminescent";
        case aura::core::SurfaceMaterialKind::FlatNeutral: return "flat_neutral";
    }
    return "solid_matte";
}

aura::core::SurfaceMaterialKind ParseMaterial(const std::string& s) noexcept {
    if (s == "frosted_glass") return aura::core::SurfaceMaterialKind::FrostedGlass;
    if (s == "neon_luminescent") return aura::core::SurfaceMaterialKind::NeonLuminescent;
    if (s == "flat_neutral") return aura::core::SurfaceMaterialKind::FlatNeutral;
    return aura::core::SurfaceMaterialKind::SolidMatte;
}

aura::core::RgbaColor ReadColor(
    const JsonValue* obj,
    std::string_view key,
    aura::core::RgbaColor fallback) noexcept {
    if (!obj) return fallback;
    if (const auto* v = obj->Find(key); v && v->IsString()) {
        return aura::core::RgbaColor::ParseHexOrDefault(v->AsString(), fallback);
    }
    return fallback;
}

} // namespace

JsonValue ThemeJsonSerializer::Serialize(const aura::core::DesignTokens& tokens) {
    JsonValue::Object root;
    root["schemaVersion"] = tokens.schemaVersion;
    root["themeId"] = tokens.themeId;
    root["displayName"] = tokens.displayName;
    root["material"] = MaterialToString(tokens.material);

    JsonValue::Object colors;
    colors["surfacePrimary"] = tokens.surfacePrimary.ToArgbHex();
    colors["surfaceElevated"] = tokens.surfaceElevated.ToArgbHex();
    colors["surfaceInteractiveHover"] = tokens.surfaceInteractiveHover.ToArgbHex();
    colors["textPrimary"] = tokens.textPrimary.ToArgbHex();
    colors["textSecondary"] = tokens.textSecondary.ToArgbHex();
    colors["textMuted"] = tokens.textMuted.ToArgbHex();
    colors["accentPrimary"] = tokens.accentPrimary.ToArgbHex();
    colors["accentSecondary"] = tokens.accentSecondary.ToArgbHex();
    colors["accentGlow"] = tokens.accentGlow.ToArgbHex();
    colors["borderOuter"] = tokens.borderOuter.ToArgbHex();
    colors["borderInnerHighlight"] = tokens.borderInnerHighlight.ToArgbHex();
    colors["statusSuccess"] = tokens.statusSuccess.ToArgbHex();
    colors["statusWarning"] = tokens.statusWarning.ToArgbHex();
    colors["statusDanger"] = tokens.statusDanger.ToArgbHex();
    root["colors"] = std::move(colors);

    JsonValue::Object metrics;
    metrics["surfaceOpacity"] = tokens.surfaceOpacity;
    metrics["backdropBlurIntensity"] = tokens.backdropBlurIntensity;
    metrics["backdropTintOpacity"] = tokens.backdropTintOpacity;
    metrics["borderThicknessDip"] = tokens.borderThicknessDip;
    metrics["glowRadiusDip"] = tokens.glowRadiusDip;
    metrics["shadowElevationDip"] = tokens.shadowElevationDip;
    metrics["shadowOpacity"] = tokens.shadowOpacity;
    metrics["enableAnimatedHighlight"] = tokens.enableAnimatedHighlight;
    root["metrics"] = std::move(metrics);

    return JsonValue(std::move(root));
}

std::optional<aura::core::DesignTokens> ThemeJsonSerializer::Deserialize(
    const JsonValue& root,
    std::string* errorOut) {
    if (!root.IsObject()) {
        if (errorOut) *errorOut = "Theme JSON root must be an object";
        return std::nullopt;
    }
    const auto* idVal = root.Find("themeId");
    if (!idVal || !idVal->IsString() || idVal->AsString().empty()) {
        if (errorOut) *errorOut = "Theme JSON missing required non-empty 'themeId'";
        return std::nullopt;
    }

    aura::core::DesignTokens t = aura::core::ThemeEngine::CreateObsidianPreset();
    t.themeId = idVal->AsString();
    if (const auto* dn = root.Find("displayName"); dn && dn->IsString() && !dn->AsString().empty()) {
        t.displayName = dn->AsString();
    } else {
        t.displayName = t.themeId;
    }
    if (const auto* sv = root.Find("schemaVersion")) {
        t.schemaVersion = sv->AsUInt32(1);
    }
    if (const auto* mat = root.Find("material"); mat && mat->IsString()) {
        t.material = ParseMaterial(mat->AsString());
    }

    if (const auto* c = root.Find("colors")) {
        t.surfacePrimary = ReadColor(c, "surfacePrimary", t.surfacePrimary);
        t.surfaceElevated = ReadColor(c, "surfaceElevated", t.surfaceElevated);
        t.surfaceInteractiveHover = ReadColor(c, "surfaceInteractiveHover", t.surfaceInteractiveHover);
        t.textPrimary = ReadColor(c, "textPrimary", t.textPrimary);
        t.textSecondary = ReadColor(c, "textSecondary", t.textSecondary);
        t.textMuted = ReadColor(c, "textMuted", t.textMuted);
        t.accentPrimary = ReadColor(c, "accentPrimary", t.accentPrimary);
        t.accentSecondary = ReadColor(c, "accentSecondary", t.accentSecondary);
        t.accentGlow = ReadColor(c, "accentGlow", t.accentGlow);
        t.borderOuter = ReadColor(c, "borderOuter", t.borderOuter);
        t.borderInnerHighlight = ReadColor(c, "borderInnerHighlight", t.borderInnerHighlight);
        t.statusSuccess = ReadColor(c, "statusSuccess", t.statusSuccess);
        t.statusWarning = ReadColor(c, "statusWarning", t.statusWarning);
        t.statusDanger = ReadColor(c, "statusDanger", t.statusDanger);
    }

    if (const auto* m = root.Find("metrics")) {
        if (const auto* v = m->Find("surfaceOpacity")) t.surfaceOpacity = std::clamp(v->AsFloat(t.surfaceOpacity), 0.35f, 1.0f);
        if (const auto* v = m->Find("backdropBlurIntensity")) t.backdropBlurIntensity = std::clamp(v->AsFloat(t.backdropBlurIntensity), 0.0f, 1.0f);
        if (const auto* v = m->Find("backdropTintOpacity")) t.backdropTintOpacity = std::clamp(v->AsFloat(t.backdropTintOpacity), 0.35f, 1.0f);
        if (const auto* v = m->Find("borderThicknessDip")) t.borderThicknessDip = std::clamp(v->AsFloat(t.borderThicknessDip), 0.0f, 4.0f);
        if (const auto* v = m->Find("glowRadiusDip")) t.glowRadiusDip = std::clamp(v->AsFloat(t.glowRadiusDip), 0.0f, 32.0f);
        if (const auto* v = m->Find("shadowElevationDip")) t.shadowElevationDip = std::clamp(v->AsFloat(t.shadowElevationDip), 0.0f, 48.0f);
        if (const auto* v = m->Find("shadowOpacity")) t.shadowOpacity = std::clamp(v->AsFloat(t.shadowOpacity), 0.0f, 1.0f);
        if (const auto* v = m->Find("enableAnimatedHighlight")) t.enableAnimatedHighlight = v->AsBool(false);
    }

    aura::core::ThemeEngine::EnsureReadableContrast(t);
    return t;
}

std::optional<aura::core::DesignTokens> ThemeJsonSerializer::LoadFromFile(
    const std::filesystem::path& path,
    std::string* errorOut) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        if (errorOut) *errorOut = "Could not open theme file: " + path.string();
        return std::nullopt;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    auto parsed = JsonValue::Parse(ss.str(), errorOut);
    if (!parsed.has_value()) return std::nullopt;
    return Deserialize(*parsed, errorOut);
}

bool ThemeJsonSerializer::SaveToFile(
    const aura::core::DesignTokens& tokens,
    const std::filesystem::path& path,
    std::string* errorOut) {
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        if (errorOut) *errorOut = "Could not open theme file for writing: " + path.string();
        return false;
    }
    const std::string dump = Serialize(tokens).Dump(2);
    out.write(dump.data(), static_cast<std::streamsize>(dump.size()));
    return out.good();
}

} // namespace aura::persistence
