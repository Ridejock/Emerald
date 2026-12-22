#pragma once

// Self-contained SplitMix64. Integer-only so the same seed yields the same stream on every
// platform. Graveweight generation must not call std::rand or <random> distributions.

#include <Emerald/Core/Defines.h>

namespace Graveweight {

class Rng {
public:
    explicit Rng(u64 seed) : m_State(seed) {}

    [[nodiscard]] u64 NextU64()
    {
        m_State += 0x9E3779B97F4A7C15ULL;
        u64 z_ = m_State;
        z_ = (z_ ^ (z_ >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z_ = (z_ ^ (z_ >> 27)) * 0x94D049BB133111EBULL;
        return z_ ^ (z_ >> 31);
    }

    [[nodiscard]] u32 NextU32() { return static_cast<u32>(NextU64() >> 32); }

    // Inclusive range. Empty or inverted ranges return minValue.
    [[nodiscard]] i32 NextI32(i32 minValue, i32 maxValue)
    {
        if (maxValue <= minValue)
            return minValue;
        const u32 span_ = static_cast<u32>(maxValue - minValue) + 1u;
        return minValue + static_cast<i32>(NextU32() % span_);
    }

    [[nodiscard]] bool NextBool() { return (NextU32() & 1u) != 0u; }

    [[nodiscard]] u64 GetState() const { return m_State; }

private:
    u64 m_State = 0;
};

[[nodiscard]] inline u64 MixSeed(u64 seed, u64 salt)
{
    Rng rng_(seed ^ (salt + 0x9E3779B97F4A7C15ULL));
    return rng_.NextU64();
}

} // namespace Graveweight
