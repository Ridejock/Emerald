#pragma once

// Per-enemy knowledge. Own vitals are exact. Other creatures and loot appear only after
// perception writes them; the blackboard never reads hidden world state on its own.

#include <Emerald/Math/Vec2.h>

#include "Sim/Ai/AiCombat.h"
#include "Sim/Ai/AiTypes.h"
#include "Sim/Items.h"

namespace Graveweight {

struct AiBlackboard {
    u32 SelfId = 0;
    u32 TargetId = kAiNoTarget;
    Emerald::Vec2 LastKnownTarget{};
    Emerald::Vec2 HomeLocation{};
    Emerald::Vec2 NearbyLootPosition{};
    Emerald::Vec2 SearchDestination{};
    Emerald::Vec2 LastHeardPosition{};
    f32 LastObservationTime = -1.0f;
    f32 Health = 0.0f;
    f32 MaxHealth = 0.0f;
    f32 Stamina = 0.0f;
    f32 MaxStamina = 0.0f;
    f32 Encumbrance = 0.0f;
    f32 CarryCapacity = 0.0f;
    f32 DistanceToTarget = 0.0f;
    f32 DistanceToHome = 0.0f;
    f32 DistanceToLoot = 0.0f;
    f32 AttackReach = 0.0f;
    f32 PreferredMin = 0.0f;
    f32 PreferredIdeal = 0.0f;
    f32 PreferredMax = 0.0f;
    f32 ApproachThreshold = 0.0f;
    f32 ReactionDelayRemaining = 0.0f;
    f32 AwarenessMeter = 0.0f;
    f32 ObservationAge = -1.0f;
    f32 MemoryRemaining = 0.0f;
    f32 SearchRemaining = 0.0f;
    f32 Danger = 0.0f;
    f32 RecentDamage = 0.0f;
    f32 RetreatEnterThreshold = 1.0f;
    f32 RetreatExitThreshold = 0.0f;
    f32 RetreatElapsed = 0.0f;
    f32 ReengageCooldownRemaining = 0.0f;
    ItemId EquippedWeapon = ItemId::None;
    EnemyAiState CurrentBehavior = EnemyAiState::Idle;
    AwarenessState Awareness = AwarenessState::Unaware;
    StimulusKind LastStimulus = StimulusKind::None;
    ObservedTargetState ObservedTarget = ObservedTargetState::LostContact;
    AttackId SelectedAttack = AttackId::UnarmedLight;
    i32 LostTargetTicks = 0;
    i32 MemoryRemainingTicks = 0;
    i32 SearchRemainingTicks = 0;
    bool HasTarget = false;
    bool SeesTarget = false;
    bool VisualContact = false;
    bool HearsNoise = false;
    bool HasLastKnownTarget = false;
    bool HasNearbyLoot = false;
    bool HasSearchDestination = false;
    bool CarryingLoot = false;
    bool TargetAlive = false;
    bool CombatBusy = false;
    bool AttackReady = false;
    bool CanAffordAttack = false;
    bool HasEligibleAttack = false;
    bool HasAttackCandidates = false;
    bool AttackPathClear = true;
    bool AttackAligned = true;
    bool TooClose = false;
    bool InPreferredRange = false;
    bool OutsideApproach = false;
    bool RepositionLimited = false;
    bool HasCombatDestination = false;
    bool IntendedAttackUnaffordable = false;
    bool Dormant = false;
    bool Alive = true;
    bool ConfirmedHostile = false;
    bool Exhausted = false;
    bool FearDrivenRetreat = false;
    bool RetreatLatched = false;
    bool RetreatCornered = false;
    bool HasRetreatDestination = false;
    bool HasPerceivedThreat = false;
    Emerald::Vec2 CombatDestination{};
    Emerald::Vec2 RetreatDestination{};
    Emerald::Vec2 PerceivedThreat{};
};

} // namespace Graveweight
