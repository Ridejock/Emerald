#include "Sim/Weight.h"

#include <Emerald/Math/Math.h>

namespace Deadweight {

f32 LoadPercent(f32 weight, f32 capacity)
{
    return Encumbrance(weight, capacity) * 100.0f;
}

f32 Encumbrance(f32 weight, f32 capacity)
{
    if (capacity <= 0.0f)
        return 1.0f;
    return Emerald::Max(0.0f, weight / capacity);
}

namespace {

struct MoveKnot {
    f32 Encumbrance = 0.0f;
    f32 MoveSpeedMul = 1.0f;
};

// Exact control points from Ervin. Values between knots are piecewise linear.
constexpr MoveKnot kMoveCurve[] = {
    {0.00f, kLightMoveMul},
    {0.25f, kMoveMulAt25},
    {0.50f, kMoveMulAt50},
    {0.75f, kMoveMulAt75},
    {1.00f, kOverloadedMoveMul},
    {kMoveFloorEncumbrance, kMinMoveSpeedMul},
};

f32 MoveSpeedMulForEncumbrance(f32 encumbrance)
{
    const f32 e_ = Emerald::Max(0.0f, encumbrance);
    if (e_ >= kMoveFloorEncumbrance)
        return kMinMoveSpeedMul;

    constexpr usize kKnotCount = sizeof(kMoveCurve) / sizeof(kMoveCurve[0]);
    for (usize i_ = 1; i_ < kKnotCount; ++i_) {
        if (e_ > kMoveCurve[i_].Encumbrance)
            continue;
        const f32 span_ = kMoveCurve[i_].Encumbrance - kMoveCurve[i_ - 1].Encumbrance;
        const f32 t_ = span_ > 0.0f ? (e_ - kMoveCurve[i_ - 1].Encumbrance) / span_ : 0.0f;
        return Emerald::Lerp(kMoveCurve[i_ - 1].MoveSpeedMul, kMoveCurve[i_].MoveSpeedMul, t_);
    }
    return kMinMoveSpeedMul;
}

// 0 at the unencumbered anchor, 1 at the floor. Accel / Decel reuse this same curve shape.
f32 MovementCurveT(f32 moveSpeedMul)
{
    const f32 span_ = kLightMoveMul - kMinMoveSpeedMul;
    if (span_ <= 0.0f)
        return 0.0f;
    return Emerald::Clamp((kLightMoveMul - moveSpeedMul) / span_, 0.0f, 1.0f);
}

f32 PiecewiseLerp(f32 encumbrance, f32 e0, f32 v0, f32 e1, f32 v1)
{
    if (encumbrance <= e0)
        return v0;
    if (encumbrance >= e1)
        return v1;
    const f32 t_ = (encumbrance - e0) / (e1 - e0);
    return Emerald::Lerp(v0, v1, t_);
}

f32 StaminaRegenMulForEncumbrance(f32 encumbrance)
{
    const f32 e_ = Emerald::Max(0.0f, encumbrance);
    if (e_ <= 0.50f)
        return PiecewiseLerp(e_, 0.00f, 1.20f, 0.50f, 1.00f);
    if (e_ <= 0.80f)
        return PiecewiseLerp(e_, 0.50f, 1.00f, 0.80f, 0.75f);
    if (e_ <= 1.00f)
        return PiecewiseLerp(e_, 0.80f, 0.75f, 1.00f, 0.45f);
    return Emerald::Max(kMinStaminaRegenMul, PiecewiseLerp(e_, 1.00f, 0.45f, 1.25f, kMinStaminaRegenMul));
}

f32 StaminaCostMulForEncumbrance(f32 encumbrance)
{
    const f32 e_ = Emerald::Max(0.0f, encumbrance);
    if (e_ <= 0.50f)
        return PiecewiseLerp(e_, 0.00f, 0.90f, 0.50f, 1.00f);
    if (e_ <= 0.80f)
        return PiecewiseLerp(e_, 0.50f, 1.00f, 0.80f, 1.15f);
    if (e_ <= 1.00f)
        return PiecewiseLerp(e_, 0.80f, 1.15f, 1.00f, 1.35f);
    return PiecewiseLerp(e_, 1.00f, 1.35f, 1.25f, 1.45f);
}

void ApplyContinuousMovement(WeightStats& stats, f32 encumbrance)
{
    stats.Encumbrance = Emerald::Max(0.0f, encumbrance);
    stats.MoveSpeedMul = MoveSpeedMulForEncumbrance(stats.Encumbrance);
    const f32 t_ = MovementCurveT(stats.MoveSpeedMul);
    stats.AccelMul = Emerald::Lerp(kUnencumberedAccelMul, kMinAccelMul, t_);
    stats.DecelMul = Emerald::Lerp(kUnencumberedDecelMul, kMinDecelMul, t_);
    stats.MoveSpeed = kBaseMoveSpeed * stats.MoveSpeedMul;
    stats.Accel = kBaseAccel * stats.AccelMul;
    stats.Decel = kBaseDecel * stats.DecelMul;

    // Total encumbrance also drives stamina and dodge. Attack timing is applied separately
    // from armor weight so backpack gold cannot rewrite a weapon's AttackDef.
    stats.StaminaRegenMul = StaminaRegenMulForEncumbrance(stats.Encumbrance);
    stats.StaminaCostMul = StaminaCostMulForEncumbrance(stats.Encumbrance);
    stats.DodgeDuration = PiecewiseLerp(stats.Encumbrance, 0.00f, 0.18f, 0.50f, kBaseDodgeDuration);
    stats.DodgeDistance =
        PiecewiseLerp(stats.Encumbrance, 0.00f, kBaseDodgeDistance * 1.30f, 0.50f, kBaseDodgeDistance);
    if (stats.Encumbrance > 0.50f) {
        stats.DodgeDistance = PiecewiseLerp(stats.Encumbrance, 0.50f, kBaseDodgeDistance, 0.95f,
                                            kBaseDodgeDistance * 0.70f);
    }
    stats.AttackWindupMul = 1.00f;
    stats.AttackActiveMul = 1.00f;
    stats.AttackRecoveryMul = 1.00f;
    if (stats.DodgeIsBrace) {
        stats.DodgeDistance = 0.0f;
        stats.DodgeDuration = 0.28f;
    }
}

f32 RepresentativeEncumbrance(WeightTier tier)
{
    switch (tier) {
    case WeightTier::Light:
        return 0.15f;
    case WeightTier::Medium:
        return 0.475f;
    case WeightTier::Heavy:
        return 0.80f;
    case WeightTier::Overloaded:
        return 1.10f;
    }
    return 0.15f;
}

} // namespace

WeightTier TierFromPercent(f32 loadPercent)
{
    // Inclusive bounds: 30 / 65 / 95. A tiny epsilon keeps 30/100 from landing in Medium
    // when the percent multiply is a hair over 30.
    constexpr f32 kBoundEpsilon = 1.0e-3f;
    if (loadPercent <= kLightMaxPercent + kBoundEpsilon)
        return WeightTier::Light;
    if (loadPercent <= kMediumMaxPercent + kBoundEpsilon)
        return WeightTier::Medium;
    if (loadPercent <= kHeavyMaxPercent + kBoundEpsilon)
        return WeightTier::Heavy;
    return WeightTier::Overloaded;
}

WeightTier TierFromLoad(f32 weight, f32 capacity)
{
    return TierFromPercent(LoadPercent(weight, capacity));
}

const char* TierName(WeightTier tier)
{
    switch (tier) {
    case WeightTier::Light:
        return "LIGHT";
    case WeightTier::Medium:
        return "MEDIUM";
    case WeightTier::Heavy:
        return "HEAVY";
    case WeightTier::Overloaded:
        return "OVERLOADED";
    }
    return "LIGHT";
}

WeightStats StatsForTier(WeightTier tier)
{
    WeightStats stats_{};
    stats_.Tier = tier;
    switch (tier) {
    case WeightTier::Light:
        stats_.MoveSpeedMul = kLightMoveMul;
        stats_.AccelMul = 1.25f;
        stats_.DecelMul = 1.30f;
        stats_.StaminaRegenMul = 1.20f;
        stats_.StaminaCostMul = 0.90f;
        stats_.AttackWindupMul = 1.00f;
        stats_.AttackActiveMul = 1.00f;
        stats_.AttackRecoveryMul = 1.00f;
        stats_.DamageMul = 0.95f;
        stats_.KnockbackMul = 0.90f;
        stats_.PoiseDamageMul = 0.90f;
        stats_.DodgeDuration = 0.18f;
        stats_.DodgeDistance = kBaseDodgeDistance * 1.30f;
        stats_.DodgeIFrames = 0.12f;
        stats_.DodgeStaminaCost = 16.0f;
        stats_.LightStaminaCost = 10.0f;
        stats_.HeavyStaminaCost = 18.0f;
        stats_.BlockStaminaCost = 12.0f;
        stats_.IncomingPoiseMul = 1.10f;
        stats_.KnockbackResist = 0.85f;
        stats_.StaggerSeconds = 0.28f;
        stats_.DodgeIsBrace = false;
        break;
    case WeightTier::Medium:
        stats_.MoveSpeedMul = kMediumMoveMul;
        stats_.AccelMul = 1.00f;
        stats_.DecelMul = 1.00f;
        stats_.StaminaRegenMul = 1.00f;
        stats_.StaminaCostMul = 1.00f;
        stats_.AttackWindupMul = 1.00f;
        stats_.AttackActiveMul = 1.00f;
        stats_.AttackRecoveryMul = 1.00f;
        stats_.DamageMul = 1.00f;
        stats_.KnockbackMul = 1.00f;
        stats_.PoiseDamageMul = 1.00f;
        stats_.DodgeDuration = kBaseDodgeDuration;
        stats_.DodgeDistance = kBaseDodgeDistance;
        stats_.DodgeIFrames = 0.14f;
        stats_.DodgeStaminaCost = 18.0f;
        stats_.LightStaminaCost = 12.0f;
        stats_.HeavyStaminaCost = 22.0f;
        stats_.BlockStaminaCost = 14.0f;
        stats_.IncomingPoiseMul = 1.00f;
        stats_.KnockbackResist = 1.00f;
        stats_.StaggerSeconds = 0.38f;
        stats_.DodgeIsBrace = false;
        break;
    case WeightTier::Heavy:
        stats_.MoveSpeedMul = kHeavyMoveMul;
        stats_.AccelMul = 0.62f;
        stats_.DecelMul = 0.58f;
        stats_.StaminaRegenMul = 0.75f;
        stats_.StaminaCostMul = 1.15f;
        stats_.AttackWindupMul = 1.00f;
        stats_.AttackActiveMul = 1.00f;
        stats_.AttackRecoveryMul = 1.00f;
        stats_.DamageMul = 1.20f;
        stats_.KnockbackMul = 1.30f;
        stats_.PoiseDamageMul = 1.25f;
        stats_.DodgeDuration = kBaseDodgeDuration;
        stats_.DodgeDistance = kBaseDodgeDistance * 0.70f;
        stats_.DodgeIFrames = 0.10f;
        stats_.DodgeStaminaCost = 22.0f;
        stats_.LightStaminaCost = 14.0f;
        stats_.HeavyStaminaCost = 26.0f;
        stats_.BlockStaminaCost = 16.0f;
        stats_.IncomingPoiseMul = 0.72f;
        stats_.KnockbackResist = 1.35f;
        stats_.StaggerSeconds = 0.48f;
        stats_.DodgeIsBrace = false;
        break;
    case WeightTier::Overloaded:
        stats_.MoveSpeedMul = kOverloadedMoveMul;
        stats_.AccelMul = 0.38f;
        stats_.DecelMul = 0.34f;
        stats_.StaminaRegenMul = 0.45f;
        stats_.StaminaCostMul = 1.35f;
        stats_.AttackWindupMul = 1.00f;
        stats_.AttackActiveMul = 1.00f;
        stats_.AttackRecoveryMul = 1.00f;
        stats_.DamageMul = 1.30f;
        stats_.KnockbackMul = 1.40f;
        stats_.PoiseDamageMul = 1.35f;
        stats_.DodgeDuration = 0.28f;
        stats_.DodgeDistance = 0.0f;
        stats_.DodgeIFrames = 0.18f;
        stats_.DodgeStaminaCost = 20.0f;
        stats_.LightStaminaCost = 16.0f;
        stats_.HeavyStaminaCost = 30.0f;
        stats_.BlockStaminaCost = 18.0f;
        stats_.IncomingPoiseMul = 0.60f;
        stats_.KnockbackResist = 1.55f;
        stats_.StaggerSeconds = 0.72f;
        stats_.DodgeIsBrace = true;
        break;
    }
    ApplyContinuousMovement(stats_, RepresentativeEncumbrance(tier));
    stats_.LoadPercent = stats_.Encumbrance * 100.0f;
    return stats_;
}

WeightStats StatsForEncumbrance(f32 encumbrance)
{
    const f32 e_ = Emerald::Max(0.0f, encumbrance);
    WeightStats stats_ = StatsForTier(TierFromPercent(e_ * 100.0f));
    stats_.LoadPercent = e_ * 100.0f;
    ApplyContinuousMovement(stats_, e_);
    return stats_;
}

WeightStats StatsForLoad(f32 weight, f32 capacity)
{
    return StatsForEncumbrance(Encumbrance(weight, capacity));
}

f32 ArmorAttackMul(f32 armorWeight)
{
    const f32 mul_ = 1.0f + Emerald::Max(0.0f, armorWeight) * kArmorAttackPenaltyPerWeight;
    return Emerald::Min(kMaxArmorAttackMul, mul_);
}

void ApplyArmorAttackTiming(WeightStats& stats, f32 armorWeight)
{
    const f32 mul_ = ArmorAttackMul(armorWeight);
    stats.AttackWindupMul = mul_;
    stats.AttackActiveMul = mul_;
    stats.AttackRecoveryMul = mul_;
}

f32 WeightComponent::EffectiveCapacity() const
{
    return Capacity * Emerald::Max(0.01f, WeightTolerance);
}

void WeightComponent::Refresh(f32 equippedWeight, f32 backpackWeight, f32 otherCarriedWeight,
                              f32 armorWeight)
{
    EquippedWeight = FrameWeight + equippedWeight;
    ArmorWeight = Emerald::Max(0.0f, armorWeight);
    BackpackWeight = backpackWeight;
    OtherCarriedWeight = otherCarriedWeight;
    Stats = StatsForLoad(TotalWeight(), EffectiveCapacity());
    const f32 speedScale_ = BaseMoveSpeed / kBaseMoveSpeed;
    Stats.MoveSpeed *= speedScale_;
    Stats.Accel *= speedScale_;
    Stats.Decel *= speedScale_;
    ApplyArmorAttackTiming(Stats, ArmorWeight);
}

} // namespace Deadweight
