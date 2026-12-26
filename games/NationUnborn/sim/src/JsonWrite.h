#pragma once

// Minimal JSON writer used only by NationUnborn serializers. Not a public header.

#include <string>
#include <string_view>
#include <vector>

#include "NationUnborn/Types.h"

namespace NationUnborn {

class JsonWriter {
public:
    void BeginObject();
    void EndObject();
    void BeginArray();
    void EndArray();
    void Key(std::string_view key);
    void String(std::string_view value);
    void I32(i32 value);
    void U64(u64 value);
    void Bool(bool value);

    [[nodiscard]] const std::string& Str() const { return m_Out; }

private:
    void Prefix();
    void Indent();

    std::string m_Out;
    std::vector<bool> m_First;
    std::vector<bool> m_Object;
    bool m_AfterKey = false;
};

[[nodiscard]] bool WriteFileToString(const std::string& path, std::string_view text,
                                     std::string& error);

} // namespace NationUnborn
