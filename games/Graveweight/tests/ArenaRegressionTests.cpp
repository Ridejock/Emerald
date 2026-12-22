#include "Test.h"

#include <Emerald/Math/Math.h>

#include "Sim/Arena.h"
#include "Sim/Combat.h"
#include "Sim/Entity.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"

using namespace Graveweight;

namespace {

PlayerCommand AimRight()
{
    PlayerCommand command_{};
    command_.HasAim = true;
    command_.Aim = {1.0f, 0.0f};
    return command_;
}

void StepIdle(Arena& arena, int steps)
{
    PlayerCommand idle_ = AimRight();
    for (int i_ = 0; i_ < steps; ++i_)
        arena.Step(kFixedStep, idle_);
}

void ParkEnemies(Arena& arena)
{
    arena.DebugSetEnemyPosition(0, {740.0f, 40.0f});
    arena.DebugSetEnemyPosition(1, {740.0f, 440.0f});
    arena.DebugSetEnemyPosition(2, {40.0f, 40.0f});
    arena.DebugSetEnemyPosition(3, {40.0f, 440.0f});
}

void WaitUntilIdle(Arena& arena, int maxSteps)
{
    for (int i_ = 0; i_ < maxSteps; ++i_) {
        if (arena.GetPlayer().m_Combat.Phase == ActionPhase::Idle)
            return;
        StepIdle(arena, 1);
    }
}

bool GroundHasItem(const Arena& arena, ItemId item)
{
    for (const GroundItem& ground_ : arena.GetGroundItems()) {
        if (ground_.Alive && ground_.Id == item)
            return true;
    }
    return false;
}

bool PackHasItem(const Arena& arena, ItemId item)
{
    for (const GroundPack& pack_ : arena.GetGroundPacks()) {
        if (!pack_.Alive)
            continue;
        for (ItemId held_ : pack_.Pack.Contents) {
            if (held_ == item)
                return true;
        }
    }
    return false;
}

bool SwingUntilHit(Arena& arena, usize enemyIndex, bool heavy)
{
    WaitUntilIdle(arena, 120);
    const f32 before_ = arena.GetEnemies()[enemyIndex].m_Health;
    PlayerCommand swing_ = AimRight();
    swing_.LightAttack = !heavy;
    swing_.HeavyAttack = heavy;
    arena.DebugSetEnemyPosition(enemyIndex, {740.0f, 40.0f});
    arena.Step(kFixedStep, swing_);
    if (arena.GetPlayer().m_Combat.Phase == ActionPhase::Idle)
        return false;
    for (int i_ = 0; i_ < 120; ++i_) {
        const bool active_ = arena.GetPlayer().m_Combat.Phase == ActionPhase::Active;
        const Emerald::Vec2 hold_ = active_ ? arena.GetPlayer().m_Body.Position + Emerald::Vec2(26.0f, 0.0f)
                                            : Emerald::Vec2{740.0f, 40.0f};
        arena.DebugSetEnemyPosition(enemyIndex, hold_);
        StepIdle(arena, 1);
        if (arena.GetEnemies()[enemyIndex].m_Health < before_)
            return true;
        if (arena.GetPlayer().m_Combat.Phase == ActionPhase::Idle && i_ > 8)
            break;
    }
    return arena.GetEnemies()[enemyIndex].m_Health < before_;
}

} // namespace

TEST(ArenaCombatLoopAcrossWeightScenarios)
{
    const Scenario scenarios_[] = {Scenario::Light, Scenario::HeavyArmor, Scenario::Overloaded};
    for (Scenario scenario_ : scenarios_) {
        Arena arena_;
        arena_.LoadScenario(scenario_);
        ParkEnemies(arena_);
        arena_.DebugSetPlayerPosition({180.0f, 240.0f});
        arena_.DebugSetPlayerFacing({1.0f, 0.0f});

        const Emerald::Vec2 start_ = arena_.GetPlayer().m_Body.Position;
        PlayerCommand move_ = AimRight();
        move_.Move = {1.0f, 0.0f};
        for (int i_ = 0; i_ < 36; ++i_)
            arena_.Step(kFixedStep, move_);
        CHECK(arena_.GetPlayer().m_Body.Position.x > start_.x + 4.0f);

        arena_.DebugSetPlayerPosition({200.0f, 240.0f});
        arena_.DebugSetEnemyPosition(0, {228.0f, 240.0f});
        CHECK(SwingUntilHit(arena_, 0, false));
        WaitUntilIdle(arena_, 80);
        arena_.DebugSetPlayerPosition({200.0f, 240.0f});
        arena_.DebugSetEnemyPosition(0, {228.0f, 240.0f});
        arena_.DebugSetPlayerFacing({1.0f, 0.0f});
        CHECK(arena_.GetEnemies()[0].m_Alive);
        CHECK(SwingUntilHit(arena_, 0, true));

        WaitUntilIdle(arena_, 100);
        arena_.DebugSetPlayerPosition({200.0f, 240.0f});
        arena_.DebugSetPlayerFacing({1.0f, 0.0f});
        PlayerCommand dodge_ = AimRight();
        dodge_.Dodge = true;
        dodge_.Move = {1.0f, 0.0f};
        arena_.Step(kFixedStep, dodge_);
        const f32 healthBeforeDodge_ = arena_.GetPlayer().m_Health;
        if (scenario_ == Scenario::Overloaded) {
            CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Brace);
            CHECK_NEAR(arena_.GetPlayerStats().DodgeDistance, 0.0f);
            CHECK_NEAR(Emerald::Length(arena_.GetPlayer().m_Body.Velocity), 0.0f);
            arena_.DebugHurtPlayer(20.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
            const f32 braceLost_ = healthBeforeDodge_ - arena_.GetPlayer().m_Health;
            CHECK(braceLost_ > 0.0f);
            CHECK(braceLost_ < 20.0f * (1.0f - kBlockMitigation));
        } else {
            CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Dodge);
            CHECK(arena_.GetPlayer().m_Combat.IFrames > 0.0f);
            arena_.DebugHurtPlayer(20.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
            CHECK_NEAR(arena_.GetPlayer().m_Health, healthBeforeDodge_);
        }

        WaitUntilIdle(arena_, 80);
        arena_.DebugSetPlayerFacing({1.0f, 0.0f});
        PlayerCommand block_ = AimRight();
        block_.Block = true;
        arena_.Step(kFixedStep, block_);
        const f32 openHealth_ = arena_.GetPlayer().m_Health;
        arena_.DebugHurtPlayer(20.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
        const f32 blockedLost_ = openHealth_ - arena_.GetPlayer().m_Health;
        CHECK(blockedLost_ > 0.0f);
        CHECK(blockedLost_ <= 20.0f * (1.0f - kBlockMitigation) + 0.05f);
    }
}

TEST(ArenaCleaveSingleHitHeavyStaggerAndDeathLoot)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::HeavyArmor);
    ParkEnemies(arena_);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetPlayerFacing({1.0f, 0.0f});
    arena_.DebugSetEnemyPosition(2, {228.0f, 228.0f});
    arena_.DebugSetEnemyPosition(3, {228.0f, 252.0f});

    const f32 healthA_ = arena_.GetEnemies()[2].m_Health;
    const f32 healthB_ = arena_.GetEnemies()[3].m_Health;
    PlayerCommand swing_ = AimRight();
    swing_.LightAttack = true;
    arena_.Step(kFixedStep, swing_);
    f32 afterA_ = healthA_;
    f32 afterB_ = healthB_;
    bool hitA_ = false;
    bool hitB_ = false;
    for (int i_ = 0; i_ < 80; ++i_) {
        StepIdle(arena_, 1);
        const f32 nowA_ = arena_.GetEnemies()[2].m_Health;
        const f32 nowB_ = arena_.GetEnemies()[3].m_Health;
        if (!hitA_ && nowA_ < healthA_) {
            hitA_ = true;
            afterA_ = nowA_;
        } else if (hitA_) {
            CHECK_NEAR(nowA_, afterA_);
        }
        if (!hitB_ && nowB_ < healthB_) {
            hitB_ = true;
            afterB_ = nowB_;
        } else if (hitB_) {
            CHECK_NEAR(nowB_, afterB_);
        }
        if (arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle && hitA_ && hitB_)
            break;
    }
    CHECK(hitA_);
    CHECK(hitB_);

    WaitUntilIdle(arena_, 40);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetEnemyPosition(2, {228.0f, 240.0f});
    arena_.DebugSetEnemyPosition(3, {740.0f, 440.0f});
    Entity* goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    CHECK(goblin_->m_Alive);
    goblin_->m_Health = goblin_->m_MaxHealth;
    goblin_->m_Poise = goblin_->m_MaxPoise;
    goblin_->m_Combat = {};
    PlayerCommand heavy_ = AimRight();
    heavy_.HeavyAttack = true;
    arena_.Step(kFixedStep, heavy_);
    bool staggered_ = false;
    bool hitStop_ = false;
    for (int i_ = 0; i_ < 100; ++i_) {
        StepIdle(arena_, 1);
        if (arena_.GetHitStop() > 0.0f)
            hitStop_ = true;
        goblin_ = arena_.DebugEnemy(2);
        if (goblin_ != nullptr && goblin_->m_Combat.Phase == ActionPhase::Stagger)
            staggered_ = true;
        if (hitStop_ && staggered_)
            break;
    }
    CHECK(hitStop_);
    CHECK(staggered_);

    goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    goblin_->m_Combat = {};
    goblin_->m_Health = goblin_->m_MaxHealth;
    arena_.SpawnGroundItem(ItemId::GoldIdol, goblin_->m_Body.Position);
    arena_.DebugSetPlayerPosition({40.0f, 400.0f});
    StepIdle(arena_, 20);
    goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    CHECK(!goblin_->m_Inventory.GetOtherCarried().empty());
    arena_.DebugKillEnemy(2);
    CHECK(!arena_.GetEnemies()[2].m_Alive);
    CHECK(GroundHasItem(arena_, ItemId::GoldIdol));
}

TEST(ArenaExhaustionGuardBreakAndRegen)
{
    Arena ready_;
    ready_.LoadScenario(Scenario::Light);
    ParkEnemies(ready_);
    ready_.DebugGivePlayerItem(ItemId::Sword);
    PlayerCommand equip_ = AimRight();
    equip_.ToggleSword = true;
    ready_.Step(kFixedStep, equip_);
    PlayerCommand light_ = AimRight();
    light_.LightAttack = true;
    ready_.Step(kFixedStep, light_);
    while (ready_.GetPlayer().m_Combat.Phase != ActionPhase::Recovery &&
           ready_.GetPlayer().m_Combat.Phase != ActionPhase::Idle) {
        StepIdle(ready_, 1);
    }
    const f32 readyRecovery_ = ready_.GetPlayer().m_Combat.PhaseTime;

    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugGivePlayerItem(ItemId::Sword);
    arena_.Step(kFixedStep, equip_);
    arena_.DebugSetPlayerFacing({1.0f, 0.0f});

    PlayerCommand block_ = AimRight();
    block_.Block = true;
    arena_.Step(kFixedStep, block_);
    for (int i_ = 0; i_ < 16 && arena_.GetPlayer().m_Stamina > 0.0f; ++i_) {
        arena_.Step(kFixedStep, block_);
        arena_.DebugSetPlayerFacing({1.0f, 0.0f});
        arena_.DebugHurtPlayer(8.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    }
    CHECK(arena_.GetPlayer().m_Stamina <= 0.0f);
    CHECK(arena_.GetPlayer().IsExhausted());
    CHECK(!arena_.GetPlayer().m_Combat.Blocking);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Stagger);

    WaitUntilIdle(arena_, 120);
    PlayerCommand dodge_ = AimRight();
    dodge_.Dodge = true;
    arena_.Step(kFixedStep, dodge_);
    CHECK(arena_.GetPlayer().m_Combat.Phase != ActionPhase::Dodge);
    CHECK(arena_.GetPlayer().m_Combat.Phase != ActionPhase::Brace);

    PlayerCommand heavy_ = AimRight();
    heavy_.HeavyAttack = true;
    arena_.Step(kFixedStep, heavy_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle);

    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetEnemyPosition(2, {226.0f, 240.0f});
    const f32 goblinHealth_ = arena_.GetEnemies()[2].m_Health;
    arena_.Step(kFixedStep, light_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Startup);
    bool connected_ = false;
    for (int i_ = 0; i_ < 80; ++i_) {
        StepIdle(arena_, 1);
        if (arena_.GetEnemies()[2].m_Health < goblinHealth_)
            connected_ = true;
        if (arena_.GetPlayer().m_Combat.Phase == ActionPhase::Recovery)
            break;
    }
    CHECK(connected_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Recovery);
    CHECK(arena_.GetPlayer().m_Combat.PhaseTime > readyRecovery_);

    arena_.DebugSetPlayerStamina(0.0f);
    const f32 delayStart_ = arena_.GetPlayer().m_Stamina;
    StepIdle(arena_, static_cast<int>(0.45f / kFixedStep));
    CHECK_NEAR(arena_.GetPlayer().m_Stamina, delayStart_);
    StepIdle(arena_, static_cast<int>(0.40f / kFixedStep));
    CHECK(arena_.GetPlayer().m_Stamina > delayStart_);
    CHECK(!arena_.GetPlayer().IsExhausted());

    Arena lightRegen_;
    lightRegen_.LoadScenario(Scenario::Light);
    ParkEnemies(lightRegen_);
    lightRegen_.DebugSetPlayerStamina(0.0f);
    StepIdle(lightRegen_, static_cast<int>(0.70f / kFixedStep));
    const f32 lightAfterDelay_ = lightRegen_.GetPlayer().m_Stamina;
    StepIdle(lightRegen_, static_cast<int>(0.50f / kFixedStep));
    const f32 lightGained_ = lightRegen_.GetPlayer().m_Stamina - lightAfterDelay_;

    Arena overloadedRegen_;
    overloadedRegen_.LoadScenario(Scenario::Overloaded);
    ParkEnemies(overloadedRegen_);
    overloadedRegen_.DebugSetPlayerStamina(0.0f);
    StepIdle(overloadedRegen_, static_cast<int>(0.70f / kFixedStep));
    const f32 overloadedAfterDelay_ = overloadedRegen_.GetPlayer().m_Stamina;
    StepIdle(overloadedRegen_, static_cast<int>(0.50f / kFixedStep));
    const f32 overloadedGained_ = overloadedRegen_.GetPlayer().m_Stamina - overloadedAfterDelay_;
    CHECK(lightGained_ > overloadedGained_);
}

TEST(ArenaDesperateEscapeGoblinTheftKillAndReclaim)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Overloaded);
    ParkEnemies(arena_);
    CHECK(arena_.GetInventory().HasBackpack());
    const f32 equippedBefore_ = arena_.GetPlayer().m_Weight.EquippedWeight;
    const f32 backpackBefore_ = arena_.GetPlayer().m_Weight.BackpackWeight;
    const f32 speedBefore_ = arena_.GetPlayerStats().MoveSpeed;
    const f32 weightBefore_ = arena_.GetPlayer().CurrentWeight();
    CHECK(backpackBefore_ > 0.0f);
    CHECK(equippedBefore_ > 0.0f);

    PlayerCommand escape_ = AimRight();
    escape_.DesperateEscape = true;
    arena_.Step(kFixedStep, escape_);
    CHECK(!arena_.GetInventory().HasBackpack());
    CHECK_NEAR(arena_.GetPlayer().m_Weight.BackpackWeight, 0.0f);
    CHECK_NEAR(arena_.GetPlayer().m_Weight.EquippedWeight, equippedBefore_);
    CHECK(arena_.GetPlayer().CurrentWeight() < weightBefore_);
    CHECK_NEAR(arena_.GetPlayer().CurrentWeight(), weightBefore_ - backpackBefore_);
    CHECK(arena_.GetPlayerStats().MoveSpeed >= speedBefore_);
    CHECK(!arena_.GetGroundPacks().empty());

    Entity* goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    const Emerald::Vec2 packPos_ = arena_.GetGroundPacks().front().Position;
    arena_.DebugSetEnemyPosition(2, packPos_);
    arena_.DebugSetPlayerPosition({40.0f, 40.0f});
    const f32 goblinSpeedBefore_ = goblin_->Stats().MoveSpeedMul;
    bool stole_ = false;
    ItemId stolen_ = ItemId::None;
    for (int i_ = 0; i_ < 90; ++i_) {
        StepIdle(arena_, 1);
        goblin_ = arena_.DebugEnemy(2);
        if (goblin_ != nullptr && !goblin_->m_Inventory.GetOtherCarried().empty()) {
            stole_ = true;
            stolen_ = goblin_->m_Inventory.GetOtherCarried().front();
            break;
        }
    }
    CHECK(stole_);
    goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    CHECK(goblin_->Stats().MoveSpeedMul < goblinSpeedBefore_);
    for (int i_ = 0; i_ < 80 && goblin_->m_Combat.Phase != ActionPhase::Idle; ++i_) {
        StepIdle(arena_, 1);
        goblin_ = arena_.DebugEnemy(2);
    }
    const Emerald::Vec2 fleeStart_ = goblin_->m_Body.Position;
    arena_.DebugSetPlayerPosition({40.0f, 40.0f});
    StepIdle(arena_, 36);
    goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    CHECK(Emerald::Distance(goblin_->m_Body.Position, fleeStart_) > 1.0f);

    arena_.DebugKillEnemy(2);
    CHECK(GroundHasItem(arena_, stolen_));

    Emerald::Vec2 itemPos_{};
    for (const GroundItem& item_ : arena_.GetGroundItems()) {
        if (item_.Alive && item_.Id == stolen_)
            itemPos_ = item_.Position;
    }
    arena_.DebugSetPlayerPosition(itemPos_);
    PlayerCommand interact_ = AimRight();
    interact_.Interact = true;
    arena_.Step(kFixedStep, interact_);
    bool recoveredItem_ = arena_.GetInventory().Count(stolen_) >= 1 ||
                          arena_.GetPlayer().m_Weight.OtherCarriedWeight > 0.0f;
    bool packAlive_ = false;
    Emerald::Vec2 recoverPos_{};
    for (const GroundPack& pack_ : arena_.GetGroundPacks()) {
        if (!pack_.Alive)
            continue;
        packAlive_ = true;
        recoverPos_ = pack_.Position;
    }
    if (packAlive_) {
        arena_.DebugSetPlayerPosition(recoverPos_);
        arena_.Step(kFixedStep, interact_);
    }
    CHECK(arena_.GetInventory().HasBackpack());
    CHECK(arena_.GetPlayer().m_Weight.BackpackWeight > 0.0f);
    if (!recoveredItem_) {
        arena_.DebugSetPlayerPosition(itemPos_);
        arena_.Step(kFixedStep, interact_);
        recoveredItem_ = arena_.GetInventory().Count(stolen_) >= 1 ||
                         arena_.GetInventory().HasInBackpack(stolen_);
    }
    CHECK(recoveredItem_);
}

TEST(ArenaIronboundBlocksRatButNotGoblin)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugSetPlayerPosition({40.0f, 400.0f});

    Inventory owner_;
    owner_.WearBackpack(IronboundPack());
    CHECK(owner_.AddToBackpack(ItemId::CoinSack));
    const DroppedBackpack iron_ = owner_.DropBackpack();
    const Emerald::Vec2 packPos_{300.0f, 240.0f};
    arena_.SpawnGroundPack(iron_, packPos_);

    const usize ratIndex_ = arena_.DebugSpawnRat(packPos_);
    StepIdle(arena_, 30);
    CHECK(PackHasItem(arena_, ItemId::CoinSack));
    const Entity& rat_ = arena_.GetEnemies()[ratIndex_];
    CHECK(rat_.m_Inventory.GetOtherCarried().empty());

    arena_.DebugSetEnemyPosition(2, packPos_);
    bool goblinStole_ = false;
    for (int i_ = 0; i_ < 40; ++i_) {
        StepIdle(arena_, 1);
        const Entity* goblin_ = arena_.DebugEnemy(2);
        if (goblin_ != nullptr && !goblin_->m_Inventory.GetOtherCarried().empty()) {
            goblinStole_ = true;
            break;
        }
    }
    CHECK(goblinStole_);
    CHECK(!PackHasItem(arena_, ItemId::CoinSack));
}
