#pragma once

// Per-attack data used by weapons and enemies alike. A moveset is just a table of these rows, so
// Dagger / Axe / Hammer and later combos add data without changing the combat framework.

#include <Emerald/Core/Defines.h>

#include "Sim/Weight.h"

namespace Deadweight {

enum class AttackId : u8 {
    UnarmedLight,
    UnarmedHeavy,
    SwordHorizontal, // Phase 0 sword light
    SwordOverhead,   // Phase 0 sword heavy
    AxeLight,
    AxeHeavy,
    HammerLight,
    HammerHeavy,
    SkeletonSlash,
    SkeletonCleave,
    GoblinStab
};

struct AttackDef {
    AttackId Id = AttackId::UnarmedLight;
    const char* Name = "";
    f32 Windup = 0.11f;
    f32 Active = 0.09f;
    f32 Recovery = 0.16f;
    f32 Damage = 7.0f;
    f32 StaminaCost = 12.0f;
    f32 Knockback = 130.0f;
    f32 Stagger = 12.0f;
    f32 Reach = 32.0f;
    f32 ArcDot = 0.15f;
    bool Heavy = false;
    bool DodgeCancelWindup = false; // recovery is always dodge-cancellable; windup is per attack
};

[[nodiscard]] const AttackDef& GetAttack(AttackId id);
[[nodiscard]] AttackDef ScaleAttack(const AttackDef& base, const WeightStats& stats,
                                    f32 attackTimingMultiplier = 1.0f);

} // namespace Deadweight
