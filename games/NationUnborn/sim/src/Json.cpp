#include "Json.h"

#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>

namespace NationUnborn {

const JsonValue* JsonValue::Find(std::string_view key) const
{
    if (m_Kind != JsonKind::Object)
        return nullptr;
    const auto it_ = m_Object.find(std::string(key));
    if (it_ == m_Object.end())
        return nullptr;
    return &it_->second;
}

namespace {

class Parser {
public:
    explicit Parser(std::string_view text) : m_Text(text) {}

    JsonParseResult Run()
    {
        JsonParseResult result_;
        Skip();
        if (!ParseValue(result_.m_Value)) {
            result_.m_Error = m_Error;
            return result_;
        }
        Skip();
        if (m_Pos != m_Text.size()) {
            result_.m_Error = "trailing characters after JSON value";
            return result_;
        }
        result_.m_Ok = true;
        return result_;
    }

private:
    void Skip()
    {
        while (m_Pos < m_Text.size() &&
               std::isspace(static_cast<unsigned char>(m_Text[m_Pos])) != 0)
            ++m_Pos;
    }

    bool Fail(const char* message)
    {
        if (m_Error.empty())
            m_Error = std::string(message) + " at offset " + std::to_string(m_Pos);
        return false;
    }

    bool ParseValue(JsonValue& out)
    {
        Skip();
        if (m_Pos >= m_Text.size())
            return Fail("unexpected end of JSON");
        const char c_ = m_Text[m_Pos];
        if (c_ == '{')
            return ParseObject(out);
        if (c_ == '[')
            return ParseArray(out);
        if (c_ == '"')
            return ParseString(out);
        if (c_ == 't' || c_ == 'f')
            return ParseBool(out);
        if (c_ == 'n')
            return ParseNull(out);
        if (c_ == '-' || std::isdigit(static_cast<unsigned char>(c_)) != 0)
            return ParseNumber(out);
        return Fail("unexpected character");
    }

    bool ParseObject(JsonValue& out)
    {
        out = JsonValue{};
        out.m_Kind = JsonKind::Object;
        ++m_Pos;
        Skip();
        if (m_Pos < m_Text.size() && m_Text[m_Pos] == '}') {
            ++m_Pos;
            return true;
        }
        while (true) {
            Skip();
            JsonValue key_;
            if (!ParseString(key_))
                return false;
            Skip();
            if (m_Pos >= m_Text.size() || m_Text[m_Pos] != ':')
                return Fail("expected ':' in object");
            ++m_Pos;
            JsonValue value_;
            if (!ParseValue(value_))
                return false;
            if (out.m_Object.contains(key_.m_String))
                return Fail("duplicate object key");
            out.m_Object.emplace(key_.m_String, std::move(value_));
            Skip();
            if (m_Pos >= m_Text.size())
                return Fail("unterminated object");
            if (m_Text[m_Pos] == ',') {
                ++m_Pos;
                continue;
            }
            if (m_Text[m_Pos] == '}') {
                ++m_Pos;
                return true;
            }
            return Fail("expected ',' or '}' in object");
        }
    }

    bool ParseArray(JsonValue& out)
    {
        out = JsonValue{};
        out.m_Kind = JsonKind::Array;
        ++m_Pos;
        Skip();
        if (m_Pos < m_Text.size() && m_Text[m_Pos] == ']') {
            ++m_Pos;
            return true;
        }
        while (true) {
            JsonValue value_;
            if (!ParseValue(value_))
                return false;
            out.m_Array.push_back(std::move(value_));
            Skip();
            if (m_Pos >= m_Text.size())
                return Fail("unterminated array");
            if (m_Text[m_Pos] == ',') {
                ++m_Pos;
                continue;
            }
            if (m_Text[m_Pos] == ']') {
                ++m_Pos;
                return true;
            }
            return Fail("expected ',' or ']' in array");
        }
    }

    bool ParseString(JsonValue& out)
    {
        if (m_Pos >= m_Text.size() || m_Text[m_Pos] != '"')
            return Fail("expected string");
        ++m_Pos;
        std::string text_;
        while (m_Pos < m_Text.size()) {
            const char c_ = m_Text[m_Pos++];
            if (c_ == '"') {
                out = JsonValue{};
                out.m_Kind = JsonKind::String;
                out.m_String = std::move(text_);
                return true;
            }
            if (static_cast<unsigned char>(c_) < 0x20)
                return Fail("unescaped control character in string");
            if (c_ != '\\') {
                text_.push_back(c_);
                continue;
            }
            if (m_Pos >= m_Text.size())
                return Fail("unterminated escape");
            const char e_ = m_Text[m_Pos++];
            switch (e_) {
            case '"':
            case '\\':
            case '/':
                text_.push_back(e_);
                break;
            case 'b':
                text_.push_back('\b');
                break;
            case 'f':
                text_.push_back('\f');
                break;
            case 'n':
                text_.push_back('\n');
                break;
            case 'r':
                text_.push_back('\r');
                break;
            case 't':
                text_.push_back('\t');
                break;
            case 'u': {
                if (m_Pos + 4 > m_Text.size())
                    return Fail("truncated unicode escape");
                unsigned code_ = 0;
                for (int i_ = 0; i_ < 4; ++i_) {
                    const char h_ = m_Text[m_Pos++];
                    code_ <<= 4;
                    if (h_ >= '0' && h_ <= '9')
                        code_ += static_cast<unsigned>(h_ - '0');
                    else if (h_ >= 'a' && h_ <= 'f')
                        code_ += static_cast<unsigned>(h_ - 'a' + 10);
                    else if (h_ >= 'A' && h_ <= 'F')
                        code_ += static_cast<unsigned>(h_ - 'A' + 10);
                    else
                        return Fail("invalid unicode escape");
                }
                if (code_ <= 0x7F) {
                    text_.push_back(static_cast<char>(code_));
                } else if (code_ <= 0x7FF) {
                    text_.push_back(static_cast<char>(0xC0 | (code_ >> 6)));
                    text_.push_back(static_cast<char>(0x80 | (code_ & 0x3F)));
                } else {
                    text_.push_back(static_cast<char>(0xE0 | (code_ >> 12)));
                    text_.push_back(static_cast<char>(0x80 | ((code_ >> 6) & 0x3F)));
                    text_.push_back(static_cast<char>(0x80 | (code_ & 0x3F)));
                }
                break;
            }
            default:
                return Fail("invalid escape");
            }
        }
        return Fail("unterminated string");
    }

    bool ParseBool(JsonValue& out)
    {
        if (m_Text.substr(m_Pos, 4) == "true") {
            m_Pos += 4;
            out = JsonValue{};
            out.m_Kind = JsonKind::Bool;
            out.m_Bool = true;
            return true;
        }
        if (m_Text.substr(m_Pos, 5) == "false") {
            m_Pos += 5;
            out = JsonValue{};
            out.m_Kind = JsonKind::Bool;
            out.m_Bool = false;
            return true;
        }
        return Fail("invalid boolean");
    }

    bool ParseNull(JsonValue& out)
    {
        if (m_Text.substr(m_Pos, 4) != "null")
            return Fail("invalid null");
        m_Pos += 4;
        out = JsonValue{};
        out.m_Kind = JsonKind::Null;
        return true;
    }

    bool ParseNumber(JsonValue& out)
    {
        const std::size_t start_ = m_Pos;
        if (m_Text[m_Pos] == '-')
            ++m_Pos;
        if (m_Pos >= m_Text.size() || std::isdigit(static_cast<unsigned char>(m_Text[m_Pos])) == 0)
            return Fail("invalid number");
        const bool leadingZero_ = m_Text[m_Pos] == '0';
        ++m_Pos;
        if (!leadingZero_) {
            while (m_Pos < m_Text.size() &&
                   std::isdigit(static_cast<unsigned char>(m_Text[m_Pos])) != 0)
                ++m_Pos;
        } else if (m_Pos < m_Text.size() &&
                   std::isdigit(static_cast<unsigned char>(m_Text[m_Pos])) != 0) {
            return Fail("leading zero in number");
        }
        bool integer_ = true;
        if (m_Pos < m_Text.size() && m_Text[m_Pos] == '.') {
            integer_ = false;
            ++m_Pos;
            if (m_Pos >= m_Text.size() ||
                std::isdigit(static_cast<unsigned char>(m_Text[m_Pos])) == 0)
                return Fail("invalid fraction");
            while (m_Pos < m_Text.size() &&
                   std::isdigit(static_cast<unsigned char>(m_Text[m_Pos])) != 0)
                ++m_Pos;
        }
        if (m_Pos < m_Text.size() && (m_Text[m_Pos] == 'e' || m_Text[m_Pos] == 'E')) {
            integer_ = false;
            ++m_Pos;
            if (m_Pos < m_Text.size() && (m_Text[m_Pos] == '+' || m_Text[m_Pos] == '-'))
                ++m_Pos;
            if (m_Pos >= m_Text.size() ||
                std::isdigit(static_cast<unsigned char>(m_Text[m_Pos])) == 0)
                return Fail("invalid exponent");
            while (m_Pos < m_Text.size() &&
                   std::isdigit(static_cast<unsigned char>(m_Text[m_Pos])) != 0)
                ++m_Pos;
        }
        const std::string token_(m_Text.substr(start_, m_Pos - start_));
        out = JsonValue{};
        out.m_Kind = JsonKind::Number;
        try {
            out.m_Number = std::stod(token_);
            if (integer_) {
                std::size_t idx_ = 0;
                out.m_Integer = std::stoll(token_, &idx_);
                out.m_IsInteger = idx_ == token_.size();
            }
        } catch (...) {
            return Fail("number out of range");
        }
        if (!std::isfinite(out.m_Number))
            return Fail("non-finite number");
        return true;
    }

    std::string_view m_Text;
    std::size_t m_Pos = 0;
    std::string m_Error;
};

} // namespace

JsonParseResult ParseJson(std::string_view text)
{
    Parser parser_(text);
    return parser_.Run();
}

std::string ReadFileToString(const std::string& path, std::string& error)
{
    std::ifstream in_(path, std::ios::binary);
    if (!in_) {
        error = "could not open file: " + path;
        return {};
    }
    std::ostringstream out_;
    out_ << in_.rdbuf();
    return out_.str();
}

} // namespace NationUnborn
