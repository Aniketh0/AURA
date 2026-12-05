#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace aura::persistence {

class JsonValue {
public:
    using Array = std::vector<JsonValue>;
    using Object = std::map<std::string, JsonValue, std::less<>>;
    using Storage = std::variant<std::nullptr_t, bool, double, std::string, Array, Object>;

    JsonValue() noexcept : storage_(nullptr) {}
    JsonValue(std::nullptr_t) noexcept : storage_(nullptr) {}
    JsonValue(bool b) noexcept : storage_(b) {}
    JsonValue(int i) noexcept : storage_(static_cast<double>(i)) {}
    JsonValue(std::int64_t i) noexcept : storage_(static_cast<double>(i)) {}
    JsonValue(std::uint32_t u) noexcept : storage_(static_cast<double>(u)) {}
    JsonValue(float f) noexcept : storage_(static_cast<double>(f)) {}
    JsonValue(double d) noexcept : storage_(d) {}
    JsonValue(const char* s) : storage_(std::string(s ? s : "")) {}
    JsonValue(std::string s) noexcept : storage_(std::move(s)) {}
    JsonValue(Array arr) noexcept : storage_(std::move(arr)) {}
    JsonValue(Object obj) noexcept : storage_(std::move(obj)) {}

    [[nodiscard]] bool IsNull() const noexcept { return std::holds_alternative<std::nullptr_t>(storage_); }
    [[nodiscard]] bool IsBool() const noexcept { return std::holds_alternative<bool>(storage_); }
    [[nodiscard]] bool IsNumber() const noexcept { return std::holds_alternative<double>(storage_); }
    [[nodiscard]] bool IsString() const noexcept { return std::holds_alternative<std::string>(storage_); }
    [[nodiscard]] bool IsArray() const noexcept { return std::holds_alternative<Array>(storage_); }
    [[nodiscard]] bool IsObject() const noexcept { return std::holds_alternative<Object>(storage_); }

    [[nodiscard]] bool AsBool(bool fallback = false) const noexcept;
    [[nodiscard]] double AsDouble(double fallback = 0.0) const noexcept;
    [[nodiscard]] float AsFloat(float fallback = 0.0f) const noexcept;
    [[nodiscard]] std::int64_t AsInt64(std::int64_t fallback = 0) const noexcept;
    [[nodiscard]] std::uint32_t AsUInt32(std::uint32_t fallback = 0) const noexcept;
    [[nodiscard]] std::string AsString(std::string fallback = {}) const;

    [[nodiscard]] const Array* AsArrayPtr() const noexcept;
    [[nodiscard]] const Object* AsObjectPtr() const noexcept;
    [[nodiscard]] Object& EnsureObject();

    [[nodiscard]] const JsonValue* Find(std::string_view key) const noexcept;

    // Safe RFC 8259 parser with bounded recursion depth (<= 64). Never throws on malformed input.
    [[nodiscard]] static std::optional<JsonValue> Parse(
        std::string_view input,
        std::string* errorOut = nullptr) noexcept;

    [[nodiscard]] std::string Dump(int indentSpaces = 2) const;

private:
    Storage storage_;
};

} // namespace aura::persistence
