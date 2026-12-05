#include "JsonValue.h"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace aura::persistence {

namespace {

constexpr int kMaxParseDepth = 64;

class Parser {
public:
    explicit Parser(std::string_view src) noexcept : src_(src) {}

    bool ParseDocument(JsonValue& out, std::string& err) noexcept {
        SkipWs();
        if (!ParseValue(0, out, err)) return false;
        SkipWs();
        if (pos_ != src_.size()) {
            err = "Unexpected trailing characters at byte " + std::to_string(pos_);
            return false;
        }
        return true;
    }

private:
    void SkipWs() noexcept {
        while (pos_ < src_.size()) {
            const char c = src_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    bool ConsumeLiteral(std::string_view lit) noexcept {
        if (src_.substr(pos_, lit.size()) == lit) {
            pos_ += lit.size();
            return true;
        }
        return false;
    }

    bool ParseValue(int depth, JsonValue& out, std::string& err) noexcept {
        if (depth > kMaxParseDepth) {
            err = "Maximum JSON nesting depth exceeded";
            return false;
        }
        SkipWs();
        if (pos_ >= src_.size()) {
            err = "Unexpected end of JSON input";
            return false;
        }

        const char c = src_[pos_];
        if (c == 'n') {
            if (ConsumeLiteral("null")) { out = JsonValue(nullptr); return true; }
            err = "Invalid literal starting with 'n'";
            return false;
        }
        if (c == 't') {
            if (ConsumeLiteral("true")) { out = JsonValue(true); return true; }
            err = "Invalid literal starting with 't'";
            return false;
        }
        if (c == 'f') {
            if (ConsumeLiteral("false")) { out = JsonValue(false); return true; }
            err = "Invalid literal starting with 'f'";
            return false;
        }
        if (c == '"') {
            auto s = ParseString(err);
            if (!s.has_value()) return false;
            out = JsonValue(std::move(*s));
            return true;
        }
        if (c == '[') {
            return ParseArray(depth + 1, out, err);
        }
        if (c == '{') {
            return ParseObject(depth + 1, out, err);
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return ParseNumber(out, err);
        }

        err = std::string("Unexpected character '") + c + "' at byte " + std::to_string(pos_);
        return false;
    }

    static void AppendUtf8(std::uint32_t cp, std::string& out) {
        if (cp <= 0x7Fu) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FFu) {
            out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else if (cp <= 0xFFFFu) {
            out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else {
            out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        }
    }

    std::optional<std::uint32_t> ParseHex4() noexcept {
        if (pos_ + 4 > src_.size()) return std::nullopt;
        std::uint32_t val = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = src_[pos_++];
            val <<= 4;
            if (c >= '0' && c <= '9') val |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') val |= static_cast<std::uint32_t>(10 + (c - 'a'));
            else if (c >= 'A' && c <= 'F') val |= static_cast<std::uint32_t>(10 + (c - 'A'));
            else return std::nullopt;
        }
        return val;
    }

    std::optional<std::string> ParseString(std::string& err) noexcept {
        ++pos_; // skip opening '"'
        std::string out;
        while (pos_ < src_.size()) {
            const unsigned char uc = static_cast<unsigned char>(src_[pos_++]);
            if (uc == '"') {
                return out;
            }
            if (uc < 0x20u) {
                err = "Unescaped control character inside JSON string";
                return std::nullopt;
            }
            if (uc != '\\') {
                out.push_back(static_cast<char>(uc));
                continue;
            }
            if (pos_ >= src_.size()) {
                err = "Unterminated escape sequence in JSON string";
                return std::nullopt;
            }
            const char esc = src_[pos_++];
            switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    auto u1 = ParseHex4();
                    if (!u1.has_value()) {
                        err = "Invalid \\uXXXX escape in JSON string";
                        return std::nullopt;
                    }
                    std::uint32_t cp = *u1;
                    if (cp >= 0xD800u && cp <= 0xDBFFu &&
                        pos_ + 2 <= src_.size() && src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                        pos_ += 2;
                        auto u2 = ParseHex4();
                        if (!u2.has_value() || *u2 < 0xDC00u || *u2 > 0xDFFFu) {
                            err = "Invalid UTF-16 surrogate pair in JSON string";
                            return std::nullopt;
                        }
                        cp = 0x10000u + (((cp - 0xD800u) << 10) | (*u2 - 0xDC00u));
                    }
                    AppendUtf8(cp, out);
                    break;
                }
                default:
                    err = "Invalid escape character in JSON string";
                    return std::nullopt;
            }
        }
        err = "Unterminated JSON string";
        return std::nullopt;
    }

    bool ParseNumber(JsonValue& out, std::string& err) noexcept {
        const std::size_t start = pos_;
        if (src_[pos_] == '-') ++pos_;
        if (pos_ >= src_.size() || src_[pos_] < '0' || src_[pos_] > '9') {
            err = "Malformed JSON number";
            return false;
        }
        if (src_[pos_] == '0') {
            ++pos_;
        } else {
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') ++pos_;
        }
        if (pos_ < src_.size() && src_[pos_] == '.') {
            ++pos_;
            if (pos_ >= src_.size() || src_[pos_] < '0' || src_[pos_] > '9') {
                err = "Malformed fractional part in JSON number";
                return false;
            }
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') ++pos_;
        }
        if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) ++pos_;
            if (pos_ >= src_.size() || src_[pos_] < '0' || src_[pos_] > '9') {
                err = "Malformed exponent in JSON number";
                return false;
            }
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') ++pos_;
        }

        const std::string token(src_.substr(start, pos_ - start));
        char* endPtr = nullptr;
        const double value = std::strtod(token.c_str(), &endPtr);
        if (endPtr != token.c_str() + token.size() || !std::isfinite(value)) {
            err = "Out-of-range JSON number";
            return false;
        }
        out = JsonValue(value);
        return true;
    }

    bool ParseArray(int depth, JsonValue& out, std::string& err) noexcept {
        ++pos_; // skip '['
        JsonValue::Array arr;
        SkipWs();
        if (pos_ < src_.size() && src_[pos_] == ']') {
            ++pos_;
            out = JsonValue(std::move(arr));
            return true;
        }
        while (true) {
            JsonValue elem;
            if (!ParseValue(depth, elem, err)) return false;
            arr.push_back(std::move(elem));
            SkipWs();
            if (pos_ >= src_.size()) {
                err = "Unterminated JSON array";
                return false;
            }
            if (src_[pos_] == ']') {
                ++pos_;
                out = JsonValue(std::move(arr));
                return true;
            }
            if (src_[pos_] != ',') {
                err = "Expected ',' or ']' in JSON array";
                return false;
            }
            ++pos_;
        }
    }

    bool ParseObject(int depth, JsonValue& out, std::string& err) noexcept {
        ++pos_; // skip '{'
        JsonValue::Object obj;
        SkipWs();
        if (pos_ < src_.size() && src_[pos_] == '}') {
            ++pos_;
            out = JsonValue(std::move(obj));
            return true;
        }
        while (true) {
            SkipWs();
            if (pos_ >= src_.size() || src_[pos_] != '"') {
                err = "Expected string key in JSON object";
                return false;
            }
            auto key = ParseString(err);
            if (!key.has_value()) return false;
            SkipWs();
            if (pos_ >= src_.size() || src_[pos_] != ':') {
                err = "Expected ':' after JSON object key";
                return false;
            }
            ++pos_;
            JsonValue val;
            if (!ParseValue(depth, val, err)) return false;
            obj[std::move(*key)] = std::move(val);
            SkipWs();
            if (pos_ >= src_.size()) {
                err = "Unterminated JSON object";
                return false;
            }
            if (src_[pos_] == '}') {
                ++pos_;
                out = JsonValue(std::move(obj));
                return true;
            }
            if (src_[pos_] != ',') {
                err = "Expected ',' or '}' in JSON object";
                return false;
            }
            ++pos_;
        }
    }

    std::string_view src_;
    std::size_t pos_{0};
};

void EscapeJsonString(const std::string& s, std::ostringstream& out) {
    out << '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20u) {
                    char buf[7]{};
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out << buf;
                } else {
                    out << static_cast<char>(c);
                }
                break;
        }
    }
    out << '"';
}

void DumpRecursive(const JsonValue& v, int indent, int currentDepth, std::ostringstream& out) {
    if (v.IsNull()) {
        out << "null";
        return;
    }
    if (v.IsBool()) {
        out << (v.AsBool() ? "true" : "false");
        return;
    }
    if (v.IsNumber()) {
        const double d = v.AsDouble();
        if (!std::isfinite(d)) {
            out << "0";
            return;
        }
        const double rounded = std::round(d);
        if (std::abs(d - rounded) < 1e-9 && std::abs(d) < 9.0e15) {
            out << static_cast<std::int64_t>(rounded);
        } else {
            char buf[64]{};
            std::snprintf(buf, sizeof(buf), "%.6g", d);
            out << buf;
        }
        return;
    }
    if (v.IsString()) {
        EscapeJsonString(v.AsString(), out);
        return;
    }
    if (const auto* arr = v.AsArrayPtr()) {
        if (arr->empty()) {
            out << "[]";
            return;
        }
        out << '[';
        for (std::size_t i = 0; i < arr->size(); ++i) {
            if (indent > 0) {
                out << '\n' << std::string(static_cast<std::size_t>((currentDepth + 1) * indent), ' ');
            }
            DumpRecursive((*arr)[i], indent, currentDepth + 1, out);
            if (i + 1 < arr->size()) out << ',';
        }
        if (indent > 0) {
            out << '\n' << std::string(static_cast<std::size_t>(currentDepth * indent), ' ');
        }
        out << ']';
        return;
    }
    if (const auto* obj = v.AsObjectPtr()) {
        if (obj->empty()) {
            out << "{}";
            return;
        }
        out << '{';
        std::size_t idx = 0;
        for (const auto& [k, val] : *obj) {
            if (indent > 0) {
                out << '\n' << std::string(static_cast<std::size_t>((currentDepth + 1) * indent), ' ');
            }
            EscapeJsonString(k, out);
            out << (indent > 0 ? ": " : ":");
            DumpRecursive(val, indent, currentDepth + 1, out);
            if (++idx < obj->size()) out << ',';
        }
        if (indent > 0) {
            out << '\n' << std::string(static_cast<std::size_t>(currentDepth * indent), ' ');
        }
        out << '}';
    }
}

} // namespace

bool JsonValue::AsBool(bool fallback) const noexcept {
    if (const auto* p = std::get_if<bool>(&storage_)) return *p;
    return fallback;
}

double JsonValue::AsDouble(double fallback) const noexcept {
    if (const auto* p = std::get_if<double>(&storage_)) return *p;
    return fallback;
}

float JsonValue::AsFloat(float fallback) const noexcept {
    if (const auto* p = std::get_if<double>(&storage_)) return static_cast<float>(*p);
    return fallback;
}

std::int64_t JsonValue::AsInt64(std::int64_t fallback) const noexcept {
    if (const auto* p = std::get_if<double>(&storage_)) return static_cast<std::int64_t>(std::llround(*p));
    return fallback;
}

std::uint32_t JsonValue::AsUInt32(std::uint32_t fallback) const noexcept {
    if (const auto* p = std::get_if<double>(&storage_)) {
        if (*p < 0.0) return fallback;
        return static_cast<std::uint32_t>(std::llround(*p));
    }
    return fallback;
}

std::string JsonValue::AsString(std::string fallback) const {
    if (const auto* p = std::get_if<std::string>(&storage_)) return *p;
    return fallback;
}

const JsonValue::Array* JsonValue::AsArrayPtr() const noexcept {
    return std::get_if<Array>(&storage_);
}

const JsonValue::Object* JsonValue::AsObjectPtr() const noexcept {
    return std::get_if<Object>(&storage_);
}

JsonValue::Object& JsonValue::EnsureObject() {
    if (!std::holds_alternative<Object>(storage_)) {
        storage_ = Object{};
    }
    return std::get<Object>(storage_);
}

const JsonValue* JsonValue::Find(std::string_view key) const noexcept {
    const auto* obj = AsObjectPtr();
    if (!obj) return nullptr;
    auto it = obj->find(key);
    return (it != obj->end()) ? &it->second : nullptr;
}

std::optional<JsonValue> JsonValue::Parse(std::string_view input, std::string* errorOut) noexcept {
    try {
        std::string err;
        Parser parser(input);
        JsonValue root;
        if (!parser.ParseDocument(root, err)) {
            if (errorOut != nullptr) {
                *errorOut = std::move(err);
            }
            return std::nullopt;
        }
        return root;
    } catch (...) {
        if (errorOut != nullptr) {
            *errorOut = "Unhandled allocation error while parsing JSON";
        }
        return std::nullopt;
    }
}

std::string JsonValue::Dump(int indentSpaces) const {
    std::ostringstream out;
    DumpRecursive(*this, indentSpaces, 0, out);
    if (indentSpaces > 0) out << '\n';
    return out.str();
}

} // namespace aura::persistence
