#include "JsonWrite.h"

#include <fstream>

namespace NationUnborn {

void JsonWriter::Indent()
{
    for (std::size_t i_ = 0; i_ < m_First.size(); ++i_)
        m_Out += "  ";
}

void JsonWriter::Prefix()
{
    if (m_AfterKey) {
        m_AfterKey = false;
        return;
    }
    if (m_First.empty())
        return;
    if (!m_First.back())
        m_Out += ",\n";
    else {
        if (!m_Out.empty())
            m_Out += "\n";
        m_First.back() = false;
    }
    Indent();
}

void JsonWriter::BeginObject()
{
    Prefix();
    m_Out += "{";
    m_First.push_back(true);
    m_Object.push_back(true);
}

void JsonWriter::EndObject()
{
    if (!m_First.empty() && !m_First.back()) {
        m_Out += "\n";
        m_First.pop_back();
        m_Object.pop_back();
        Indent();
    } else if (!m_First.empty()) {
        m_First.pop_back();
        m_Object.pop_back();
    }
    m_Out += "}";
}

void JsonWriter::BeginArray()
{
    Prefix();
    m_Out += "[";
    m_First.push_back(true);
    m_Object.push_back(false);
}

void JsonWriter::EndArray()
{
    if (!m_First.empty() && !m_First.back()) {
        m_Out += "\n";
        m_First.pop_back();
        m_Object.pop_back();
        Indent();
    } else if (!m_First.empty()) {
        m_First.pop_back();
        m_Object.pop_back();
    }
    m_Out += "]";
}

void JsonWriter::Key(std::string_view key)
{
    Prefix();
    m_Out += "\"";
    m_Out += key;
    m_Out += "\": ";
    m_AfterKey = true;
}

void JsonWriter::String(std::string_view value)
{
    Prefix();
    m_Out += "\"";
    for (const char ch_ : value) {
        switch (ch_) {
        case '"':
            m_Out += "\\\"";
            break;
        case '\\':
            m_Out += "\\\\";
            break;
        case '\n':
            m_Out += "\\n";
            break;
        default:
            m_Out += ch_;
            break;
        }
    }
    m_Out += "\"";
}

void JsonWriter::I32(i32 value)
{
    Prefix();
    m_Out += std::to_string(value);
}

void JsonWriter::U64(u64 value)
{
    Prefix();
    m_Out += std::to_string(value);
}

void JsonWriter::Bool(bool value)
{
    Prefix();
    m_Out += value ? "true" : "false";
}

bool WriteFileToString(const std::string& path, std::string_view text, std::string& error)
{
    std::ofstream out_(path, std::ios::binary);
    if (!out_) {
        error = "failed to write " + path;
        return false;
    }
    out_ << text;
    if (!out_) {
        error = "failed to write " + path;
        return false;
    }
    return true;
}

} // namespace NationUnborn
