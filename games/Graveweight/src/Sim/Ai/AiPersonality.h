#pragma once

// Immutable shared behavioral preferences. Runtime knowledge stays on the enemy blackboard.
// Trait values are 0-1 preferences, never combat or movement bonuses.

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
                                       1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    const char* Identity = "Creature";
    f32 Aggression = 0.50f;
    f32 Courage = 0.50f;
    f32 Greed = 0.00f;
    f32 Patience = 0.50f;
    f32 Mobility = 0.50f;
    f32 SelfPreservation = 0.50f;
    f32 OpeningExploitation = 0.50f;
    bool FearDrivenRetreat = false;
    f32 RetreatEnterThreshold = 1.0f;
    f32 RetreatExitThreshold = 0.0f;
};

[[nodiscard]] const AiPersonality& GetAiPersonality(EntityKind kind);

} // namespace Graveweight
