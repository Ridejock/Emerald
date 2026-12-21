#include "Test.h"

#include <Emerald/Math/Math.h>

#include "Sim/Arena.h"
#include "Sim/Attacks.h"
#include "Sim/Combat.h"
#include "Sim/Entity.h"
#include "Sim/Movement.h"

using namespace Deadweight;

namespace {

void StepFor(Arena& arena, f32 seconds, const PlayerCommand& command)
{
    const int steps_ = static_cast<int>(seconds / kFixedStep) + 1;
    PlayerCommand held_ = command;
    for (int i_ = 0; i_ < steps_; ++i_) {
        arena.Step(kFixedStep, held_);
        held_.LightAttack = false;
        held_.HeavyAttack = false;
        held_.Dodge = false;
        held_.Interact = false;
        held_.Drop = false;
        held_.DesperateEscape = false;
    }
}

} // namespace

TEST(SwordMovesetIsAttackData)
{
    const AttackDef& light_ = GetAttack(AttackId::SwordHorizontal);
    const AttackDef& heavy_ = GetAttack(AttackId::SwordOverhead);
    CHECK(light_.Windup > 0.0f);
    CHECK(light_.Active > 0.0f);
    CHECK(light_.Recovery > 0.0f);
    CHECK(light_.Damage > 0.0f);
    CHECK(light_.StaminaCost > 0.0f);
    CHECK(light_.Knockback > 0.0f);
    CHECK(light_.Stagger > 0.0f);
    CHECK(!light_.Heavy);
    CHECK(heavy_.Heavy);
    CHECK(heavy_.Windup > light_.Windup);
    CHECK(heavy_.Damage > light_.Damage);
    CHECK(heavy_.Stagger > light_.Stagger);

    const AttackDef scaled_ = ScaleAttack(light_, StatsForTier(WeightTier::Heavy));
    CHECK_NEAR(scaled_.Windup, light_.Windup);
    CHECK_NEAR(scaled_.Active, light_.Active);
    CHECK_NEAR(scaled_.Recovery, light_.Recovery);
    CHECK(scaled_.Damage > light_.Damage);
    CHECK(scaled_.StaminaCost > light_.StaminaCost);
}

TEST(LightAttackDamagesEnemy)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetEnemyPosition(0, {228.0f, 240.0f});
    arena_.DebugSetPlayerFacing({1.0f, 0.0f});
    const f32 before_ = arena_.GetEnemies()[0].m_Health;
    CHECK(arena_.DebugForcePlayerHit(0));
    CHECK(arena_.GetEnemies()[0].m_Health < before_);
}

TEST(HitboxMissesWhenFacingAway)
{
    Hitbox hitbox_ = MakeHitbox({0.0f, 0.0f}, {1.0f, 0.0f}, GetAttack(AttackId::SwordHorizontal));
    CHECK(HitboxHits(hitbox_, {20.0f, 0.0f}, 10.0f));
    CHECK(!HitboxHits(hitbox_, {-20.0f, 0.0f}, 10.0f));
}

TEST(BlockingReducesIncomingDamage)
{
    Arena open_;
    open_.LoadScenario(Scenario::Light);
    const f32 openHealth_ = open_.GetPlayer().m_Health;
    open_.DebugHurtPlayer(20.0f, open_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    const f32 openLost_ = openHealth_ - open_.GetPlayer().m_Health;

    Arena guarded_;
    guarded_.LoadScenario(Scenario::HeavyArmor);
    PlayerCommand block_{};
    block_.Block = true;
    guarded_.Step(kFixedStep, block_);
    const f32 guardedHealth_ = guarded_.GetPlayer().m_Health;
    guarded_.DebugHurtPlayer(20.0f, guarded_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    const f32 guardedLost_ = guardedHealth_ - guarded_.GetPlayer().m_Health;

    CHECK(openLost_ > 0.0f);
    CHECK(guardedLost_ < openLost_);
}

TEST(HeavyArmorReducesDamageComparedWithLight)
{
    Arena light_;
    light_.LoadScenario(Scenario::Light);
    light_.DebugHurtPlayer(20.0f, {160.0f, 240.0f});
    const f32 lightLost_ = light_.GetPlayer().m_MaxHealth - light_.GetPlayer().m_Health;

    Arena heavy_;
    heavy_.LoadScenario(Scenario::HeavyArmor);
    heavy_.DebugHurtPlayer(20.0f, heavy_.GetPlayer().m_Body.Position + Emerald::Vec2(8.0f, 0.0f));
    const f32 heavyLost_ = heavy_.GetPlayer().m_MaxHealth - heavy_.GetPlayer().m_Health;
    CHECK(heavyLost_ < lightLost_);
}

TEST(GoblinPickupAppliesSharedWeightPenalty)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    Entity* goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    const WeightTier before_ = goblin_->Stats().Tier;
    const f32 speedBefore_ = goblin_->Stats().MoveSpeedMul;
    arena_.SpawnGroundItem(ItemId::GoldIdol, goblin_->m_Body.Position);
    arena_.DebugSetPlayerPosition({80.0f, 80.0f});

    PlayerCommand idle_{};
    StepFor(arena_, 0.25f, idle_);

    goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    CHECK(!goblin_->m_Inventory.GetOtherCarried().empty() || goblin_->m_Inventory.HasBackpack());
    CHECK(goblin_->m_Weight.OtherCarriedWeight > 0.0f || goblin_->m_Weight.BackpackWeight > 0.0f);
    CHECK(goblin_->Stats().Tier != before_ || goblin_->m_Weight.TotalWeight() > 8.0f);
    CHECK(goblin_->Stats().MoveSpeedMul < speedBefore_ ||
          goblin_->Stats().Tier == WeightTier::Overloaded);
    CHECK(goblin_->m_Weight.TotalWeight() > 8.0f);
    CHECK_NEAR(goblin_->m_Weight.TotalWeight(), goblin_->m_Weight.EquippedWeight +
                                                   goblin_->m_Weight.BackpackWeight +
                                                   goblin_->m_Weight.OtherCarriedWeight);
}

TEST(StaminaRegenIsSlowerWhenOverloaded)
{
    Arena light_;
    light_.LoadScenario(Scenario::Light);
    PlayerCommand dodge_{};
    dodge_.Dodge = true;
    light_.Step(kFixedStep, dodge_);
    const f32 lightStamina_ = light_.GetPlayer().m_Stamina;
    PlayerCommand idle_{};
    StepFor(light_, 1.10f, idle_);
    const f32 lightRegen_ = light_.GetPlayer().m_Stamina - lightStamina_;

    Arena overloaded_;
    overloaded_.LoadScenario(Scenario::Overloaded);
    overloaded_.Step(kFixedStep, dodge_);
    const f32 overloadedStamina_ = overloaded_.GetPlayer().m_Stamina;
    StepFor(overloaded_, 1.10f, idle_);
    const f32 overloadedRegen_ = overloaded_.GetPlayer().m_Stamina - overloadedStamina_;

    CHECK(lightRegen_ > overloadedRegen_);
}

TEST(SingleSwingHitsEachTargetOnce)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetPlayerFacing({1.0f, 0.0f});
    arena_.DebugSetEnemyPosition(0, {226.0f, 240.0f});
    arena_.DebugSetEnemyPosition(1, {700.0f, 80.0f});
    arena_.DebugSetEnemyPosition(2, {700.0f, 400.0f});
    arena_.DebugSetEnemyPosition(3, {80.0f, 80.0f});

    PlayerCommand swing_{};
    swing_.LightAttack = true;
    swing_.HasAim = true;
    swing_.Aim = {1.0f, 0.0f};
    arena_.Step(kFixedStep, swing_);

    bool damaged_ = false;
    f32 healthAfterFirst_ = arena_.GetEnemies()[0].m_Health;
    for (int i_ = 0; i_ < 80; ++i_) {
        PlayerCommand idle_{};
        idle_.HasAim = true;
        idle_.Aim = {1.0f, 0.0f};
        arena_.Step(kFixedStep, idle_);
        const f32 health_ = arena_.GetEnemies()[0].m_Health;
        if (!damaged_ && health_ < healthAfterFirst_) {
            damaged_ = true;
            healthAfterFirst_ = health_;
        } else if (damaged_) {
            CHECK_NEAR(health_, healthAfterFirst_);
        }
        if (arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle && damaged_)
            break;
    }
    CHECK(damaged_);
}

TEST(HeavyAttackStaggersWeakEnemyNotResistantOne)
{
    Arena goblinArena_;
    goblinArena_.LoadScenario(Scenario::Light);
    goblinArena_.DebugSetPlayerPosition({200.0f, 240.0f});
    goblinArena_.DebugSetPlayerFacing({1.0f, 0.0f});
    goblinArena_.DebugSetEnemyPosition(2, {228.0f, 240.0f});
    goblinArena_.DebugSetEnemyPosition(0, {700.0f, 80.0f});
    goblinArena_.DebugSetEnemyPosition(1, {700.0f, 400.0f});
    goblinArena_.DebugSetEnemyPosition(3, {80.0f, 80.0f});

    Entity* goblin_ = goblinArena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    goblin_->m_Poise = goblin_->m_MaxPoise;
    PlayerCommand heavy_{};
    heavy_.HeavyAttack = true;
    heavy_.HasAim = true;
    heavy_.Aim = {1.0f, 0.0f};
    goblinArena_.Step(kFixedStep, heavy_);
    for (int i_ = 0; i_ < 90; ++i_) {
        PlayerCommand idle_{};
        idle_.HasAim = true;
        idle_.Aim = {1.0f, 0.0f};
        goblinArena_.Step(kFixedStep, idle_);
        goblin_ = goblinArena_.DebugEnemy(2);
        if (goblin_ != nullptr && goblin_->m_Combat.Phase == ActionPhase::Stagger)
            break;
    }
    goblin_ = goblinArena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    CHECK(goblin_->m_Combat.Phase == ActionPhase::Stagger);

    Arena skeletonArena_;
    skeletonArena_.LoadScenario(Scenario::Light);
    skeletonArena_.DebugSetPlayerPosition({200.0f, 240.0f});
    skeletonArena_.DebugSetPlayerFacing({1.0f, 0.0f});
    skeletonArena_.DebugSetEnemyPosition(0, {228.0f, 240.0f});
    skeletonArena_.DebugSetEnemyPosition(1, {700.0f, 400.0f});
    skeletonArena_.DebugSetEnemyPosition(2, {700.0f, 80.0f});
    skeletonArena_.DebugSetEnemyPosition(3, {80.0f, 80.0f});
    Entity* skeleton_ = skeletonArena_.DebugEnemy(0);
    CHECK(skeleton_ != nullptr);
    skeleton_->m_Poise = skeleton_->m_MaxPoise;
    skeletonArena_.Step(kFixedStep, heavy_);
    bool skeletonStaggered_ = false;
    for (int i_ = 0; i_ < 90; ++i_) {
        PlayerCommand idle_{};
        idle_.HasAim = true;
        idle_.Aim = {1.0f, 0.0f};
        skeletonArena_.Step(kFixedStep, idle_);
        skeleton_ = skeletonArena_.DebugEnemy(0);
        if (skeleton_ != nullptr && skeleton_->m_Combat.Phase == ActionPhase::Stagger)
            skeletonStaggered_ = true;
        if (skeletonArena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle)
            break;
    }
    CHECK(!skeletonStaggered_);
}

TEST(DodgeCancelsRecoveryButNotHeavyWindup)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetEnemyPosition(0, {700.0f, 80.0f});
    arena_.DebugSetEnemyPosition(1, {700.0f, 400.0f});
    arena_.DebugSetEnemyPosition(2, {80.0f, 80.0f});
    arena_.DebugSetEnemyPosition(3, {80.0f, 400.0f});

    PlayerCommand light_{};
    light_.LightAttack = true;
    arena_.Step(kFixedStep, light_);
    bool sawRecovery_ = false;
    for (int i_ = 0; i_ < 80; ++i_) {
        PlayerCommand idle_{};
        arena_.Step(kFixedStep, idle_);
        if (arena_.GetPlayer().m_Combat.Phase == ActionPhase::Recovery) {
            sawRecovery_ = true;
            break;
        }
    }
    CHECK(sawRecovery_);
    PlayerCommand dodge_{};
    dodge_.Dodge = true;
    arena_.Step(kFixedStep, dodge_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Dodge ||
          arena_.GetPlayer().m_Combat.Phase == ActionPhase::Brace);

    Arena heavyArena_;
    heavyArena_.LoadScenario(Scenario::Light);
    heavyArena_.DebugSetPlayerPosition({200.0f, 240.0f});
    PlayerCommand heavy_{};
    heavy_.HeavyAttack = true;
    heavyArena_.Step(kFixedStep, heavy_);
    CHECK(heavyArena_.GetPlayer().m_Combat.Phase == ActionPhase::Startup);
    heavyArena_.Step(kFixedStep, dodge_);
    CHECK(heavyArena_.GetPlayer().m_Combat.Phase == ActionPhase::Startup);
}

TEST(HeavyConnectAppliesHitStop)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetPlayerFacing({1.0f, 0.0f});
    arena_.DebugSetEnemyPosition(0, {228.0f, 240.0f});
    arena_.DebugSetEnemyPosition(1, {700.0f, 400.0f});
    arena_.DebugSetEnemyPosition(2, {80.0f, 80.0f});
    arena_.DebugSetEnemyPosition(3, {80.0f, 400.0f});
    PlayerCommand heavy_{};
    heavy_.HeavyAttack = true;
    heavy_.HasAim = true;
    heavy_.Aim = {1.0f, 0.0f};
    arena_.Step(kFixedStep, heavy_);
    bool sawHitStop_ = false;
    for (int i_ = 0; i_ < 100; ++i_) {
        PlayerCommand idle_{};
        idle_.HasAim = true;
        idle_.Aim = {1.0f, 0.0f};
        arena_.Step(kFixedStep, idle_);
        if (arena_.GetHitStop() > 0.0f) {
            sawHitStop_ = true;
            break;
        }
    }
    CHECK(sawHitStop_);
}

TEST(PlayerMovesAndStopsAtWalls)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    arena_.DebugSetPlayerPosition({80.0f, 240.0f});
    PlayerCommand left_{};
    left_.Move = {-1.0f, 0.0f};
    StepFor(arena_, 1.0f, left_);
    CHECK(arena_.GetPlayer().m_Body.Position.x >= kWallThickness + arena_.GetPlayer().m_Body.Radius - 0.1f);
}

TEST(BackpackTreasureDoesNotChangeWeaponAttackTiming)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    arena_.DebugGivePlayerItem(ItemId::Sword);
    PlayerCommand equip_{};
    equip_.ToggleSword = true;
    arena_.Step(kFixedStep, equip_);

    const AttackDef before_ = ScaleAttack(arena_.GetPlayer().LightAttack(), arena_.GetPlayerStats());
    const f32 speedBefore_ = arena_.GetPlayerStats().MoveSpeed;
    const f32 regenBefore_ = arena_.GetPlayerStats().StaminaRegenMul;

    arena_.DebugGivePlayerItem(ItemId::GoldIdol);
    arena_.DebugGivePlayerItem(ItemId::CoinSack);
    arena_.DebugGivePlayerItem(ItemId::JeweledCrown);
    arena_.DebugGivePlayerItem(ItemId::RelicCoffer);

    const AttackDef after_ = ScaleAttack(arena_.GetPlayer().LightAttack(), arena_.GetPlayerStats());
    CHECK(arena_.GetPlayerStats().MoveSpeed < speedBefore_);
    CHECK(arena_.GetPlayerStats().StaminaRegenMul < regenBefore_);
    CHECK_NEAR(after_.Windup, before_.Windup);
    CHECK_NEAR(after_.Active, before_.Active);
    CHECK_NEAR(after_.Recovery, before_.Recovery);
}

TEST(StaminaCostsMatchErvinTuning)
{
    CHECK_NEAR(GetAttack(AttackId::AxeLight).StaminaCost, 9.0f);
    CHECK_NEAR(GetAttack(AttackId::HammerLight).StaminaCost, 12.0f);
    CHECK_NEAR(GetAttack(AttackId::UnarmedHeavy).StaminaCost, 18.0f);
    CHECK_NEAR(GetAttack(AttackId::SwordOverhead).StaminaCost, 18.0f);
    CHECK_NEAR(GetAttack(AttackId::AxeHeavy).StaminaCost, 22.0f);
    CHECK_NEAR(GetAttack(AttackId::HammerHeavy).StaminaCost, 28.0f);
    CHECK(GetAttack(AttackId::UnarmedHeavy).StaminaCost < GetAttack(AttackId::HammerHeavy).StaminaCost);
    CHECK_NEAR(kDodgeStaminaCost, 18.0f);
    CHECK_NEAR(kBlockStaminaCost, 8.0f);
    CHECK_NEAR(kSprintStaminaPerSecond, 6.0f);
    CHECK_NEAR(kBaseStaminaRegen, 20.0f);
    CHECK_NEAR(kStaminaRegenDelaySeconds, 0.60f);

    const WeightStats medium_ = StatsForEncumbrance(0.50f);
    CHECK_NEAR(medium_.StaminaCostMul, 1.0f);
    CHECK_NEAR(medium_.DodgeStaminaCost, 18.0f);
    CHECK_NEAR(medium_.BlockStaminaCost, 8.0f);
    CHECK_NEAR(medium_.DodgeIFrames, 0.12f);
    CHECK_NEAR(ScaleAttack(GetAttack(AttackId::AxeLight), medium_).StaminaCost, 9.0f);
    CHECK_NEAR(ScaleAttack(GetAttack(AttackId::HammerLight), medium_).StaminaCost, 12.0f);
    CHECK_NEAR(ScaleAttack(GetAttack(AttackId::HammerHeavy), medium_).StaminaCost, 28.0f);
}

TEST(TierDodgeAndStaminaProfilesMatchErvinValues)
{
    const WeightStats light_ = StatsForTier(WeightTier::Light);
    const WeightStats medium_ = StatsForTier(WeightTier::Medium);
    const WeightStats heavy_ = StatsForTier(WeightTier::Heavy);
    const WeightStats overloaded_ = StatsForTier(WeightTier::Overloaded);

    CHECK_NEAR(light_.DodgeDistance, 125.0f);
    CHECK_NEAR(medium_.DodgeDistance, 100.0f);
    CHECK_NEAR(heavy_.DodgeDistance, 70.0f);
    CHECK_NEAR(overloaded_.DodgeDistance, 0.0f);
    CHECK_NEAR(light_.DodgeIFrames, 0.14f);
    CHECK_NEAR(medium_.DodgeIFrames, 0.12f);
    CHECK_NEAR(heavy_.DodgeIFrames, 0.09f);
    CHECK_NEAR(overloaded_.DodgeIFrames, 0.0f);
    CHECK(overloaded_.DodgeIsBrace);
    CHECK(!light_.DodgeIsBrace && !medium_.DodgeIsBrace && !heavy_.DodgeIsBrace);

    CHECK_NEAR(light_.DodgeStaminaCost, 14.0f);
    CHECK_NEAR(medium_.DodgeStaminaCost, 18.0f);
    CHECK_NEAR(heavy_.DodgeStaminaCost, 24.0f);
    CHECK_NEAR(overloaded_.DodgeStaminaCost, 16.0f);
    CHECK_NEAR(light_.BlockStaminaCost, 10.0f);
    CHECK_NEAR(medium_.BlockStaminaCost, 8.0f);
    CHECK_NEAR(heavy_.BlockStaminaCost, 6.0f);
    CHECK_NEAR(overloaded_.BlockStaminaCost, 8.0f);

    CHECK_NEAR(light_.StaminaCostMul, 0.90f);
    CHECK_NEAR(medium_.StaminaCostMul, 1.00f);
    CHECK_NEAR(heavy_.StaminaCostMul, 1.15f);
    CHECK_NEAR(overloaded_.StaminaCostMul, 1.35f);
    CHECK_NEAR(ScaleAttack(GetAttack(AttackId::AxeLight), light_).StaminaCost, 9.0f * 0.90f);
    CHECK_NEAR(ScaleAttack(GetAttack(AttackId::AxeLight), medium_).StaminaCost, 9.0f * 1.00f);
    CHECK_NEAR(ScaleAttack(GetAttack(AttackId::AxeLight), heavy_).StaminaCost, 9.0f * 1.15f);
    CHECK_NEAR(ScaleAttack(GetAttack(AttackId::AxeLight), overloaded_).StaminaCost, 9.0f * 1.35f);

    auto spendDodge_ = [](const WeightStats& stats) {
        CombatState combat_{};
        f32 stamina_ = 100.0f;
        Emerald::Vec2 facing_{1.0f, 0.0f};
        Emerald::Vec2 velocity_{};
        CHECK(TryStartDodge(combat_, stamina_, facing_, velocity_, {1.0f, 0.0f}, stats));
        return 100.0f - stamina_;
    };
    CHECK_NEAR(spendDodge_(light_), 14.0f);
    CHECK_NEAR(spendDodge_(medium_), 18.0f);
    CHECK_NEAR(spendDodge_(heavy_), 24.0f);
    CHECK_NEAR(spendDodge_(overloaded_), 16.0f);

    CombatState braceCombat_{};
    f32 braceStamina_ = 100.0f;
    Emerald::Vec2 braceFacing_{1.0f, 0.0f};
    Emerald::Vec2 braceVelocity_{1.0f, 0.0f};
    CHECK(TryStartDodge(braceCombat_, braceStamina_, braceFacing_, braceVelocity_, {1.0f, 0.0f},
                        overloaded_));
    CHECK(braceCombat_.Phase == ActionPhase::Brace);
    CHECK_NEAR(braceCombat_.IFrames, 0.0f);
    CHECK_NEAR(Emerald::Length(braceVelocity_), 0.0f);

    CombatState exhaustedCombat_{};
    f32 exhaustedStamina_ = 0.0f;
    exhaustedCombat_.Exhausted = true;
    Emerald::Vec2 exhaustedFacing_{1.0f, 0.0f};
    Emerald::Vec2 exhaustedVelocity_{};
    CHECK(!TryStartDodge(exhaustedCombat_, exhaustedStamina_, exhaustedFacing_, exhaustedVelocity_,
                         {1.0f, 0.0f}, overloaded_));
    CHECK(exhaustedCombat_.Phase == ActionPhase::Idle);
}

TEST(StaminaRegenWaitsAfterSpendAndSlowsWithEncumbrance)
{
    Arena light_;
    light_.LoadScenario(Scenario::Light);
    light_.DebugSetPlayerStamina(50.0f);
    PlayerCommand dodge_{};
    dodge_.Dodge = true;
    light_.Step(kFixedStep, dodge_);
    const f32 afterSpend_ = light_.GetPlayer().m_Stamina;
    CHECK(afterSpend_ < 50.0f);
    CHECK(light_.GetPlayer().m_Combat.StaminaRegenDelay > 0.0f);

    PlayerCommand idle_{};
    StepFor(light_, 0.45f, idle_);
    CHECK_NEAR(light_.GetPlayer().m_Stamina, afterSpend_);

    StepFor(light_, 0.40f, idle_);
    CHECK(light_.GetPlayer().m_Stamina > afterSpend_);

    Arena heavy_;
    heavy_.LoadScenario(Scenario::Overloaded);
    heavy_.DebugSetPlayerStamina(50.0f);
    heavy_.Step(kFixedStep, dodge_);
    const f32 heavyAfter_ = heavy_.GetPlayer().m_Stamina;
    StepFor(heavy_, 1.10f, idle_);
    const f32 heavyRegen_ = heavy_.GetPlayer().m_Stamina - heavyAfter_;

    Arena lightAgain_;
    lightAgain_.LoadScenario(Scenario::Light);
    lightAgain_.DebugSetPlayerStamina(50.0f);
    lightAgain_.Step(kFixedStep, dodge_);
    const f32 lightAfter_ = lightAgain_.GetPlayer().m_Stamina;
    StepFor(lightAgain_, 1.10f, idle_);
    const f32 lightRegen_ = lightAgain_.GetPlayer().m_Stamina - lightAfter_;
    CHECK(lightRegen_ > heavyRegen_);
}

TEST(ExhaustionBlocksDodgeAndHeavyButAllowsLightWithRecoveryPenalty)
{
    Arena ready_;
    ready_.LoadScenario(Scenario::Light);
    ready_.DebugGivePlayerItem(ItemId::Sword);
    PlayerCommand equip_{};
    equip_.ToggleSword = true;
    ready_.Step(kFixedStep, equip_);
    PlayerCommand light_{};
    light_.LightAttack = true;
    ready_.Step(kFixedStep, light_);
    CHECK(ready_.GetPlayer().m_Combat.Phase == ActionPhase::Startup);
    while (ready_.GetPlayer().m_Combat.Phase != ActionPhase::Recovery &&
           ready_.GetPlayer().m_Combat.Phase != ActionPhase::Idle) {
        PlayerCommand idle_{};
        ready_.Step(kFixedStep, idle_);
    }
    const f32 readyRecovery_ = ready_.GetPlayer().m_Combat.PhaseTime;

    Arena exhausted_;
    exhausted_.LoadScenario(Scenario::Light);
    exhausted_.DebugGivePlayerItem(ItemId::Sword);
    exhausted_.Step(kFixedStep, equip_);
    exhausted_.DebugSetPlayerStamina(0.0f);
    CHECK(exhausted_.GetPlayer().IsExhausted());

    PlayerCommand dodge_{};
    dodge_.Dodge = true;
    exhausted_.Step(kFixedStep, dodge_);
    CHECK(exhausted_.GetPlayer().m_Combat.Phase == ActionPhase::Idle);

    PlayerCommand heavy_{};
    heavy_.HeavyAttack = true;
    exhausted_.Step(kFixedStep, heavy_);
    CHECK(exhausted_.GetPlayer().m_Combat.Phase == ActionPhase::Idle);

    exhausted_.Step(kFixedStep, light_);
    CHECK(exhausted_.GetPlayer().m_Combat.Phase == ActionPhase::Startup);
    while (exhausted_.GetPlayer().m_Combat.Phase != ActionPhase::Recovery &&
           exhausted_.GetPlayer().m_Combat.Phase != ActionPhase::Idle) {
        PlayerCommand idle_{};
        exhausted_.Step(kFixedStep, idle_);
    }
    CHECK(exhausted_.GetPlayer().m_Combat.Phase == ActionPhase::Recovery);
    CHECK(exhausted_.GetPlayer().m_Combat.PhaseTime > readyRecovery_);
}

TEST(ExhaustedBlockLetsMoreDamageThrough)
{
    Arena ready_;
    ready_.LoadScenario(Scenario::Light);
    PlayerCommand block_{};
    block_.Block = true;
    ready_.Step(kFixedStep, block_);
    const f32 readyHealth_ = ready_.GetPlayer().m_Health;
    ready_.DebugHurtPlayer(20.0f, ready_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    const f32 readyLost_ = readyHealth_ - ready_.GetPlayer().m_Health;

    Arena exhausted_;
    exhausted_.LoadScenario(Scenario::Light);
    exhausted_.DebugSetPlayerStamina(0.0f);
    exhausted_.Step(kFixedStep, block_);
    CHECK(exhausted_.GetPlayer().m_Combat.Blocking);
    const f32 exhaustedHealth_ = exhausted_.GetPlayer().m_Health;
    exhausted_.DebugHurtPlayer(20.0f,
                               exhausted_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    const f32 exhaustedLost_ = exhaustedHealth_ - exhausted_.GetPlayer().m_Health;

    CHECK(readyLost_ > 0.0f);
    CHECK(exhaustedLost_ > readyLost_);
}

TEST(DodgeIFramesAvoidDamageForTwelveHundredths)
{
    CHECK_NEAR(kDodgeIFrames, 0.12f);
    CHECK_NEAR(kLightDodgeIFrames, 0.14f);

    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    PlayerCommand dodge_{};
    dodge_.Dodge = true;
    arena_.Step(kFixedStep, dodge_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Dodge);
    CHECK_NEAR(arena_.GetPlayerStats().DodgeIFrames, kLightDodgeIFrames);
    CHECK_NEAR(arena_.GetPlayer().m_Combat.IFrames, arena_.GetPlayerStats().DodgeIFrames);

    const f32 healthBefore_ = arena_.GetPlayer().m_Health;
    arena_.DebugHurtPlayer(20.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    CHECK_NEAR(arena_.GetPlayer().m_Health, healthBefore_);

    PlayerCommand idle_{};
    StepFor(arena_, 0.15f, idle_);
    CHECK(arena_.GetPlayer().m_Combat.IFrames <= 0.0f);
    arena_.DebugHurtPlayer(20.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    CHECK(arena_.GetPlayer().m_Health < healthBefore_);
}

TEST(OverloadedBraceReducesDamageWithoutIFrames)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Overloaded);
    CHECK(arena_.GetPlayerStats().DodgeIsBrace);
    CHECK_NEAR(arena_.GetPlayerStats().DodgeDistance, 0.0f);

    PlayerCommand dodge_{};
    dodge_.Dodge = true;
    arena_.Step(kFixedStep, dodge_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Brace);
    CHECK_NEAR(arena_.GetPlayer().m_Combat.IFrames, 0.0f);
    CHECK_NEAR(Emerald::Length(arena_.GetPlayer().m_Body.Velocity), 0.0f);

    const f32 healthBefore_ = arena_.GetPlayer().m_Health;
    arena_.DebugSetPlayerFacing({1.0f, 0.0f});
    arena_.DebugHurtPlayer(20.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    const f32 lost_ = healthBefore_ - arena_.GetPlayer().m_Health;
    CHECK(lost_ > 0.0f);
    CHECK(lost_ < 20.0f * (1.0f - kBlockMitigation));
}

TEST(BlockReducesIncomingDamageBySeventyPercent)
{
    CHECK_NEAR(kBlockMitigation, 0.70f);
    CHECK_NEAR(kBlockStaminaCost, 8.0f);

    Arena open_;
    open_.LoadScenario(Scenario::Light);
    const f32 openHealth_ = open_.GetPlayer().m_Health;
    open_.DebugHurtPlayer(20.0f, open_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    const f32 openLost_ = openHealth_ - open_.GetPlayer().m_Health;
    CHECK_NEAR(openLost_, 20.0f);

    Arena guarded_;
    guarded_.LoadScenario(Scenario::Light);
    PlayerCommand block_{};
    block_.Block = true;
    guarded_.Step(kFixedStep, block_);
    const f32 staminaBefore_ = guarded_.GetPlayer().m_Stamina;
    const f32 guardedHealth_ = guarded_.GetPlayer().m_Health;
    guarded_.DebugHurtPlayer(20.0f, guarded_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    const f32 guardedLost_ = guardedHealth_ - guarded_.GetPlayer().m_Health;
    CHECK_NEAR(guardedLost_, 20.0f * (1.0f - kBlockMitigation));
    CHECK_NEAR(staminaBefore_ - guarded_.GetPlayer().m_Stamina, guarded_.GetPlayerStats().BlockStaminaCost);
    CHECK_NEAR(guarded_.GetPlayerStats().BlockStaminaCost, kLightBlockStaminaCost);
    CHECK(guardedLost_ < openLost_);
}

TEST(BlockBreaksWhenStaminaDepletes)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    PlayerCommand block_{};
    block_.Block = true;
    arena_.Step(kFixedStep, block_);
    CHECK(arena_.GetPlayer().m_Combat.Blocking);
    arena_.DebugSetPlayerStamina(arena_.GetPlayerStats().BlockStaminaCost);

    arena_.DebugHurtPlayer(20.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    CHECK(arena_.GetPlayer().m_Stamina <= 0.0f);
    CHECK(!arena_.GetPlayer().m_Combat.Blocking);
    CHECK(arena_.GetPlayer().IsExhausted());
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Stagger);
}

TEST(ArmorMitigationUsesDiminishingReturnsAndNeverCapsAtFull)
{
    CHECK_NEAR(ArmorMitigation(0.0f), 0.0f);
    CHECK(ArmorMitigation(28.0f) > 0.0f);
    CHECK(ArmorMitigation(28.0f) < 1.0f);
    CHECK(ArmorMitigation(10000.0f) < 1.0f);
    CHECK(ArmorMitigation(10000.0f) <= kMaxArmorMitigation);
    CHECK(ArmorMitigation(10000.0f) > ArmorMitigation(28.0f));

    Arena light_;
    light_.LoadScenario(Scenario::Light);
    light_.DebugHurtPlayer(20.0f, light_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    const f32 lightLost_ = light_.GetPlayer().m_MaxHealth - light_.GetPlayer().m_Health;

    Arena heavy_;
    heavy_.LoadScenario(Scenario::HeavyArmor);
    heavy_.DebugHurtPlayer(20.0f, heavy_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    const f32 heavyLost_ = heavy_.GetPlayer().m_MaxHealth - heavy_.GetPlayer().m_Health;

    CHECK(heavyLost_ < lightLost_);
    CHECK(heavyLost_ > 0.0f);
    CHECK_NEAR(heavyLost_, 20.0f * (1.0f - ArmorMitigation(heavy_.GetInventory().ArmorRating())));
}

TEST(GoblinScavengerStealsFromAbandonedPackAndEscapes)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    Entity* goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    CHECK_NEAR(goblin_->CarryCapacity(), kGoblinCapacity);

    Inventory packOwner_;
    packOwner_.WearBackpack(ExpeditionPack());
    CHECK(packOwner_.AddToBackpack(ItemId::GoldIdol));
    CHECK(packOwner_.AddToBackpack(ItemId::RelicCoffer)); // 30W, goblin capacity 30, eligible
    const DroppedBackpack dropped_ = packOwner_.DropBackpack();
    arena_.SpawnGroundPack(dropped_, goblin_->m_Body.Position);
    arena_.DebugSetPlayerPosition({80.0f, 80.0f});

    const f32 speedBefore_ = goblin_->Stats().MoveSpeedMul;
    const Emerald::Vec2 start_ = goblin_->m_Body.Position;
    PlayerCommand idle_{};
    StepFor(arena_, 0.35f, idle_);

    goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    CHECK(!goblin_->m_Inventory.GetOtherCarried().empty());
    CHECK(goblin_->m_Inventory.GetOtherCarried().front() == ItemId::RelicCoffer);
    CHECK(goblin_->m_Weight.OtherCarriedWeight > 0.0f);
    CHECK(goblin_->Stats().MoveSpeedMul < speedBefore_);
    CHECK_NEAR(goblin_->m_Weight.TotalWeight(), goblin_->m_Weight.EquippedWeight +
                                                   goblin_->m_Weight.BackpackWeight +
                                                   goblin_->m_Weight.OtherCarriedWeight);

    bool packStillHasRelic_ = false;
    for (const GroundPack& pack_ : arena_.GetGroundPacks()) {
        if (!pack_.Alive)
            continue;
        for (ItemId item_ : pack_.Pack.Contents) {
            if (item_ == ItemId::RelicCoffer)
                packStillHasRelic_ = true;
        }
    }
    CHECK(!packStillHasRelic_);

    const f32 startDist_ = Emerald::Distance(start_, arena_.GetPlayer().m_Body.Position);
    const f32 nowDist_ =
        Emerald::Distance(goblin_->m_Body.Position, arena_.GetPlayer().m_Body.Position);
    CHECK(nowDist_ > startDist_ || goblin_->m_Body.Position.x != start_.x ||
          goblin_->m_Body.Position.y != start_.y);

    arena_.DebugKillEnemy(2);
    bool droppedRelic_ = false;
    for (const GroundItem& item_ : arena_.GetGroundItems()) {
        if (item_.Alive && item_.Id == ItemId::RelicCoffer)
            droppedRelic_ = true;
    }
    CHECK(droppedRelic_);
}

TEST(HeavyArmorSlightlySlowsWeaponAttackTiming)
{
    Arena bare_;
    bare_.LoadScenario(Scenario::Light);
    bare_.DebugGivePlayerItem(ItemId::Sword);
    PlayerCommand equipSword_{};
    equipSword_.ToggleSword = true;
    bare_.Step(kFixedStep, equipSword_);
    const AttackDef bareAttack_ = ScaleAttack(bare_.GetPlayer().LightAttack(), bare_.GetPlayerStats());

    Arena armored_;
    armored_.LoadScenario(Scenario::HeavyArmor);
    const AttackDef armoredAttack_ =
        ScaleAttack(armored_.GetPlayer().LightAttack(), armored_.GetPlayerStats());

    CHECK(armoredAttack_.Windup > bareAttack_.Windup);
    CHECK_NEAR(armoredAttack_.Active, bareAttack_.Active);
    CHECK(armoredAttack_.Recovery > bareAttack_.Recovery);
    CHECK(armoredAttack_.Windup < bareAttack_.Windup * 1.20f);
    CHECK_NEAR(armored_.GetPlayerStats().AttackWindupMul, ArmorAttackMul(GetItem(ItemId::HeavyArmor).Weight));
}

TEST(CreatureAttackTimingIgnoresFrameWeight)
{
    Entity skeleton_ = MakeSkeleton({0.0f, 0.0f});
    const AttackDef before_ =
        ScaleAttack(skeleton_.LightAttack(), skeleton_.Stats(), skeleton_.m_AttackTimingMultiplier);
    skeleton_.m_Weight.FrameWeight = 80.0f;
    skeleton_.RefreshWeight();
    const AttackDef after_ =
        ScaleAttack(skeleton_.LightAttack(), skeleton_.Stats(), skeleton_.m_AttackTimingMultiplier);
    CHECK_NEAR(after_.Windup, before_.Windup);
    CHECK_NEAR(after_.Active, before_.Active);
    CHECK_NEAR(after_.Recovery, before_.Recovery);
    CHECK_NEAR(skeleton_.Stats().AttackWindupMul, 1.0f);

    Entity goblin_ = MakeGoblin({0.0f, 0.0f});
    const f32 goblinScale_ = goblin_.EffectiveAttackTimingScale();
    goblin_.m_Weight.FrameWeight = 40.0f;
    goblin_.RefreshWeight();
    CHECK_NEAR(goblin_.EffectiveAttackTimingScale(), goblinScale_);
}

TEST(CreatureAttackTimingMultiplierScalesSameWeapon)
{
    const AttackDef& sword_ = GetAttack(AttackId::SwordHorizontal);
    WeightStats bare_ = StatsForEncumbrance(0.0f);
    bare_.AttackWindupMul = 1.0f;
    bare_.AttackActiveMul = 1.0f;
    bare_.AttackRecoveryMul = 1.0f;

    const f32 playerMul_ = GetCreatureDef(CreaturePreset::Player).AttackTimingMultiplier;
    const f32 ratMul_ = GetCreatureDef(CreaturePreset::Rat).AttackTimingMultiplier;
    const f32 ogreMul_ = GetCreatureDef(CreaturePreset::Ogre).AttackTimingMultiplier;
    const AttackDef playerSwing_ = ScaleAttack(sword_, bare_, playerMul_);
    const AttackDef ratSwing_ = ScaleAttack(sword_, bare_, ratMul_);
    const AttackDef ogreSwing_ = ScaleAttack(sword_, bare_, ogreMul_);

    CHECK(ratSwing_.Windup < playerSwing_.Windup);
    CHECK(ogreSwing_.Windup > playerSwing_.Windup);
    CHECK(ogreSwing_.Windup > ratSwing_.Windup);
    CHECK_NEAR(ogreSwing_.Windup, sword_.Windup * ogreMul_);
    CHECK_NEAR(ratSwing_.Recovery, sword_.Recovery * ratMul_);

    CombatState ogreCombat_{};
    f32 ogreStamina_ = 100.0f;
    CHECK(TryStartAttack(ogreCombat_, ogreStamina_, sword_, bare_, ogreMul_));
    CHECK_NEAR(ogreCombat_.CurrentAttack.Windup, sword_.Windup * ogreMul_);
    CHECK_NEAR(ogreCombat_.PhaseTime, sword_.Windup * ogreMul_);
}

TEST(ArmorTimingComposesWithCreatureMultiplierNotBackpack)
{
    Entity armored_ = MakePlayer();
    CHECK(armored_.m_Inventory.AddToBackpack(ItemId::HeavyArmor));
    CHECK(armored_.m_Inventory.EquipFromBackpack(ItemId::HeavyArmor));
    armored_.RefreshWeight();
    const f32 armorScale_ = ArmorAttackMul(GetItem(ItemId::HeavyArmor).Weight);
    CHECK_NEAR(armored_.EffectiveAttackTimingScale(),
               armored_.m_AttackTimingMultiplier * armorScale_);

    armored_.m_AttackTimingMultiplier = GetCreatureDef(CreaturePreset::Ogre).AttackTimingMultiplier;
    CHECK_NEAR(armored_.EffectiveAttackTimingScale(),
               GetCreatureDef(CreaturePreset::Ogre).AttackTimingMultiplier * armorScale_);
    const AttackDef composed_ =
        ScaleAttack(armored_.LightAttack(), armored_.Stats(), armored_.m_AttackTimingMultiplier);
    CHECK_NEAR(composed_.Windup, armored_.LightAttack().Windup * armored_.EffectiveAttackTimingScale());

    Arena packed_;
    packed_.LoadScenario(Scenario::Light);
    packed_.DebugGivePlayerItem(ItemId::Sword);
    PlayerCommand equip_{};
    equip_.ToggleSword = true;
    packed_.Step(kFixedStep, equip_);
    const f32 timingBefore_ = packed_.GetPlayer().EffectiveAttackTimingScale();
    const f32 speedBefore_ = packed_.GetPlayerStats().MoveSpeed;
    const AttackDef swingBefore_ = ScaleAttack(packed_.GetPlayer().LightAttack(), packed_.GetPlayerStats(),
                                               packed_.GetPlayer().m_AttackTimingMultiplier);
    packed_.DebugGivePlayerItem(ItemId::GoldIdol);
    CHECK(packed_.GetPlayerStats().MoveSpeed < speedBefore_);
    CHECK_NEAR(packed_.GetPlayer().EffectiveAttackTimingScale(), timingBefore_);
    const AttackDef swingAfter_ = ScaleAttack(packed_.GetPlayer().LightAttack(), packed_.GetPlayerStats(),
                                              packed_.GetPlayer().m_AttackTimingMultiplier);
    CHECK_NEAR(swingAfter_.Windup, swingBefore_.Windup);
    CHECK_NEAR(swingAfter_.Active, swingBefore_.Active);
    CHECK_NEAR(swingAfter_.Recovery, swingBefore_.Recovery);
}

TEST(CombatReadsDodgeAndBlockValuesFromWeightStats)
{
    WeightStats stats_ = StatsForEncumbrance(0.50f);
    stats_.DodgeStaminaCost = 11.0f;
    stats_.DodgeIFrames = 0.25f;
    stats_.BlockStaminaCost = 5.0f;
    stats_.StaminaCostMul = 2.0f; // Combat must spend the WeightStats costs, not recompute them.

    CombatState dodgeCombat_{};
    f32 dodgeStamina_ = 100.0f;
    Emerald::Vec2 facing_{1.0f, 0.0f};
    Emerald::Vec2 velocity_{};
    CHECK(TryStartDodge(dodgeCombat_, dodgeStamina_, facing_, velocity_, {1.0f, 0.0f}, stats_));
    CHECK_NEAR(dodgeStamina_, 89.0f);
    CHECK_NEAR(dodgeCombat_.IFrames, 0.25f);

    CombatState blockCombat_{};
    blockCombat_.Blocking = true;
    f32 health_ = 100.0f;
    f32 blockStamina_ = 50.0f;
    f32 poise_ = 36.0f;
    Emerald::Vec2 defenderVelocity_{};
    Inventory inventory_{};
    const HitOutcome blocked_ =
        ApplyHit(blockCombat_, health_, blockStamina_, poise_, 36.0f, defenderVelocity_, {0.0f, 0.0f},
                 {1.0f, 0.0f}, {10.0f, 0.0f}, 20.0f, 0.0f, 0.0f, 100.0f, stats_, inventory_, false);
    CHECK(blocked_.Blocked);
    CHECK_NEAR(blockStamina_, 45.0f);

    WeightStats attackStats_ = StatsForEncumbrance(0.50f);
    attackStats_.StaminaCostMul = 1.50f;
    const AttackDef scaledAxe_ = ScaleAttack(GetAttack(AttackId::AxeLight), attackStats_);
    CHECK_NEAR(scaledAxe_.StaminaCost, 9.0f * 1.50f);

    CombatState attackCombat_{};
    f32 attackStamina_ = 100.0f;
    CHECK(TryStartAttack(attackCombat_, attackStamina_, GetAttack(AttackId::AxeLight), attackStats_));
    CHECK_NEAR(attackStamina_, 100.0f - scaledAxe_.StaminaCost);
}
