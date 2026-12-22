#pragma once

// Reusable carry-weight component. Players and enemies share the same four tiers, so a goblin
// that picks up dropped treasure slows down under the same rules as the player.
//
// Central load: W = We + Wb + Wc
//   We = equipped / worn weight (gear, plus innate frame weight on creatures)
//   Wb = backpack weight, including the pack itself
//   Wc = other carried items (loose loot, stolen goods outside a pack)

#include <Emerald/Core/Defines.h>

namespace Graveweight {

enum class WeightTier : u8 { Light, Medium, Heavy, Overloaded };

// Inclusive upper bounds of each tier, as a percent of capacity.
inline constexpr f32 kLightMaxPercent = 30.0f;
inline constexpr f32 kMediumMaxPercent = 65.0f;
inline constexpr f32 kHeavyMaxPercent = 95.0f;

inline constexpr f32 kPlayerCapacity = 100.0f;
// Medium-tier baseline from Ervin's Phase 0 tuning pass. Other tiers scale from these.
inline constexpr f32 kBaseMoveSpeed = 180.0f;     // px/s
inline constexpr f32 kBaseAccel = 1200.0f;       // px/s^2
inline constexpr f32 kBaseDecel = 1500.0f;       // px/s^2
inline constexpr f32 kBaseDodgeDistance = 100.0f; // px
inline constexpr f32 kBaseDodgeDuration = 0.22f;  // seconds
inline constexpr f32 kBaseStaminaRegen = 20.0f;
inline constexpr f32 kBaseMaxHealth = 100.0f;
inline constexpr f32 kBaseMaxStamina = 100.0f;
inline constexpr f32 kBaseMaxPoise = 55.0f;
inline constexpr f32 kRatMaxPoise = 15.0f;
inline constexpr f32 kSkeletonMaxPoise = 30.0f;
inline constexpr f32 kGoblinMaxPoise = 35.0f;
inline constexpr f32 kHeavyBruiserMaxPoise = 90.0f;
inline constexpr f32 kPoiseRegenDelaySeconds = 1.5f;
inline constexpr f32 kStaggerStunSeconds = 0.45f;

// Medium-tier combat baselines. Live WeightStats values are tier profiles anchored here.
inline constexpr f32 kDodgeStaminaCost = 18.0f;
inline constexpr f32 kBlockStaminaCost = 8.0f;
inline constexpr f32 kDodgeIFrames = 0.12f;

inline constexpr f32 kLightDodgeDistance = 125.0f;
inline constexpr f32 kMediumDodgeDistance = 100.0f;
inline constexpr f32 kHeavyDodgeDistance = 70.0f;
inline constexpr f32 kLightDodgeIFrames = 0.14f;
inline constexpr f32 kMediumDodgeIFrames = 0.12f;
inline constexpr f32 kHeavyDodgeIFrames = 0.09f;
inline constexpr f32 kLightDodgeStaminaCost = 14.0f;
inline constexpr f32 kMediumDodgeStaminaCost = 18.0f;
inline constexpr f32 kHeavyDodgeStaminaCost = 24.0f;
inline constexpr f32 kOverloadedDodgeStaminaCost = 16.0f;
inline constexpr f32 kLightBlockStaminaCost = 10.0f;
inline constexpr f32 kMediumBlockStaminaCost = 8.0f;
inline constexpr f32 kHeavyBlockStaminaCost = 6.0f;
inline constexpr f32 kOverloadedBlockStaminaCost = 8.0f;
inline constexpr f32 kLightStaminaCostMul = 0.90f;
inline constexpr f32 kMediumStaminaCostMul = 1.00f;
inline constexpr f32 kHeavyStaminaCostMul = 1.15f;
inline constexpr f32 kOverloadedStaminaCostMul = 1.35f;

// Ervin's continuous movement anchors. Live multipliers come from piecewise-linear
// interpolation of E = W / C. Accel / Decel follow the same encumbrance knots.
inline constexpr f32 kLightMoveMul = 1.15f;       // E = 0.00
inline constexpr f32 kMoveMulAt25 = 1.00f;        // E = 0.25
inline constexpr f32 kMoveMulAt50 = 0.90f;        // E = 0.50
inline constexpr f32 kMoveMulAt75 = 0.75f;        // E = 0.75
inline constexpr f32 kOverloadedMoveMul = 0.55f;  // E = 1.00
inline constexpr f32 kMinMoveSpeedMul = 0.35f;    // E >= 1.25
inline constexpr f32 kMediumMoveMul = kMoveMulAt25;
inline constexpr f32 kHeavyMoveMul = kMoveMulAt75;
inline constexpr f32 kUnencumberedAccelMul = 1.25f;
inline constexpr f32 kUnencumberedDecelMul = 1.30f;
inline constexpr f32 kMinAccelMul = 0.22f;
inline constexpr f32 kMinDecelMul = 0.20f;
inline constexpr f32 kMoveFloorEncumbrance = 1.25f;

// Attack timing stays on the weapon AttackDef. Equipped armor adds only a slight penalty.
inline constexpr f32 kArmorAttackPenaltyPerWeight = 0.0025f; // 52W heavy armor -> +13%
inline constexpr f32 kMaxArmorAttackMul = 1.15f;
inline constexpr f32 kMinStaminaRegenMul = 0.35f;

struct WeightStats {
    WeightTier Tier = WeightTier::Light;
    f32 LoadPercent = 0.0f;
    f32 Encumbrance = 0.0f; // E = W / C
    f32 MoveSpeedMul = 1.15f;
    f32 AccelMul = 1.25f;
    f32 DecelMul = 1.25f;
    f32 MoveSpeed = kBaseMoveSpeed * 1.15f;
    f32 Accel = kBaseAccel * 1.25f;
    f32 Decel = kBaseDecel * 1.25f;
    f32 StaminaRegenMul = 1.20f;
    f32 StaminaCostMul = 0.90f;
    f32 AttackWindupMul = 1.00f;
    f32 AttackActiveMul = 1.00f;
    f32 AttackRecoveryMul = 1.00f;
    f32 DamageMul = 0.95f;
    f32 KnockbackMul = 0.90f;
    f32 PoiseDamageMul = 0.90f;
    f32 DodgeDuration = kBaseDodgeDuration;
    f32 DodgeDistance = kBaseDodgeDistance;
    f32 DodgeIFrames = kDodgeIFrames;
    f32 DodgeStaminaCost = kDodgeStaminaCost;
    f32 BlockStaminaCost = kBlockStaminaCost;
    f32 IncomingPoiseMul = 1.10f;
    f32 KnockbackResist = 0.85f;
    f32 StaggerSeconds = 0.28f;
    bool DodgeIsBrace = false;
};

// Live load on one creature. Movement, combat, and AI read Stats / TotalWeight from here;
// they never recompute W themselves.
struct WeightComponent {
    f32 FrameWeight = 0.0f;          // innate worn weight, folded into We on Refresh
    f32 EquippedWeight = 0.0f;       // We
    f32 ArmorWeight = 0.0f;          // equipped armor subset of We; slight attack-speed effect
    f32 BackpackWeight = 0.0f;       // Wb
    f32 OtherCarriedWeight = 0.0f;   // Wc
    f32 Capacity = kPlayerCapacity;
    f32 BaseMoveSpeed = kBaseMoveSpeed;
    f32 WeightTolerance = 1.0f; // 1.0 keeps E = W / C exact; higher tolerates load more
    WeightStats Stats{};

    void Refresh(f32 equippedWeight, f32 backpackWeight, f32 otherCarriedWeight,
                 f32 armorWeight = 0.0f, f32 armorAttackTimingMul = -1.0f);
    [[nodiscard]] f32 TotalWeight() const
    {
        return EquippedWeight + BackpackWeight + OtherCarriedWeight;
    }
    [[nodiscard]] f32 EffectiveCapacity() const;
};

[[nodiscard]] f32 LoadPercent(f32 weight, f32 capacity);
[[nodiscard]] f32 Encumbrance(f32 weight, f32 capacity);
[[nodiscard]] WeightTier TierFromPercent(f32 loadPercent);
[[nodiscard]] WeightTier TierFromLoad(f32 weight, f32 capacity);
[[nodiscard]] const char* TierName(WeightTier tier);
[[nodiscard]] WeightStats StatsForTier(WeightTier tier);
[[nodiscard]] WeightStats StatsForEncumbrance(f32 encumbrance);
[[nodiscard]] WeightStats StatsForLoad(f32 weight, f32 capacity);
[[nodiscard]] f32 ArmorAttackMul(f32 armorWeight);
void ApplyArmorAttackTiming(WeightStats& stats, f32 armorWeight, f32 armorAttackTimingMul = -1.0f);

} // namespace Graveweight
