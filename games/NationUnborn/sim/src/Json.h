#pragma once

// Minimal JSON reader used only by NationUnborn loaders. Not a public header.

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace NationUnborn {

enum class JsonKind { Null, Bool, Number, String, Array, Object };

struct JsonValue {
    JsonKind m_Kind = JsonKind::Null;
    bool m_Bool = false;
    double m_Number = 0.0;
    bool m_IsInteger = false;
    std::int64_t m_Integer = 0;
    std::string m_String;
    std::vector<JsonValue> m_Array;
    std::map<std::string, JsonValue> m_Object;

    [[nodiscard]] bool IsNull() const { return m_Kind == JsonKind::Null; }
    [[nodiscard]] bool IsBool() const { return m_Kind == JsonKind::Bool; }
    [[nodiscard]] bool IsNumber() const { return m_Kind == JsonKind::Number; }
    [[nodiscard]] bool IsString() const { return m_Kind == JsonKind::String; }
    [[nodiscard]] bool IsArray() const { return m_Kind == JsonKind::Array; }
    [[nodiscard]] bool IsObject() const { return m_Kind == JsonKind::Object; }
    [[nodiscard]] const JsonValue* Find(std::string_view key) const;
};

struct JsonParseResult {
    bool m_Ok = false;
    JsonValue m_Value{};
    std::string m_Error;
};

[[nodiscard]] JsonParseResult ParseJson(std::string_view text);
[[nodiscard]] std::string ReadFileToString(const std::string& path, std::string& error);

} // namespace NationUnborn
