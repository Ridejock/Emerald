#include "Test.h"

#include "Sim/Attacks.h"
#include "Sim/Entity.h"
#include "Sim/Items.h"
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

    // Representative tier samples still get slower movement as the named load rises, but the
    // live values come from continuous E rather than a hard cliff at the tier bound.
    CHECK(light_.MoveSpeedMul > medium_.MoveSpeedMul);
    CHECK(medium_.MoveSpeedMul > heavy_.MoveSpeedMul);
    CHECK(heavy_.MoveSpeedMul > overloaded_.MoveSpeedMul);
    CHECK(light_.Accel > medium_.Accel);
    CHECK(medium_.Accel > heavy_.Accel);
    CHECK(heavy_.Accel > overloaded_.Accel);
    CHECK(light_.Decel > medium_.Decel);
    CHECK(medium_.Decel > heavy_.Decel);
    CHECK(heavy_.Decel > overloaded_.Decel);

    CHECK(light_.StaminaRegenMul > medium_.StaminaRegenMul);
    CHECK(medium_.StaminaRegenMul > heavy_.StaminaRegenMul);
    CHECK(heavy_.StaminaRegenMul > overloaded_.StaminaRegenMul);
    CHECK(StatsForEncumbrance(0.0f).StaminaRegenMul > StatsForEncumbrance(1.0f).StaminaRegenMul);
    CHECK_NEAR(StatsForEncumbrance(0.0f).StaminaRegenMul, 1.20f);
    CHECK_NEAR(StatsForEncumbrance(1.0f).StaminaRegenMul, 0.45f);

    CHECK(light_.DodgeDistance > medium_.DodgeDistance);
    CHECK(medium_.DodgeDistance > heavy_.DodgeDistance);
    CHECK_NEAR(light_.DodgeDistance, kLightDodgeDistance);
    CHECK_NEAR(medium_.DodgeDistance, kMediumDodgeDistance);
    CHECK_NEAR(heavy_.DodgeDistance, kHeavyDodgeDistance);
    CHECK_NEAR(StatsForEncumbrance(0.50f).DodgeDistance, kMediumDodgeDistance);
    CHECK_NEAR(StatsForEncumbrance(0.50f).DodgeDuration, kBaseDodgeDuration);
    CHECK(light_.DodgeDuration < medium_.DodgeDuration);
    CHECK(!light_.DodgeIsBrace);
    CHECK(!heavy_.DodgeIsBrace);
    CHECK(overloaded_.DodgeIsBrace);
    CHECK_NEAR(overloaded_.DodgeDistance, 0.0f);

    // Attack timing is not a function of named load tier or backpack encumbrance.
    CHECK_NEAR(light_.AttackWindupMul, 1.0f);
    CHECK_NEAR(medium_.AttackWindupMul, 1.0f);
    CHECK_NEAR(heavy_.AttackWindupMul, 1.0f);
    CHECK_NEAR(overloaded_.AttackWindupMul, 1.0f);
    CHECK_NEAR(light_.AttackRecoveryMul, overloaded_.AttackRecoveryMul);
    CHECK(heavy_.DamageMul > medium_.DamageMul);
    CHECK(heavy_.KnockbackMul > medium_.KnockbackMul);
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

TEST(ContinuousMovementScalesWithEncumbrance)
{
    CHECK_NEAR(StatsForEncumbrance(0.00f).MoveSpeedMul, 1.15f);
    CHECK_NEAR(StatsForEncumbrance(0.25f).MoveSpeedMul, 1.00f);
    CHECK_NEAR(StatsForEncumbrance(0.50f).MoveSpeedMul, 0.90f);
    CHECK_NEAR(StatsForEncumbrance(0.75f).MoveSpeedMul, 0.75f);
    CHECK_NEAR(StatsForEncumbrance(1.00f).MoveSpeedMul, 0.55f);
    CHECK_NEAR(StatsForEncumbrance(1.25f).MoveSpeedMul, 0.35f);
    CHECK_NEAR(StatsForEncumbrance(1.30f).MoveSpeedMul, 0.35f);

    CHECK_NEAR(StatsForEncumbrance(0.00f).MoveSpeed, kBaseMoveSpeed * 1.15f);
    CHECK_NEAR(StatsForEncumbrance(0.25f).MoveSpeed, kBaseMoveSpeed * 1.00f);
    CHECK_NEAR(StatsForEncumbrance(1.00f).MoveSpeed, kBaseMoveSpeed * 0.55f);
    CHECK_NEAR(StatsForEncumbrance(1.25f).MoveSpeed, kBaseMoveSpeed * 0.35f);

    // Piecewise-linear midpoints between Ervin's anchors.
    CHECK_NEAR(StatsForEncumbrance(0.125f).MoveSpeedMul, 1.075f);
    CHECK_NEAR(StatsForEncumbrance(0.375f).MoveSpeedMul, 0.950f);
    CHECK_NEAR(StatsForEncumbrance(0.625f).MoveSpeedMul, 0.825f);
    CHECK_NEAR(StatsForEncumbrance(0.875f).MoveSpeedMul, 0.650f);
    CHECK_NEAR(StatsForEncumbrance(1.125f).MoveSpeedMul, 0.450f);

    const f32 samples_[] = {0.0f, 0.15f, 0.30f, 0.45f, 0.65f, 0.80f, 1.00f, 1.30f};
    WeightStats previous_ = StatsForEncumbrance(samples_[0]);
    CHECK_NEAR(previous_.Encumbrance, 0.0f);
    CHECK_NEAR(previous_.AccelMul, kUnencumberedAccelMul);
    CHECK_NEAR(previous_.DecelMul, kUnencumberedDecelMul);
    CHECK(previous_.Tier == WeightTier::Light);

    for (usize i_ = 1; i_ < sizeof(samples_) / sizeof(samples_[0]); ++i_) {
        const WeightStats current_ = StatsForEncumbrance(samples_[i_]);
        if (samples_[i_] < kMoveFloorEncumbrance) {
            CHECK(current_.MoveSpeedMul < previous_.MoveSpeedMul);
            CHECK(current_.AccelMul < previous_.AccelMul);
            CHECK(current_.DecelMul < previous_.DecelMul);
            CHECK(current_.MoveSpeed < previous_.MoveSpeed);
            CHECK(current_.Accel < previous_.Accel);
            CHECK(current_.Decel < previous_.Decel);
            CHECK(current_.MoveSpeedMul > kMinMoveSpeedMul);
        } else {
            CHECK_NEAR(current_.MoveSpeedMul, kMinMoveSpeedMul);
            CHECK_NEAR(current_.AccelMul, kMinAccelMul);
            CHECK_NEAR(current_.DecelMul, kMinDecelMul);
        }
        previous_ = current_;
    }

    // Accel / Decel follow the same encumbrance knots as MoveSpeedMul.
    CHECK(StatsForEncumbrance(0.125f).AccelMul < StatsForEncumbrance(0.00f).AccelMul);
    CHECK(StatsForEncumbrance(0.125f).AccelMul > StatsForEncumbrance(0.25f).AccelMul);
    CHECK(StatsForEncumbrance(0.375f).DecelMul < StatsForEncumbrance(0.25f).DecelMul);
    CHECK(StatsForEncumbrance(0.375f).DecelMul > StatsForEncumbrance(0.50f).DecelMul);

    // Named tier bounds stay labels; movement itself does not jump across 30 / 65 / 95.
    const WeightStats justBelowLight_ = StatsForLoad(30.0f, 100.0f);
    const WeightStats justAboveLight_ = StatsForLoad(30.1f, 100.0f);
    CHECK(justBelowLight_.Tier == WeightTier::Light);
    CHECK(justAboveLight_.Tier == WeightTier::Medium);
    CHECK(justAboveLight_.MoveSpeedMul < justBelowLight_.MoveSpeedMul);
    CHECK(justBelowLight_.MoveSpeedMul - justAboveLight_.MoveSpeedMul < 0.01f);

    const WeightStats justBelowHeavy_ = StatsForLoad(65.0f, 100.0f);
    const WeightStats justAboveHeavy_ = StatsForLoad(65.1f, 100.0f);
    CHECK(justBelowHeavy_.Tier == WeightTier::Medium);
    CHECK(justAboveHeavy_.Tier == WeightTier::Heavy);
    CHECK(justBelowHeavy_.MoveSpeedMul - justAboveHeavy_.MoveSpeedMul < 0.01f);

    const WeightStats justBelowOverload_ = StatsForLoad(95.0f, 100.0f);
    const WeightStats justAboveOverload_ = StatsForLoad(95.1f, 100.0f);
    CHECK(justBelowOverload_.Tier == WeightTier::Heavy);
    CHECK(justAboveOverload_.Tier == WeightTier::Overloaded);
    CHECK(justAboveOverload_.DodgeIsBrace);
    CHECK(!justBelowOverload_.DodgeIsBrace);
    CHECK(justBelowOverload_.MoveSpeedMul - justAboveOverload_.MoveSpeedMul < 0.01f);

    const WeightStats crushed_ = StatsForEncumbrance(4.0f);
    CHECK_NEAR(crushed_.MoveSpeedMul, kMinMoveSpeedMul);
    CHECK_NEAR(crushed_.AccelMul, kMinAccelMul);
    CHECK_NEAR(crushed_.DecelMul, kMinDecelMul);
    CHECK(crushed_.MoveSpeed > 0.0f);
    CHECK(crushed_.Accel > 0.0f);
    CHECK(crushed_.Decel > 0.0f);

    WeightComponent goblin_{};
    goblin_.FrameWeight = 8.0f;
    goblin_.Capacity = 20.0f;
    goblin_.Refresh(0.0f, 0.0f, 0.0f);
    const f32 emptySpeed_ = goblin_.Stats.MoveSpeedMul;
    goblin_.Refresh(0.0f, 0.0f, 22.0f);
    CHECK(goblin_.Stats.MoveSpeedMul < emptySpeed_);
    CHECK(goblin_.Stats.MoveSpeed > 0.0f);
    CHECK_NEAR(goblin_.Stats.Encumbrance, 30.0f / 20.0f);
}

TEST(BackpackTreasureChangesMoveAndStaminaNotAttackTiming)
{
    WeightComponent load_{};
    load_.Capacity = 100.0f;
    load_.Refresh(10.0f, 4.0f, 0.0f, 0.0f); // sword + empty pack
    const f32 lightSpeed_ = load_.Stats.MoveSpeed;
    const f32 lightRegen_ = load_.Stats.StaminaRegenMul;
    const f32 lightCost_ = load_.Stats.StaminaCostMul;
    const f32 lightWindup_ = load_.Stats.AttackWindupMul;
    const f32 lightActive_ = load_.Stats.AttackActiveMul;
    const f32 lightRecovery_ = load_.Stats.AttackRecoveryMul;
    CHECK_NEAR(lightWindup_, 1.0f);
    CHECK_NEAR(lightActive_, 1.0f);
    CHECK_NEAR(lightRecovery_, 1.0f);

    load_.Refresh(10.0f, 4.0f + 22.0f + 28.0f + 24.0f + 30.0f, 0.0f, 0.0f); // pack full of treasure
    CHECK(load_.Stats.MoveSpeed < lightSpeed_);
    CHECK(load_.Stats.StaminaRegenMul < lightRegen_);
    CHECK(load_.Stats.StaminaCostMul > lightCost_);
    CHECK_NEAR(load_.Stats.AttackWindupMul, lightWindup_);
    CHECK_NEAR(load_.Stats.AttackActiveMul, lightActive_);
    CHECK_NEAR(load_.Stats.AttackRecoveryMul, lightRecovery_);

    load_.Refresh(10.0f, 4.0f, 30.0f, 0.0f); // loose treasure as Wc
    CHECK(load_.Stats.MoveSpeed < lightSpeed_);
    CHECK(load_.Stats.StaminaRegenMul < lightRegen_);
    CHECK_NEAR(load_.Stats.AttackWindupMul, 1.0f);
    CHECK_NEAR(load_.Stats.AttackActiveMul, 1.0f);
    CHECK_NEAR(load_.Stats.AttackRecoveryMul, 1.0f);
}

TEST(FrameWeightDoesNotApplyArmorAttackTiming)
{
    const Entity skeleton_ = MakeSkeleton({0.0f, 0.0f});
    const Entity goblin_ = MakeGoblin({0.0f, 0.0f});
    CHECK(skeleton_.m_Weight.FrameWeight > 0.0f);
    CHECK(goblin_.m_Weight.FrameWeight > 0.0f);
    CHECK_NEAR(skeleton_.m_Inventory.ArmorWeight(), 0.0f);
    CHECK_NEAR(goblin_.m_Inventory.ArmorWeight(), 0.0f);
    CHECK_NEAR(skeleton_.m_Weight.ArmorWeight, 0.0f);
    CHECK_NEAR(goblin_.m_Weight.ArmorWeight, 0.0f);
    CHECK_NEAR(skeleton_.Stats().AttackWindupMul, 1.0f);
    CHECK_NEAR(skeleton_.Stats().AttackActiveMul, 1.0f);
    CHECK_NEAR(skeleton_.Stats().AttackRecoveryMul, 1.0f);
    CHECK_NEAR(goblin_.Stats().AttackWindupMul, 1.0f);
    CHECK_NEAR(goblin_.Stats().AttackActiveMul, 1.0f);
    CHECK_NEAR(goblin_.Stats().AttackRecoveryMul, 1.0f);

    Entity armored_ = MakePlayer();
    CHECK(armored_.m_Inventory.AddToBackpack(ItemId::HeavyArmor));
    CHECK(armored_.m_Inventory.EquipFromBackpack(ItemId::HeavyArmor));
    armored_.RefreshWeight();
    const f32 armorWeight_ = GetItem(ItemId::HeavyArmor).Weight;
    CHECK(armored_.m_Weight.ArmorWeight > 0.0f);
    CHECK_NEAR(armored_.m_Weight.ArmorWeight, armorWeight_);
    CHECK(armored_.Stats().AttackWindupMul > 1.0f);
    CHECK_NEAR(armored_.Stats().AttackWindupMul, ArmorAttackMul(armorWeight_));
    CHECK_NEAR(armored_.Stats().AttackActiveMul, ArmorAttackMul(armorWeight_));
    CHECK_NEAR(armored_.Stats().AttackRecoveryMul, ArmorAttackMul(armorWeight_));
}

TEST(HeavyArmorSlightlySlowsAttackTiming)
{
    WeightComponent bare_{};
    bare_.Capacity = 100.0f;
    bare_.Refresh(10.0f, 4.0f, 0.0f, 0.0f);

    WeightComponent armored_{};
    armored_.Capacity = 100.0f;
    armored_.Refresh(10.0f + 52.0f, 4.0f, 0.0f, 52.0f);

    CHECK(armored_.Stats.MoveSpeed < bare_.Stats.MoveSpeed);
    CHECK(armored_.Stats.StaminaRegenMul < bare_.Stats.StaminaRegenMul);
    CHECK(armored_.Stats.AttackWindupMul > bare_.Stats.AttackWindupMul);
    CHECK(armored_.Stats.AttackActiveMul > bare_.Stats.AttackActiveMul);
    CHECK(armored_.Stats.AttackRecoveryMul > bare_.Stats.AttackRecoveryMul);
    CHECK_NEAR(armored_.Stats.AttackWindupMul, ArmorAttackMul(52.0f));
    CHECK(armored_.Stats.AttackWindupMul <= kMaxArmorAttackMul);
    CHECK(armored_.Stats.AttackWindupMul < 1.20f); // slight, not the old Heavy 1.55 cliff
    CHECK(ArmorAttackMul(52.0f) > 1.0f);
    CHECK(ArmorAttackMul(0.0f) == 1.0f);
}

TEST(CreatureCapacityPresetsAndWeightTolerance)
{
    CHECK_NEAR(GetCreatureDef(CreaturePreset::Rat).Capacity, 5.0f);
    CHECK_NEAR(GetCreatureDef(CreaturePreset::Skeleton).Capacity, 20.0f);
    CHECK_NEAR(GetCreatureDef(CreaturePreset::Goblin).Capacity, 30.0f);
    CHECK_NEAR(GetCreatureDef(CreaturePreset::ArmoredKnight).Capacity, 60.0f);
    CHECK_NEAR(GetCreatureDef(CreaturePreset::Ogre).Capacity, 120.0f);
    CHECK_NEAR(GetCreatureDef(CreaturePreset::Player).AttackTimingMultiplier, 1.0f);
    CHECK_NEAR(GetCreatureDef(CreaturePreset::Rat).AttackTimingMultiplier, 0.85f);
    CHECK_NEAR(GetCreatureDef(CreaturePreset::Goblin).AttackTimingMultiplier, 0.95f);
    CHECK_NEAR(GetCreatureDef(CreaturePreset::Skeleton).AttackTimingMultiplier, 1.0f);
    CHECK_NEAR(GetCreatureDef(CreaturePreset::ArmoredKnight).AttackTimingMultiplier, 1.10f);
    CHECK_NEAR(GetCreatureDef(CreaturePreset::Ogre).AttackTimingMultiplier, 1.30f);
    CHECK_NEAR(kRatCapacity, 5.0f);
    CHECK_NEAR(kSkeletonCapacity, 20.0f);
    CHECK_NEAR(kGoblinCapacity, 30.0f);
    CHECK_NEAR(kArmoredKnightCapacity, 60.0f);
    CHECK_NEAR(kOgreCapacity, 120.0f);

    const Entity skeleton_ = MakeSkeleton({0.0f, 0.0f});
    const Entity goblin_ = MakeGoblin({0.0f, 0.0f});
    CHECK_NEAR(skeleton_.CarryCapacity(), 20.0f);
    CHECK_NEAR(goblin_.CarryCapacity(), 30.0f);
    CHECK_NEAR(skeleton_.WeightTolerance(), 1.0f);
    CHECK_NEAR(goblin_.WeightTolerance(), 1.0f);
    CHECK_NEAR(MakePlayer().WeightTolerance(), 1.0f);

    WeightComponent tolerant_{};
    tolerant_.FrameWeight = 8.0f;
    tolerant_.Capacity = 20.0f;
    tolerant_.WeightTolerance = 1.0f;
    tolerant_.Refresh(0.0f, 0.0f, 22.0f);
    const f32 standardSpeed_ = tolerant_.Stats.MoveSpeedMul;
    tolerant_.WeightTolerance = 2.0f;
    tolerant_.Refresh(0.0f, 0.0f, 22.0f);
    CHECK(tolerant_.Stats.MoveSpeedMul > standardSpeed_);
    CHECK_NEAR(tolerant_.Stats.Encumbrance, 30.0f / 40.0f);
}

TEST(DiagonalWishIsNormalized)
{
    const Emerald::Vec2 wish_ = ClampWish({1.0f, 1.0f});
    CHECK_NEAR(Emerald::Length(wish_), 1.0f);
}
