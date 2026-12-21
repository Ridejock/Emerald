#include "Sim/Weight.h"

#include <Emerald/Math/Math.h>

namespace Deadweight {

f32 LoadPercent(f32 weight, f32 capacity)
{
    if (capacity <= 0.0f)
        return 100.0f;
    const f32 percent_ = (weight / capacity) * 100.0f;
    return Emerald::Max(0.0f, percent_);
}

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
        stats_.AttackWindupMul = 0.70f;
        stats_.AttackActiveMul = 0.90f;
        stats_.AttackRecoveryMul = 0.70f;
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
        stats_.AttackWindupMul = 1.55f;
        stats_.AttackActiveMul = 1.15f;
        stats_.AttackRecoveryMul = 1.60f;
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
        stats_.AttackWindupMul = 2.20f;
        stats_.AttackActiveMul = 1.25f;
        stats_.AttackRecoveryMul = 2.40f;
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
    stats_.MoveSpeed = kBaseMoveSpeed * stats_.MoveSpeedMul;
    stats_.Accel = kBaseAccel * stats_.AccelMul;
    stats_.Decel = kBaseDecel * stats_.DecelMul;
    return stats_;
}

WeightStats StatsForLoad(f32 weight, f32 capacity)
{
    WeightStats stats_ = StatsForTier(TierFromLoad(weight, capacity));
    stats_.LoadPercent = LoadPercent(weight, capacity);
    return stats_;
}

void WeightComponent::Refresh(f32 equippedWeight, f32 backpackWeight, f32 otherCarriedWeight)
{
    EquippedWeight = FrameWeight + equippedWeight;
    BackpackWeight = backpackWeight;
    OtherCarriedWeight = otherCarriedWeight;
    Stats = StatsForLoad(TotalWeight(), Capacity);
}

} // namespace Deadweight
