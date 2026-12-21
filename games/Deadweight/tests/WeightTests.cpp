#include "Test.h"

#include "Sim/Entity.h"
#include "Sim/Movement.h"
#include "Sim/Weight.h"

using namespace Deadweight;

TEST(WeightTierBoundaries)
{
    CHECK(TierFromPercent(0.0f) == WeightTier::Light);
    CHECK(TierFromPercent(30.0f) == WeightTier::Light);
    CHECK(TierFromPercent(30.1f) == WeightTier::Medium);
    CHECK(TierFromPercent(65.0f) == WeightTier::Medium);
    CHECK(TierFromPercent(65.1f) == WeightTier::Heavy);
    CHECK(TierFromPercent(95.0f) == WeightTier::Heavy);
    CHECK(TierFromPercent(95.1f) == WeightTier::Overloaded);
    CHECK(TierFromLoad(30.0f, 100.0f) == WeightTier::Light);
    CHECK(TierFromLoad(76.0f, 100.0f) == WeightTier::Heavy);
    CHECK(TierFromLoad(104.0f, 100.0f) == WeightTier::Overloaded);
}

TEST(WeightStatScalingAcrossTiers)
{
    const WeightStats light_ = StatsForTier(WeightTier::Light);
    const WeightStats medium_ = StatsForTier(WeightTier::Medium);
    const WeightStats heavy_ = StatsForTier(WeightTier::Heavy);
    const WeightStats overloaded_ = StatsForTier(WeightTier::Overloaded);

    CHECK(light_.MoveSpeedMul > medium_.MoveSpeedMul);
    CHECK(medium_.MoveSpeedMul > heavy_.MoveSpeedMul);
    CHECK(heavy_.MoveSpeedMul > overloaded_.MoveSpeedMul);
    CHECK_NEAR(light_.MoveSpeedMul, kLightMoveMul);
    CHECK_NEAR(medium_.MoveSpeedMul, kMediumMoveMul);
    CHECK_NEAR(heavy_.MoveSpeedMul, kHeavyMoveMul);
    CHECK_NEAR(overloaded_.MoveSpeedMul, kOverloadedMoveMul);
    CHECK_NEAR(medium_.MoveSpeed, kBaseMoveSpeed);
    CHECK_NEAR(medium_.Accel, kBaseAccel);
    CHECK_NEAR(medium_.Decel, kBaseDecel);
    CHECK_NEAR(light_.MoveSpeed, kBaseMoveSpeed * kLightMoveMul);
    CHECK_NEAR(heavy_.MoveSpeed, kBaseMoveSpeed * kHeavyMoveMul);
    CHECK_NEAR(overloaded_.MoveSpeed, kBaseMoveSpeed * kOverloadedMoveMul);
    CHECK(light_.Accel > medium_.Accel);
    CHECK(medium_.Accel > heavy_.Accel);
    CHECK(heavy_.Accel > overloaded_.Accel);
    CHECK(light_.Decel > medium_.Decel);
    CHECK(medium_.Decel > heavy_.Decel);
    CHECK(heavy_.Decel > overloaded_.Decel);

    CHECK(light_.StaminaRegenMul > medium_.StaminaRegenMul);
    CHECK(medium_.StaminaRegenMul > heavy_.StaminaRegenMul);
    CHECK(heavy_.StaminaRegenMul > overloaded_.StaminaRegenMul);
    CHECK_NEAR(light_.StaminaRegenMul, 1.20f);
    CHECK_NEAR(overloaded_.StaminaRegenMul, 0.45f);

    CHECK(light_.DodgeDistance > medium_.DodgeDistance);
    CHECK(medium_.DodgeDistance > heavy_.DodgeDistance);
    CHECK_NEAR(medium_.DodgeDistance, kBaseDodgeDistance);
    CHECK_NEAR(medium_.DodgeDuration, kBaseDodgeDuration);
    CHECK(light_.DodgeDuration < medium_.DodgeDuration);
    CHECK(!light_.DodgeIsBrace);
    CHECK(!heavy_.DodgeIsBrace);
    CHECK(overloaded_.DodgeIsBrace);
    CHECK_NEAR(overloaded_.DodgeDistance, 0.0f);

    CHECK(light_.AttackWindupMul < medium_.AttackWindupMul);
    CHECK(medium_.AttackWindupMul < heavy_.AttackWindupMul);
    CHECK(heavy_.AttackWindupMul < overloaded_.AttackWindupMul);
    CHECK(overloaded_.AttackRecoveryMul > heavy_.AttackRecoveryMul);
    CHECK(heavy_.DamageMul > medium_.DamageMul);
    CHECK(heavy_.KnockbackMul > medium_.KnockbackMul);
    CHECK(overloaded_.AttackRecoveryMul > heavy_.AttackRecoveryMul);
}

TEST(WeightFormulaSumsEquippedBackpackAndOther)
{
    WeightComponent load_{};
    load_.Capacity = 100.0f;
    load_.Refresh(10.0f, 20.0f, 5.0f);
    CHECK_NEAR(load_.EquippedWeight, 10.0f);
    CHECK_NEAR(load_.BackpackWeight, 20.0f);
    CHECK_NEAR(load_.OtherCarriedWeight, 5.0f);
    CHECK_NEAR(load_.TotalWeight(), 35.0f);
    CHECK_NEAR(load_.Stats.LoadPercent, 35.0f);
    CHECK(load_.Stats.Tier == WeightTier::Medium);

    load_.FrameWeight = 8.0f;
    load_.Refresh(10.0f, 4.0f, 0.0f);
    CHECK_NEAR(load_.EquippedWeight, 18.0f); // frame + gear
    CHECK_NEAR(load_.TotalWeight(), 22.0f);
}

TEST(WeightComponentUsesSharedRules)
{
    WeightComponent player_{};
    player_.Capacity = 100.0f;
    player_.Refresh(10.0f, 0.0f, 0.0f);
    CHECK(player_.Stats.Tier == WeightTier::Light);

    WeightComponent goblin_{};
    goblin_.FrameWeight = 8.0f;
    goblin_.Capacity = 20.0f;
    goblin_.Refresh(0.0f, 0.0f, 0.0f);
    CHECK(goblin_.Stats.Tier == WeightTier::Medium); // 8/20 = 40%
    goblin_.Refresh(0.0f, 0.0f, 22.0f);               // stolen gold idol as Wc
    CHECK_NEAR(goblin_.OtherCarriedWeight, 22.0f);
    CHECK_NEAR(goblin_.TotalWeight(), 30.0f);
    CHECK(goblin_.Stats.Tier == WeightTier::Overloaded);
    CHECK(goblin_.Stats.MoveSpeedMul < StatsForTier(WeightTier::Medium).MoveSpeedMul);
}

TEST(DiagonalWishIsNormalized)
{
    const Emerald::Vec2 wish_ = ClampWish({1.0f, 1.0f});
    CHECK_NEAR(Emerald::Length(wish_), 1.0f);
}
