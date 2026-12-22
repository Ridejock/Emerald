#pragma once

// Read-only AI Inspector snapshot. Capturing this view never writes simulation state.

#include "Sim/Ai/AiCombat.h"
#include "Sim/Ai/AiPersonality.h"
#include "Sim/Ai/AiRuntime.h"
#include "Sim/Entity.h"

namespace Graveweight {

struct AiInspectorSnapshot {
    bool Valid = false;
    u32 EntityId = 0;
    EntityKind Kind = EntityKind::Skeleton;
    EnemyAiState Behavior = EnemyAiState::Idle;
    AwarenessState Awareness = AwarenessState::Unaware;
    StimulusKind LastStimulus = StimulusKind::None;
    u32 TargetId = kAiNoTarget;
    bool HasTarget = false;
    bool SeesTarget = false;
    bool VisualContact = false;
    f32 Health = 0.0f;
    f32 MaxHealth = 0.0f;
    f32 Stamina = 0.0f;
    f32 MaxStamina = 0.0f;
    f32 Encumbrance = 0.0f;
    f32 CarryCapacity = 0.0f;
    f32 CommitmentRemaining = 0.0f;
    f32 LastObservationAge = -1.0f;
    f32 AwarenessMeter = 0.0f;
    f32 MemoryRemaining = 0.0f;
    f32 SearchRemaining = 0.0f;
    f32 DecisionCooldown = 0.0f;
    u32 LastDecisionTick = 0;
    u32 DecisionCount = 0;
    i32 DecisionPhase = 0;
    i32 LostTargetTicks = 0;
    bool CombatCommitted = false;
    bool Dormant = false;
    bool Alive = false;
    bool HasLastKnownTarget = false;
    bool HasSearchDestination = false;
    ItemId EquippedWeapon = ItemId::None;
    Emerald::Vec2 Position{};
    Emerald::Vec2 Facing{1.0f, 0.0f};
    Emerald::Vec2 LastKnownTarget{};
    Emerald::Vec2 HomeLocation{};
    Emerald::Vec2 SearchDestination{};
    Emerald::Vec2 LastHeardPosition{};
    f32 VisionRange = 0.0f;
    f32 FieldOfViewDeg = 0.0f;
    f32 ProximityRange = 0.0f;
    f32 TargetDistance = 0.0f;
    f32 PreferredMin = 0.0f;
    f32 PreferredIdeal = 0.0f;
    f32 PreferredMax = 0.0f;
    f32 ApproachThreshold = 0.0f;
    f32 ReactionDelayRemaining = 0.0f;
    f32 StaminaPercent = 0.0f;
    ObservedTargetState ObservedTarget = ObservedTargetState::LostContact;
    AttackId SelectedAttack = AttackId::UnarmedLight;
    const char* SelectedAttackName = "";
    const char* ArmorStage = "";
    i32 AttackCount = 0;
    bool HasCombatDestination = false;
    Emerald::Vec2 CombatDestination{};
    Emerald::Vec2 RepositionCandidates[kAiRepositionCandidateCount]{};
    bool RepositionValid[kAiRepositionCandidateCount]{};
    const char* PersonalityName = "";
    const char* PersonalityIdentity = "";
    f32 Aggression = 0.0f;
    f32 Courage = 0.0f;
    f32 Greed = 0.0f;
    f32 Patience = 0.0f;
    f32 Mobility = 0.0f;
    f32 SelfPreservation = 0.0f;
    f32 OpeningExploitation = 0.0f;
    f32 Danger = 0.0f;
    f32 RecentDamage = 0.0f;
    f32 StaminaThreat = 0.0f;
    f32 StaminaDanger = 0.0f;
    bool Exhausted = false;
    f32 RetreatEnterThreshold = 1.0f;
    f32 RetreatExitThreshold = 0.0f;
    f32 RetreatElapsed = 0.0f;
    f32 ReengageCooldownRemaining = 0.0f;
    bool FearDrivenRetreat = false;
    bool RetreatLatched = false;
    bool RetreatCornered = false;
    bool HasRetreatDestination = false;
    Emerald::Vec2 RetreatDestination{};
    AiCandidateEval Candidates[kAiBehaviorCount]{};
    AttackCandidateEval AttackCandidates[kAiMaxAttacks]{};
};

} // namespace Graveweight
