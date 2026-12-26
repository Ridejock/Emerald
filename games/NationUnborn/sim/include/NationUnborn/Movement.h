#pragma once

// Integer movement, rotation, and reform durations from RulesProfile.
// Authoritative math uses basis points and round-up division only.

#include "NationUnborn/RulesProfile.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

[[nodiscard]] i32 FatigueMoveModifierBp(const RulesProfile& rules, i32 fatigue);
[[nodiscard]] i32 MoveDurationTicks(const RulesProfile& rules, Formation formation, Terrain dest,
                                    i32 fatigue);
[[nodiscard]] i32 RotateDurationTicks(const RulesProfile& rules, Formation formation,
                                      i32 fromFacing, i32 toFacing);
[[nodiscard]] i32 ReformDurationTicks(const RulesProfile& rules, Formation formation);

} // namespace NationUnborn
