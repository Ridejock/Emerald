#pragma once

// Deterministic FNV-1a 64-bit content hashing. Used for rules and scenario
// identity in M1+ replay metadata. Independent of JSON key order and whitespace.

#include <string>
#include <string_view>

#include "NationUnborn/Types.h"

namespace NationUnborn {

inline constexpr ContentHash kFnv1a64Offset = 14695981039346656037ULL;
inline constexpr ContentHash kFnv1a64Prime = 1099511628211ULL;

class HashWriter {
public:
    void Bytes(std::string_view bytes);
    void Text(std::string_view text);
    void I32(i32 value);
    void U64(u64 value);
    void Bool(bool value);

    [[nodiscard]] ContentHash Finish() const { return m_Hash; }

private:
    ContentHash m_Hash = kFnv1a64Offset;
};

[[nodiscard]] ContentHash HashBytes(std::string_view bytes);
[[nodiscard]] std::string FormatContentHash(ContentHash hash);
[[nodiscard]] bool ParseContentHash(std::string_view text, ContentHash& hash);

} // namespace NationUnborn
