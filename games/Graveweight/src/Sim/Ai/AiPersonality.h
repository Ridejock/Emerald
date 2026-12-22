#pragma once

// Immutable shared behavioral preferences. Runtime knowledge stays on the enemy blackboard.

#include "Sim/Ai/AiTypes.h"
#include "Sim/Entity.h"

namespace Graveweight {

struct AiPersonality {
    EntityKind Kind = EntityKind::Skeleton;
    const char* Name = "SKELETON";
    bool SeeksLoot = false;
    bool UsesHeavyAttack = false;
    bool RecoversAtHalfStamina = false;
    f32 ScoreBias[kAiBehaviorCount] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                                       1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
};

[[nodiscard]] const AiPersonality& GetAiPersonality(EntityKind kind);

} // namespace Graveweight
