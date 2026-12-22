#include "Sim/Attacks.h"

#include <cmath>

namespace Graveweight {

f32 ArcDotFromDegrees(f32 arcDeg)
{
    const f32 halfRad_ = (arcDeg * 0.5f) * 0.01745329252f;
    return std::cos(halfRad_);
}

namespace {

AttackDef MakeAttack(AttackId id, const char* name, AttackShape shape, f32 windup, f32 active,
                     f32 recovery, f32 stamina, f32 damage, f32 stagger, f32 knockback, f32 reach,
                     f32 arcDeg, f32 capsuleWidth, f32 impactRadius, f32 impactOffset, u8 maxTargets,
                     f32 moveMul, f32 lunge, f32 cancelBlock, f32 cancelDodge, f32 guardStamina,
                     bool heavy, bool dodgeCancelWindup)
{
    AttackDef attack_{};
    attack_.Id = id;
    attack_.Name = name;
    attack_.Shape = shape;
    attack_.Windup = windup;
    attack_.Active = active;
    attack_.Recovery = recovery;
    attack_.StaminaCost = stamina;
    attack_.Damage = damage;
    attack_.Stagger = stagger;
    attack_.Knockback = knockback;
    attack_.Reach = reach;
    attack_.ArcDeg = arcDeg;
    attack_.ArcDot = shape == AttackShape::ArcSector ? ArcDotFromDegrees(arcDeg) : 0.20f;
    attack_.CapsuleWidth = capsuleWidth;
    attack_.ImpactRadius = impactRadius;
    attack_.ImpactOffset = impactOffset;
    attack_.MaxTargets = maxTargets;
    attack_.MoveMul = moveMul;
    attack_.LungeImpulse = lunge;
    attack_.CancelToBlockAt = cancelBlock;
    attack_.CancelToDodgeAt = cancelDodge;
    attack_.GuardStaminaMult = guardStamina;
    attack_.Heavy = heavy;
    attack_.DodgeCancelWindup = dodgeCancelWindup;
    attack_.BlockCancelRecovery = cancelBlock < 1.0f;
    attack_.GuardBreak = guardStamina > 1.0f ? 20.0f : 0.0f;
    attack_.WhiffRecoveryMul = heavy && recovery >= 0.50f ? 1.15f : 1.0f;
    return attack_;
}

const AttackDef kUnarmedLight = MakeAttack(AttackId::UnarmedLight, "JAB", AttackShape::ThrustCapsule,
                                           0.10f, 0.08f, 0.14f, 8.0f, 7.0f, 10.0f, 110.0f, 28.0f,
                                           0.0f, 12.0f, 0.0f, 0.0f, 1, 0.40f, 8.0f, 0.0f, 0.0f, 1.0f,
                                           false, true);
const AttackDef kUnarmedHeavy =
    MakeAttack(AttackId::UnarmedHeavy, "HAYMAKER", AttackShape::ArcSector, 0.18f, 0.10f, 0.22f, 18.0f,
               13.0f, 18.0f, 180.0f, 32.0f, 120.0f, 0.0f, 0.0f, 0.0f, 1, 0.18f, 12.0f, 1.0f, 0.0f,
               1.0f, true, false);
const AttackDef kSwordLight =
    MakeAttack(AttackId::SwordHorizontal, "SWEEP", AttackShape::ArcSector, 0.13f, 0.09f, 0.18f, 7.0f,
               18.0f, 20.0f, 130.0f, 52.0f, 105.0f, 0.0f, 0.0f, 0.0f, 3, 0.55f, 16.0f, 0.45f, 0.45f,
               1.0f, false, true);
const AttackDef kSwordHeavy =
    MakeAttack(AttackId::SwordOverhead, "LUNGE SLASH", AttackShape::ArcSector, 0.24f, 0.11f, 0.28f,
               18.0f, 34.0f, 38.0f, 210.0f, 56.0f, 115.0f, 0.0f, 0.0f, 0.0f, 3, 0.30f, 28.0f, 0.45f,
               0.45f, 1.0f, true, false);
const AttackDef kAxeLight =
    MakeAttack(AttackId::AxeLight, "WIDE CLEAVE", AttackShape::ArcSector, 0.20f, 0.11f, 0.28f, 9.0f,
               24.0f, 32.0f, 220.0f, 54.0f, 155.0f, 0.0f, 0.0f, 0.0f, 0, 0.40f, 10.0f, 1.0f, 0.70f,
               1.0f, false, true);
const AttackDef kAxeHeavy =
    MakeAttack(AttackId::AxeHeavy, "FULL CLEAVE", AttackShape::ArcSector, 0.36f, 0.13f, 0.40f, 22.0f,
               44.0f, 55.0f, 280.0f, 58.0f, 200.0f, 0.0f, 0.0f, 0.0f, 0, 0.22f, 8.0f, 1.0f, 0.75f,
               1.0f, true, false);
const AttackDef kHammerLight =
    MakeAttack(AttackId::HammerLight, "CRUSH SMASH", AttackShape::ArcSector, 0.28f, 0.11f, 0.38f,
               12.0f, 30.0f, 50.0f, 230.0f, 52.0f, 85.0f, 0.0f, 0.0f, 0.0f, 2, 0.25f, 6.0f, 1.0f,
               0.85f, 1.5f, false, false);
const AttackDef kHammerHeavy =
    MakeAttack(AttackId::HammerHeavy, "GROUND SLAM", AttackShape::ImpactCircle, 0.48f, 0.13f, 0.55f,
               28.0f, 56.0f, 90.0f, 320.0f, 38.0f, 0.0f, 0.0f, 48.0f, 38.0f, 0, 0.12f, 4.0f, 1.0f,
               0.90f, 1.5f, true, false);
const AttackDef kSkeletonSlash =
    MakeAttack(AttackId::SkeletonSlash, "RUSTY SLASH", AttackShape::ArcSector, 0.22f, 0.10f, 0.28f,
               12.0f, 11.0f, 18.0f, 180.0f, 32.0f, 120.0f, 0.0f, 0.0f, 0.0f, 1, 0.20f, 0.0f, 1.0f,
               1.0f, 1.0f, false, false);
const AttackDef kSkeletonCleave =
    MakeAttack(AttackId::SkeletonCleave, "RUSTY CLEAVE", AttackShape::ArcSector, 0.34f, 0.12f, 0.40f,
               24.0f, 16.0f, 22.0f, 200.0f, 34.0f, 110.0f, 0.0f, 0.0f, 0.0f, 1, 0.12f, 0.0f, 1.0f,
               1.0f, 1.0f, true, false);
const AttackDef kGoblinStab =
    MakeAttack(AttackId::GoblinStab, "GOBLIN STAB", AttackShape::ThrustCapsule, 0.12f, 0.08f, 0.16f,
               9.0f, 8.0f, 10.0f, 110.0f, 26.0f, 0.0f, 10.0f, 0.0f, 0.0f, 1, 0.45f, 10.0f, 1.0f, 0.0f,
               1.0f, false, true);
const AttackDef kDaggerLight =
    MakeAttack(AttackId::DaggerStab, "THRUST", AttackShape::ThrustCapsule, 0.08f, 0.06f, 0.12f, 5.0f,
               8.0f, 10.0f, 80.0f, 38.0f, 0.0f, 14.0f, 0.0f, 0.0f, 1, 0.85f, 48.0f, 0.50f, 0.50f,
               1.0f, false, true);
const AttackDef kDaggerHeavy =
    MakeAttack(AttackId::DaggerDouble, "LUNGE STAB", AttackShape::ThrustCapsule, 0.16f, 0.08f, 0.20f,
               14.0f, 16.0f, 22.0f, 110.0f, 46.0f, 0.0f, 16.0f, 0.0f, 0.0f, 1, 0.65f, 105.0f, 0.50f,
               0.50f, 1.0f, true, false);

// Boss moves. Stamina costs are fractions of the Warden's 100 max stamina, before weight modifiers.
// Active windows are the impact itself; armor scales windup and recovery only.
AttackDef MakeWardenAttack(AttackId id, const char* name, AttackShape shape, f32 windup, f32 active,
                           f32 recovery, f32 stamina, f32 damage, f32 stagger, f32 knockback,
                           f32 reach, f32 arcDeg, f32 impactRadius, f32 impactOffset, f32 moveMul,
                           bool heavy)
{
    AttackDef attack_ = MakeAttack(id, name, shape, windup, active, recovery, stamina, damage, stagger,
                                   knockback, reach, arcDeg, 0.0f, impactRadius, impactOffset, 1, moveMul,
                                   0.0f, 1.0f, 1.0f, 1.0f, heavy, false);
    attack_.WhiffRecoveryMul = 1.0f;
    attack_.GuardBreak = 0.0f;
    return attack_;
}

const AttackDef kWardenOverhead =
    MakeWardenAttack(AttackId::WardenOverhead, "OVERHEAD SLAM", AttackShape::ImpactCircle, 1.00f, 0.18f,
                     1.20f, 45.0f, 45.0f, 48.0f, 260.0f, 36.0f, 0.0f, 16.0f, 72.0f, 0.04f, true);
const AttackDef kWardenCleave =
    MakeWardenAttack(AttackId::WardenCleave, "WIDE CLEAVE", AttackShape::ArcSector, 0.65f, 0.14f, 0.85f,
                     25.0f, 28.0f, 22.0f, 160.0f, 48.0f, 170.0f, 0.0f, 0.0f, 0.15f, false);
const AttackDef kWardenLunge =
    MakeWardenAttack(AttackId::WardenLunge, "LUNGING CRUSH", AttackShape::ImpactCircle, 0.80f, 0.12f,
                     1.00f, 35.0f, 30.0f, 26.0f, 180.0f, 32.0f, 0.0f, 18.0f, 32.0f, 0.10f, false);

const AttackDef* AttackTable()
{
    static const AttackDef kAttacks[] = {
        kUnarmedLight, kUnarmedHeavy, kSwordLight,     kSwordHeavy,    kAxeLight,
        kAxeHeavy,     kHammerLight,  kHammerHeavy,    kSkeletonSlash, kSkeletonCleave,
        kGoblinStab,   kDaggerLight,  kDaggerHeavy,    kWardenOverhead, kWardenCleave,
        kWardenLunge,
    };
    return kAttacks;
}

WeaponDef MakeWeapon(ItemId id, const char* name, f32 weight, const AttackDef& light,
                     const AttackDef& heavy, bool twoHanded = false)
{
    WeaponDef weapon_{};
    weapon_.Id = id;
    weapon_.Name = name;
    weapon_.Weight = weight;
    weapon_.SwapSeconds = 0.24f + 0.005f * weight;
    weapon_.Light = light;
    weapon_.Heavy = heavy;
    weapon_.TwoHanded = twoHanded;
    return weapon_;
}

const WeaponDef kWeapons[] = {
    MakeWeapon(ItemId::None, "UNARMED", 0.0f, kUnarmedLight, kUnarmedHeavy),
    MakeWeapon(ItemId::Dagger, "DAGGER", 3.0f, kDaggerLight, kDaggerHeavy),
    MakeWeapon(ItemId::Sword, "SWORD", 8.0f, kSwordLight, kSwordHeavy),
    MakeWeapon(ItemId::Axe, "AXE", 14.0f, kAxeLight, kAxeHeavy),
    MakeWeapon(ItemId::Warhammer, "WARHAMMER", 20.0f, kHammerLight, kHammerHeavy, true),
};

} // namespace

const AttackDef& GetAttack(AttackId id)
{
    const AttackDef* table_ = AttackTable();
    const usize index_ = static_cast<usize>(id);
    constexpr usize kAttackCount = static_cast<usize>(AttackId::WardenLunge) + 1;
    if (index_ >= kAttackCount)
        return table_[0];
    return table_[index_];
}

AttackDef ScaleAttack(const AttackDef& base, const WeightStats& stats, f32 attackTimingMultiplier)
{
    AttackDef scaled_ = base;
    // Armor scales windup and recovery only. activeSec is never stretched. Creature timing still
    // scales the whole swing so rats stay quicker than ogres.
    scaled_.Windup = base.Windup * attackTimingMultiplier * stats.AttackWindupMul;
    scaled_.Active = base.Active * attackTimingMultiplier;
    scaled_.Recovery = base.Recovery * attackTimingMultiplier * stats.AttackRecoveryMul;
    scaled_.Damage = base.Damage * stats.DamageMul;
    scaled_.StaminaCost = base.StaminaCost * stats.StaminaCostMul;
    scaled_.Knockback = base.Knockback * stats.KnockbackMul;
    scaled_.Stagger = base.Stagger * stats.PoiseDamageMul;
    return scaled_;
}

const WeaponDef& GetWeapon(ItemId id)
{
    for (const WeaponDef& weapon_ : kWeapons) {
        if (weapon_.Id == id)
            return weapon_;
    }
    return kWeapons[0];
}

AttackId LightAttackFor(ItemId weapon)
{
    return GetWeapon(weapon).Light.Id;
}

AttackId HeavyAttackFor(ItemId weapon)
{
    return GetWeapon(weapon).Heavy.Id;
}

int WeaponSwapTicks(ItemId incomingWeapon)
{
    const f32 seconds_ = GetWeapon(incomingWeapon).SwapSeconds;
    const int ticks_ = static_cast<int>(std::lround(seconds_ * 120.0));
    return ticks_ < 1 ? 1 : ticks_;
}

f32 WeaponSwapSeconds(ItemId incomingWeapon)
{
    return static_cast<f32>(WeaponSwapTicks(incomingWeapon)) / 120.0f;
}

} // namespace Graveweight
