#include "NationUnborn/Hash.h"

#include <cstdio>

namespace NationUnborn {

void HashWriter::Bytes(std::string_view bytes)
{
    for (const unsigned char b_ : bytes) {
        m_Hash ^= static_cast<ContentHash>(b_);
        m_Hash *= kFnv1a64Prime;
    }
}

void HashWriter::Text(std::string_view text)
{
    I32(static_cast<i32>(text.size()));
    Bytes(text);
    Bytes("|");
}

void HashWriter::I32(i32 value)
{
    char buf_[16];
    const int n_ = std::snprintf(buf_, sizeof(buf_), "%d", value);
    if (n_ > 0)
        Bytes(std::string_view(buf_, static_cast<std::size_t>(n_)));
    Bytes(",");
}

void HashWriter::U64(u64 value)
{
    char buf_[32];
    const int n_ =
        std::snprintf(buf_, sizeof(buf_), "%llu", static_cast<unsigned long long>(value));
    if (n_ > 0)
        Bytes(std::string_view(buf_, static_cast<std::size_t>(n_)));
    Bytes(",");
}

void HashWriter::Bool(bool value)
{
    Bytes(value ? "1" : "0");
    Bytes(",");
}

ContentHash HashBytes(std::string_view bytes)
{
    HashWriter writer_;
    writer_.Bytes(bytes);
    return writer_.Finish();
}

std::string FormatContentHash(ContentHash hash)
{
    char buf_[17];
    std::snprintf(buf_, sizeof(buf_), "%016llx", static_cast<unsigned long long>(hash));
    return std::string(buf_);
}

bool ParseContentHash(std::string_view text, ContentHash& hash)
{
    if (text.size() != 16)
        return false;
    ContentHash value_ = 0;
    for (const char ch_ : text) {
        value_ <<= 4;
        if (ch_ >= '0' && ch_ <= '9')
            value_ |= static_cast<ContentHash>(ch_ - '0');
        else if (ch_ >= 'a' && ch_ <= 'f')
            value_ |= static_cast<ContentHash>(ch_ - 'a' + 10);
        else if (ch_ >= 'A' && ch_ <= 'F')
            value_ |= static_cast<ContentHash>(ch_ - 'A' + 10);
        else
            return false;
    }
    hash = value_;
    return true;
}

} // namespace NationUnborn
