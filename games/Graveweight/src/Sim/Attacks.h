#pragma once

// Data-driven weapon and attack tables shared by players and enemies. Combat reads these rows;
// it does not branch on weapon identity.

#include <Emerald/Core/Defines.h>

#include "Sim/Items.h"
#include "Sim/Weight.h"

namespace Graveweight {

enum class AttackId : u8 {
    UnarmedLight,
    UnarmedHeavy,
    SwordHorizontal,
    SwordOverhead,
    AxeLight,
    AxeHeavy,
    HammerLight,
    HammerHeavy,
    SkeletonSlash,
    SkeletonCleave,
    GoblinStab,
    DaggerStab,
    DaggerDouble,
    WardenOverhead,
    WardenCleave,
    WardenLunge
};

enum class AttackShape : u8 { ThrustCapsule, ArcSector, ImpactCircle };

struct AttackDef {
    AttackId Id = AttackId::UnarmedLight;
    const char* Name = "";
    AttackShape Shape = AttackShape::ArcSector;
    f32 Windup = 0.11f;
    f32 Active = 0.09f;
    f32 Recovery = 0.16f;
    f32 Damage = 7.0f;
    f32 StaminaCost = 12.0f;
    f32 Knockback = 130.0f;
    f32 Stagger = 12.0f;
    f32 Reach = 32.0f;
    f32 ArcDot = 0.15f; // derived from ArcDeg for ArcSector; kept for Phase 0 hit tests
    f32 ArcDeg = 105.0f;
    f32 CapsuleWidth = 14.0f;
    f32 ImpactRadius = 48.0f;
    f32 ImpactOffset = 38.0f;
    f32 MoveMul = 0.35f;
    f32 LungeImpulse = 0.0f;
    f32 CancelToBlockAt = 0.0f; // recovery fraction; 0 = immediate
    f32 CancelToDodgeAt = 0.0f;
    f32 GuardStaminaMult = 1.0f;
    f32 WhiffRecoveryMul = 1.0f;
    f32 GuardBreak = 0.0f;
    u8 MaxTargets = 0; // 0 = unlimited; cap is cumulative across the whole swing
    bool Heavy = false;
    bool DodgeCancelWindup = false;
    bool BlockCancelRecovery = false;
    u8 Pad = 0;
};

struct WeaponDef {
    ItemId Id = ItemId::None;
    const char* Name = "UNARMED";
    f32 Weight = 0.0f;
    f32 SwapSeconds = 0.24f;
    AttackDef Light{};
    AttackDef Heavy{};
    bool TwoHanded = false;
    u8 Pad0 = 0;
    u8 Pad1 = 0;
    u8 Pad2 = 0;
};

[[nodiscard]] const AttackDef& GetAttack(AttackId id);
[[nodiscard]] AttackDef ScaleAttack(const AttackDef& base, const WeightStats& stats,
                                    f32 attackTimingMultiplier = 1.0f);
[[nodiscard]] const WeaponDef& GetWeapon(ItemId id);
[[nodiscard]] AttackId LightAttackFor(ItemId weapon);
[[nodiscard]] AttackId HeavyAttackFor(ItemId weapon);
[[nodiscard]] f32 WeaponSwapSeconds(ItemId incomingWeapon);
[[nodiscard]] int WeaponSwapTicks(ItemId incomingWeapon);
[[nodiscard]] f32 ArcDotFromDegrees(f32 arcDeg);

} // namespace Graveweight
