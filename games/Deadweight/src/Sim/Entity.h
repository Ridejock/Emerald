#pragma once

// Shared creature: player, skeleton and goblin all carry the same body, vitals, weight, combat,
// inventory and greed. Kind only selects presentation and AI, not a separate ruleset.

#include "Sim/Attacks.h"
#include "Sim/Combat.h"
#include "Sim/Inventory.h"
#include "Sim/Loot.h"
#include "Sim/Movement.h"
#include "Sim/Weight.h"

namespace Deadweight {

enum class EntityKind : u8 { Player, Skeleton, Goblin };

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
    f32 m_Poise = 36.0f;
    f32 m_MaxPoise = 36.0f;
    f32 m_SpeedScale = 1.0f;
    f32 m_StaggerResist = 16.0f;
    u32 m_Id = 0;
    bool m_Alive = true;

    void RefreshWeight();
    [[nodiscard]] const WeightStats& Stats() const { return m_Weight.Stats; }
    [[nodiscard]] bool IsExhausted() const { return m_Combat.Exhausted || m_Stamina <= 0.0f; }
    [[nodiscard]] const AttackDef& LightAttack() const;
    [[nodiscard]] const AttackDef& HeavyAttack() const;
};

[[nodiscard]] Entity MakePlayer();
[[nodiscard]] Entity MakeSkeleton(Emerald::Vec2 position);
[[nodiscard]] Entity MakeGoblin(Emerald::Vec2 position);

} // namespace Deadweight
