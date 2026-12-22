#pragma once

// Per-enemy knowledge. Own vitals are exact. Other creatures and loot appear only after
// perception writes them; the blackboard never reads hidden world state on its own.

#include <Emerald/Math/Vec2.h>

#include "Sim/Ai/AiTypes.h"
#include "Sim/Items.h"

namespace Graveweight {

struct AiBlackboard {
    u32 SelfId = 0;
    u32 TargetId = kAiNoTarget;
    Emerald::Vec2 LastKnownTarget{};
    Emerald::Vec2 HomeLocation{};
    Emerald::Vec2 NearbyLootPosition{};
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
    ItemId EquippedWeapon = ItemId::None;
    EnemyAiState CurrentBehavior = EnemyAiState::Idle;
    i32 LostTargetTicks = 0;
    bool HasTarget = false;
    bool SeesTarget = false;
    bool HearsNoise = false;
    bool HasLastKnownTarget = false;
    bool HasNearbyLoot = false;
    bool CarryingLoot = false;
    bool TargetAlive = false;
    bool CombatBusy = false;
    bool AttackReady = false;
    bool CanAffordAttack = false;
    bool IntendedAttackUnaffordable = false;
    bool Dormant = false;
    bool Alive = true;
};

} // namespace Graveweight
