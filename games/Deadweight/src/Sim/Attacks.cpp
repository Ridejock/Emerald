#include "Sim/Attacks.h"

namespace Deadweight {

namespace {

// Stamina costs live on the attack rows. Light: axe 9, hammer 12. Heavy: 18-30 by archetype.
constexpr AttackDef kAttacks[] = {
    {AttackId::UnarmedLight, "JAB", 0.10f, 0.08f, 0.14f, 7.0f, 8.0f, 110.0f, 10.0f, 28.0f, 0.20f,
     false, true},
    {AttackId::UnarmedHeavy, "HAYMAKER", 0.18f, 0.10f, 0.22f, 13.0f, 18.0f, 180.0f, 18.0f, 32.0f,
     0.30f, true, false},
    {AttackId::SwordHorizontal, "HORIZONTAL SLASH", 0.11f, 0.09f, 0.16f, 15.0f, 10.0f, 130.0f, 12.0f,
     34.0f, 0.05f, false, true},
    {AttackId::SwordOverhead, "OVERHEAD SLASH", 0.20f, 0.11f, 0.24f, 21.0f, 22.0f, 210.0f, 22.0f,
     40.0f, 0.35f, true, false},
    {AttackId::AxeLight, "AXE CHOP", 0.13f, 0.09f, 0.18f, 16.0f, 9.0f, 150.0f, 14.0f, 34.0f, 0.10f,
     false, true},
    {AttackId::AxeHeavy, "AXE HEW", 0.24f, 0.12f, 0.28f, 24.0f, 26.0f, 230.0f, 24.0f, 40.0f, 0.30f,
     true, false},
    {AttackId::HammerLight, "HAMMER TAP", 0.16f, 0.10f, 0.22f, 18.0f, 12.0f, 170.0f, 16.0f, 32.0f,
     0.20f, false, false},
    {AttackId::HammerHeavy, "HAMMER SMASH", 0.30f, 0.13f, 0.34f, 28.0f, 30.0f, 260.0f, 28.0f, 38.0f,
     0.25f, true, false},
    {AttackId::SkeletonSlash, "RUSTY SLASH", 0.22f, 0.10f, 0.28f, 11.0f, 12.0f, 180.0f, 18.0f, 32.0f,
     0.15f, false, false},
    {AttackId::SkeletonCleave, "RUSTY CLEAVE", 0.34f, 0.12f, 0.40f, 16.0f, 24.0f, 200.0f, 22.0f,
     34.0f, 0.25f, true, false},
    {AttackId::GoblinStab, "GOBLIN STAB", 0.12f, 0.08f, 0.16f, 8.0f, 9.0f, 110.0f, 10.0f, 26.0f,
     0.20f, false, true},
};

} // namespace

const AttackDef& GetAttack(AttackId id)
{
    const usize index_ = static_cast<usize>(id);
    if (index_ >= sizeof(kAttacks) / sizeof(kAttacks[0]))
        return kAttacks[0];
    return kAttacks[index_];
}

AttackDef ScaleAttack(const AttackDef& base, const WeightStats& stats, f32 attackTimingMultiplier)
{
    AttackDef scaled_ = base;
    const f32 timingScale_ = attackTimingMultiplier * stats.AttackWindupMul;
    scaled_.Windup = base.Windup * timingScale_;
    scaled_.Active = base.Active * attackTimingMultiplier * stats.AttackActiveMul;
    scaled_.Recovery = base.Recovery * attackTimingMultiplier * stats.AttackRecoveryMul;
    scaled_.Damage = base.Damage * stats.DamageMul;
    scaled_.StaminaCost = base.StaminaCost * stats.StaminaCostMul;
    scaled_.Knockback = base.Knockback * stats.KnockbackMul;
    scaled_.Stagger = base.Stagger * stats.PoiseDamageMul;
    return scaled_;
}

} // namespace Deadweight
