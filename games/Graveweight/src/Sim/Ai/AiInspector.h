#pragma once

// Read-only AI Inspector snapshot. Capturing this view never writes simulation state.

#include "Sim/Ai/AiRuntime.h"
#include "Sim/Entity.h"

namespace Graveweight {

struct AiInspectorSnapshot {
    bool Valid = false;
    u32 EntityId = 0;
    EntityKind Kind = EntityKind::Skeleton;
    EnemyAiState Behavior = EnemyAiState::Idle;
    u32 TargetId = kAiNoTarget;
    bool HasTarget = false;
    bool SeesTarget = false;
    f32 Health = 0.0f;
    f32 MaxHealth = 0.0f;
    f32 Stamina = 0.0f;
    f32 MaxStamina = 0.0f;
    f32 Encumbrance = 0.0f;
    f32 CarryCapacity = 0.0f;
    f32 CommitmentRemaining = 0.0f;
    f32 LastObservationAge = -1.0f;
    f32 DecisionCooldown = 0.0f;
    u32 LastDecisionTick = 0;
    u32 DecisionCount = 0;
    i32 DecisionPhase = 0;
    i32 LostTargetTicks = 0;
    bool CombatCommitted = false;
    bool Dormant = false;
    bool Alive = false;
    ItemId EquippedWeapon = ItemId::None;
    Emerald::Vec2 Position{};
    Emerald::Vec2 LastKnownTarget{};
    Emerald::Vec2 HomeLocation{};
    AiCandidateEval Candidates[kAiBehaviorCount]{};
};

} // namespace Graveweight
