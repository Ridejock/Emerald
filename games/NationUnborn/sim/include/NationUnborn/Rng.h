#pragma once

// Deterministic SplitMix64 stream. Authoritative draws use serialized 64-bit
// state only. Presentation randomness does not belong in the simulation.

#include "NationUnborn/Types.h"

namespace NationUnborn {

[[nodiscard]] u64 SplitMix64Next(u64& state);
[[nodiscard]] i32 DrawInclusive(u64& state, i32 minValue, i32 maxValue);

} // namespace NationUnborn
