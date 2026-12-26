#pragma once

// Shared JSON field readers for rules and scenario loaders. Private to sim/src.

#include <string>
#include <string_view>

#include "Json.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Types.h"
#include "NationUnborn/Validation.h"

namespace NationUnborn {

class JsonReader {
public:
    explicit JsonReader(ValidationReport& report) : m_Report(report) {}

    void Fail(std::string path, std::string code, std::string message)
    {
        m_Report.Add(std::move(path), std::move(code), std::move(message));
    }

    [[nodiscard]] const JsonValue* RequireObject(const JsonValue& value, const std::string& path);
    [[nodiscard]] const JsonValue* RequireField(const JsonValue& object, const char* key,
                                                const std::string& path);
    bool RejectUnknown(const JsonValue& object, const char* const* allowed, int allowedCount,
                       const std::string& path);

    bool ReadI32(const JsonValue& object, const char* key, const std::string& path, i32& out,
                 bool required);
    bool ReadU64(const JsonValue& object, const char* key, const std::string& path, u64& out,
                 bool required);
    bool ReadBool(const JsonValue& object, const char* key, const std::string& path, bool& out,
                  bool required);
    bool ReadString(const JsonValue& object, const char* key, const std::string& path,
                    std::string& out, bool required);
    bool ReadHex(const JsonValue& object, const char* key, const std::string& path, Hex& out,
                 bool required);

private:
    ValidationReport& m_Report;
};

} // namespace NationUnborn
