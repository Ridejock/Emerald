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
    EntityKind Kind = EntityKind::Player;
    Body Body{};
    CombatState Combat{};
    Inventory Inventory{};
    WeightComponent Weight{};
    GreedProfile Greed{};
    f32 Health = 100.0f;
    f32 MaxHealth = 100.0f;
    f32 Stamina = 100.0f;
    f32 MaxStamina = 100.0f;
    f32 Poise = 36.0f;
    f32 MaxPoise = 36.0f;
    f32 SpeedScale = 1.0f;
    f32 StaggerResist = 16.0f;
    u32 Id = 0;
    bool Alive = true;

    void RefreshWeight();
    [[nodiscard]] const WeightStats& Stats() const { return Weight.Stats; }
    [[nodiscard]] const AttackDef& LightAttack() const;
    [[nodiscard]] const AttackDef& HeavyAttack() const;
};

[[nodiscard]] Entity MakePlayer();
[[nodiscard]] Entity MakeSkeleton(Emerald::Vec2 position);
[[nodiscard]] Entity MakeGoblin(Emerald::Vec2 position);

} // namespace Deadweight
