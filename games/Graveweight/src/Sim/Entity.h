#pragma once

// Shared creature: player, skeleton and goblin all carry the same body, vitals, weight, combat,
// inventory and greed. Kind only selects presentation and AI, not a separate ruleset.

#include <vector>

#include "Sim/Ai/AiRuntime.h"
#include "Sim/Ai/AiTypes.h"
#include "Sim/Attacks.h"
#include "Sim/Combat.h"
#include "Sim/Inventory.h"
#include "Sim/Loot.h"
#include "Sim/Movement.h"
#include "Sim/Weight.h"

namespace Graveweight {

enum class EntityKind : u8 { Player, Skeleton, Goblin, Rat, Warden };
enum class CreaturePreset : u8 { Player, Rat, Goblin, Skeleton, ArmoredKnight, Ogre, IronWarden };

inline constexpr i32 kDetectTiles = 5;
inline constexpr i32 kCombatNoiseTiles = 3;
inline constexpr i32 kLostTargetTicks = 1440;
inline constexpr i32 kNavRefreshTicks = 30;

// Shared creature weight profile. Every creature uses the same fields; presets only fill data.
struct CreatureDef {
    CreaturePreset Preset = CreaturePreset::Player;
    const char* Name = "";
    f32 Capacity = kPlayerCapacity;
    f32 FrameWeight = 0.0f;
    f32 BaseMoveSpeed = kBaseMoveSpeed;
    f32 WeightTolerance = 1.0f;
    f32 SpeedScale = 1.0f;
    f32 AttackTimingMultiplier = 1.0f; // creature swing speed; independent of FrameWeight
    f32 BasePoise = kBaseMaxPoise;
};

inline constexpr f32 kRatCapacity = 5.0f;
inline constexpr f32 kGoblinCapacity = 30.0f;
inline constexpr f32 kSkeletonCapacity = 20.0f;
inline constexpr f32 kArmoredKnightCapacity = 60.0f;
inline constexpr f32 kOgreCapacity = 120.0f;

[[nodiscard]] const CreatureDef& GetCreatureDef(CreaturePreset preset);

struct Entity {
    EntityKind m_Kind = EntityKind::Player;
    Body m_Body{};
    CombatState m_Combat{};
    Inventory m_Inventory{};
    WeightComponent m_Weight{};
    GreedProfile m_Greed{};
    f32 m_Health = 100.0f;
    f32 m_MaxHealth = 100.0f;
    f32 m_Stamina = 100.0f;
    f32 m_MaxStamina = 100.0f;
    f32 m_Poise = kBaseMaxPoise;
    f32 m_MaxPoise = kBaseMaxPoise;
    f32 m_BasePoise = kBaseMaxPoise;
    f32 m_SpeedScale = 1.0f;
    f32 m_AttackTimingMultiplier = 1.0f;
    f32 m_StaggerResist = 16.0f;
    f32 m_BaseCarryCapacity = kPlayerCapacity;
    u32 m_Id = 0;
    i32 m_HomeRoom = -1;
    i32 m_FleeRoom = -1;
    bool m_Alive = true;
    bool m_Dormant = false;
    bool m_HasFleeTarget = false;
    Emerald::Vec2 m_FleeTarget{};
    std::vector<ItemInstance> m_PlayerOwnedLoot;
    std::vector<ItemInstance> m_DeathLoot;
    EnemyAiState m_AiState = EnemyAiState::Idle;
    AiRuntime m_Ai{};
    Emerald::Vec2 m_HomePosition{};
    Emerald::Vec2 m_LastKnownPlayer{};
    Emerald::Vec2 m_NavWaypoint{};
    i32 m_LostTargetTicks = 0;
    i32 m_NavRefreshTicks = 0;
    bool m_HasLastKnownPlayer = false;
    bool m_HasNavWaypoint = false;

    void RefreshWeight();
    [[nodiscard]] const WeightStats& Stats() const { return m_Weight.Stats; }
    [[nodiscard]] f32 EffectiveAttackTimingScale() const
    {
        return m_AttackTimingMultiplier * m_Weight.Stats.AttackWindupMul;
    }
    [[nodiscard]] f32 CurrentWeight() const { return m_Weight.TotalWeight(); }
    [[nodiscard]] f32 CarryCapacity() const { return m_Weight.Capacity; }
    [[nodiscard]] f32 BaseCarryCapacity() const { return m_BaseCarryCapacity; }
    [[nodiscard]] f32 WeightTolerance() const { return m_Weight.WeightTolerance; }
    [[nodiscard]] bool CanCarry(f32 itemWeight) const;
    [[nodiscard]] bool IsExhausted() const { return m_Combat.Exhausted || m_Stamina <= 0.0f; }
    [[nodiscard]] const AttackDef& LightAttack() const;
    [[nodiscard]] const AttackDef& HeavyAttack() const;
};

struct StatPreview {
    f32 TotalWeight = 0.0f;
    f32 CarryCapacity = 0.0f;
    f32 LoadPercent = 0.0f;
    WeightTier Tier = WeightTier::Light;
    f32 Defense = 0.0f;
    f32 Mitigation = 0.0f;
    f32 Poise = 0.0f;
    f32 Damage = 0.0f;
    f32 AttackTiming = 1.0f;
    f32 MoveSpeed = 0.0f;
    f32 StaminaRegen = 0.0f;
    f32 StaminaCostMul = 1.0f;
    f32 PackCapacity = 0.0f;
};

[[nodiscard]] StatPreview CaptureStatPreview(const Entity& entity);
[[nodiscard]] Entity PreviewInventoryCopy(const Entity& entity);

[[nodiscard]] Entity MakePlayer();
[[nodiscard]] Entity MakeSkeleton(Emerald::Vec2 position);
[[nodiscard]] Entity MakeGoblin(Emerald::Vec2 position);
[[nodiscard]] Entity MakeRat(Emerald::Vec2 position);
[[nodiscard]] Entity MakeWarden(Emerald::Vec2 position);
void EquipCreatureArmor(Entity& entity, ItemId armor);
void EquipCreatureArmor(Entity& entity, ItemInstance armor);
void EquipCreatureGear(Entity& entity, ItemInstance weapon, ItemInstance offhand,
                       ItemInstance armor);
[[nodiscard]] Entity MakeEncounterEnemy(EntityKind kind, Emerald::Vec2 position, ItemId armor);

} // namespace Graveweight
