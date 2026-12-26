#include "NationUnborn/Rng.h"

namespace NationUnborn {

u64 SplitMix64Next(u64& state)
{
    state += 0x9e3779b97f4a7c15ULL;
    u64 z_ = state;
    z_ = (z_ ^ (z_ >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z_ = (z_ ^ (z_ >> 27)) * 0x94d049bb133111ebULL;
    return z_ ^ (z_ >> 31);
}

i32 DrawInclusive(u64& state, i32 minValue, i32 maxValue)
{
    if (maxValue < minValue)
        return minValue;
    const u64 span_ = static_cast<u64>(maxValue - minValue) + 1u;
    return minValue + static_cast<i32>(SplitMix64Next(state) % span_);
}

} // namespace NationUnborn
