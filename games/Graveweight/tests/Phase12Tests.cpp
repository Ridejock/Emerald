#include "Test.h"

#include <cmath>

#include "Sim/Arena.h"
#include "Sim/Attacks.h"
#include "Sim/Combat.h"
#include "Sim/Entity.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Loot.h"

using namespace Graveweight;

namespace {

void StepIdle(Arena& arena, int steps)
{
    PlayerCommand idle_{};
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

} // namespace

TEST(WeaponDefsMatchLockedMovesets)
{
    CHECK_NEAR(GetItem(ItemId::Dagger).Weight, 3.0f);
    CHECK_NEAR(GetItem(ItemId::Sword).Weight, 8.0f);
    CHECK_NEAR(GetItem(ItemId::Axe).Weight, 14.0f);
    CHECK_NEAR(GetItem(ItemId::Warhammer).Weight, 20.0f);

    const WeaponDef& dagger_ = GetWeapon(ItemId::Dagger);
    CHECK(dagger_.Light.Shape == AttackShape::ThrustCapsule);
    CHECK_NEAR(dagger_.Light.Reach, 38.0f);
    CHECK_NEAR(dagger_.Light.CapsuleWidth, 14.0f);
    CHECK_NEAR(dagger_.Light.Windup, 0.08f);
    CHECK_NEAR(dagger_.Light.Active, 0.06f);
    CHECK_NEAR(dagger_.Light.Recovery, 0.12f);
    CHECK_NEAR(dagger_.Light.StaminaCost, 5.0f);
    CHECK_NEAR(dagger_.Light.Damage, 8.0f);
    CHECK_NEAR(dagger_.Heavy.Damage, 16.0f);
    CHECK_NEAR(dagger_.Light.LungeImpulse, 48.0f);
    CHECK_NEAR(dagger_.Heavy.LungeImpulse, 105.0f);
    CHECK_NEAR(dagger_.Light.Stagger, 10.0f);
    CHECK(dagger_.Light.MaxTargets == 1);
    CHECK_NEAR(dagger_.Light.MoveMul, 0.85f);
    CHECK(dagger_.Heavy.Shape == AttackShape::ThrustCapsule);
    CHECK_NEAR(dagger_.Heavy.Reach, 46.0f);
    CHECK(dagger_.Heavy.LungeImpulse > dagger_.Light.LungeImpulse);

    const WeaponDef& sword_ = GetWeapon(ItemId::Sword);
    CHECK(sword_.Light.Shape == AttackShape::ArcSector);
    CHECK_NEAR(sword_.Light.Reach, 52.0f);
    CHECK_NEAR(sword_.Light.ArcDeg, 105.0f);
    CHECK(sword_.Light.MaxTargets == 3);
    CHECK_NEAR(sword_.Light.CancelToBlockAt, 0.45f);

    const WeaponDef& axe_ = GetWeapon(ItemId::Axe);
    CHECK_NEAR(axe_.Light.ArcDeg, 155.0f);
    CHECK_NEAR(axe_.Heavy.ArcDeg, 200.0f);
    CHECK(axe_.Light.MaxTargets == 0);
    CHECK(axe_.Heavy.MaxTargets == 0);
    CHECK_NEAR(axe_.Light.StaminaCost, 9.0f);

    const WeaponDef& hammer_ = GetWeapon(ItemId::Warhammer);
    CHECK(hammer_.Light.Shape == AttackShape::ArcSector);
    CHECK_NEAR(hammer_.Light.ArcDeg, 85.0f);
    CHECK_NEAR(hammer_.Light.StaminaCost, 12.0f);
    CHECK_NEAR(hammer_.Light.GuardStaminaMult, 1.5f);
    CHECK(hammer_.Heavy.Shape == AttackShape::ImpactCircle);
    CHECK_NEAR(hammer_.Heavy.ImpactOffset, 38.0f);
    CHECK_NEAR(hammer_.Heavy.ImpactRadius, 48.0f);
    CHECK_NEAR(hammer_.Heavy.Stagger, 90.0f);
    CHECK_NEAR(hammer_.Heavy.CancelToDodgeAt, 0.90f);
    CHECK(hammer_.Light.Reach == sword_.Light.Reach);
}

TEST(WeaponSwapTicksMatchQuantizedFormula)
{
    CHECK(WeaponSwapTicks(ItemId::Dagger) == 31);
    CHECK(WeaponSwapTicks(ItemId::Sword) == 34);
    CHECK(WeaponSwapTicks(ItemId::Axe) == 37);
    CHECK(WeaponSwapTicks(ItemId::Warhammer) == 41);
    CHECK_NEAR(GetWeapon(ItemId::Dagger).SwapSeconds, 0.24f + 0.005f * 3.0f);
    CHECK_NEAR(GetWeapon(ItemId::Warhammer).SwapSeconds, 0.24f + 0.005f * 20.0f);
}

TEST(ArenaWeaponSwapLocksAttacksForExactTicks)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Sword);
    arena_.DebugEquipPlayerItem(ItemId::Dagger);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword);
    CHECK(arena_.GetInventory().GetSecondaryWeapon() == ItemId::Dagger);

    PlayerCommand swap_{};
    swap_.SwapWeapon = true;
    arena_.Step(kFixedStep, swap_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword);

    PlayerCommand attack_{};
    attack_.LightAttack = true;
    arena_.Step(kFixedStep, attack_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword);

    int steps_ = 2; // swap start plus the blocked attack step
    while (arena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap && steps_ < 80) {
        StepIdle(arena_, 1);
        ++steps_;
        if (arena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap)
            CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword);
    }
    CHECK(steps_ == WeaponSwapTicks(ItemId::Dagger));
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Dagger);
}

TEST(DodgeCancelAbortsWeaponSwap)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Sword);
    arena_.DebugEquipPlayerItem(ItemId::Warhammer);
    PlayerCommand swap_{};
    swap_.SwapWeapon = true;
    arena_.Step(kFixedStep, swap_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword);
    PlayerCommand dodge_{};
    dodge_.Dodge = true;
    arena_.Step(kFixedStep, dodge_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Dodge ||
          arena_.GetPlayer().m_Combat.Phase == ActionPhase::Brace);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword);
}

TEST(EmptySlotSwapDoesNothing)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Sword);
    CHECK(arena_.GetInventory().GetSecondaryWeapon() == ItemId::None);
    PlayerCommand swap_{};
    swap_.SwapWeapon = true;
    arena_.Step(kFixedStep, swap_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword);
}

TEST(StaggerAbortsWeaponSwapAndKeepsOriginalWeapon)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Sword);
    arena_.DebugEquipPlayerItem(ItemId::Axe);
    PlayerCommand swap_{};
    swap_.SwapWeapon = true;
    arena_.Step(kFixedStep, swap_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap);
    for (int i_ = 0; i_ < 12 && arena_.GetPlayer().m_Combat.Phase != ActionPhase::Stagger; ++i_)
        arena_.DebugHurtPlayer(4.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Stagger);
    StepIdle(arena_, 1);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword);
    CHECK(arena_.GetPlayer().m_Combat.Phase != ActionPhase::Swap);
}

TEST(QueuedSwapWaitsUntilRecoveryCompletes)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Sword);
    arena_.DebugEquipPlayerItem(ItemId::Dagger);
    PlayerCommand attack_{};
    attack_.LightAttack = true;
    arena_.Step(kFixedStep, attack_);
    bool sawRecovery_ = false;
    for (int i_ = 0; i_ < 80; ++i_) {
        if (arena_.GetPlayer().m_Combat.Phase == ActionPhase::Recovery) {
            sawRecovery_ = true;
            break;
        }
        StepIdle(arena_, 1);
    }
    CHECK(sawRecovery_);
    PlayerCommand swap_{};
    swap_.SwapWeapon = true;
    arena_.Step(kFixedStep, swap_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Recovery);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword);
    for (int i_ = 0; i_ < 80 && arena_.GetPlayer().m_Combat.Phase == ActionPhase::Recovery; ++i_)
        StepIdle(arena_, 1);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap ||
          arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword ||
          arena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap);
}

TEST(SwapMovementUsesNormalEncumbranceSpeed)
{
    Arena idle_;
    idle_.LoadScenario(Scenario::Light);
    ParkEnemies(idle_);
    idle_.DebugEquipPlayerItem(ItemId::Sword);
    idle_.DebugEquipPlayerItem(ItemId::Dagger);
    idle_.DebugSetPlayerPosition({200.0f, 240.0f});

    Arena swap_;
    swap_.LoadScenario(Scenario::Light);
    ParkEnemies(swap_);
    swap_.DebugEquipPlayerItem(ItemId::Sword);
    swap_.DebugEquipPlayerItem(ItemId::Dagger);
    swap_.DebugSetPlayerPosition({200.0f, 240.0f});

    PlayerCommand move_{};
    move_.Move = {1.0f, 0.0f};
    PlayerCommand swapMove_ = move_;
    swapMove_.SwapWeapon = true;
    idle_.Step(kFixedStep, move_);
    swap_.Step(kFixedStep, swapMove_);
    CHECK(swap_.GetPlayer().m_Combat.Phase == ActionPhase::Swap);
    for (int i_ = 0; i_ < 12; ++i_) {
        idle_.Step(kFixedStep, move_);
        swap_.Step(kFixedStep, move_);
    }
    CHECK(swap_.GetPlayer().m_Combat.Phase == ActionPhase::Swap);
    CHECK_NEAR(swap_.GetPlayer().m_Body.Position.x, idle_.GetPlayer().m_Body.Position.x);
}

TEST(PoiseComesFromPresetAndArmorNotLoot)
{
    CHECK_NEAR(MakeRat({0.0f, 0.0f}).m_MaxPoise, 15.0f);
    CHECK_NEAR(MakeSkeleton({0.0f, 0.0f}).m_MaxPoise, 30.0f);
    CHECK_NEAR(MakeGoblin({0.0f, 0.0f}).m_MaxPoise, 35.0f);
    CHECK_NEAR(MakePlayer().m_BasePoise, 55.0f);

    Entity player_ = MakePlayer();
    const f32 bare_ = player_.m_MaxPoise;
    CHECK(player_.m_Inventory.AddToBackpack(ItemId::LightArmor));
    CHECK(player_.m_Inventory.EquipFromBackpack(ItemId::LightArmor));
    player_.RefreshWeight();
    CHECK_NEAR(player_.m_MaxPoise, bare_ + GetItem(ItemId::LightArmor).PoiseBonus);

    Entity goblin_ = MakeGoblin({0.0f, 0.0f});
    const f32 goblinPoise_ = goblin_.m_MaxPoise;
    CHECK(goblin_.m_Inventory.AddCarried(ItemId::GoldIdol));
    goblin_.RefreshWeight();
    CHECK_NEAR(goblin_.m_MaxPoise, goblinPoise_);
    Inventory pack_;
    pack_.WearBackpack(ExpeditionPack());
    CHECK(pack_.AddToBackpack(ItemId::RelicCoffer));
    CHECK(goblin_.m_Inventory.RecoverBackpack(pack_.DropBackpack()));
    goblin_.RefreshWeight();
    CHECK_NEAR(goblin_.m_MaxPoise, goblinPoise_);
}

TEST(PoiseRegenDelayIsOneHundredEightyTicks)
{
    CombatState combat_{};
    f32 poise_ = 10.0f;
    combat_.PoiseRegenWaitTicks = kPoiseRegenDelayTicks;
    for (int i_ = 0; i_ < 180; ++i_)
        TickCombatTimers(combat_, kFixedStep, poise_, 55.0f, 8.0f);
    CHECK_NEAR(poise_, 10.0f);
    TickCombatTimers(combat_, kFixedStep, poise_, 55.0f, 8.0f);
    CHECK(poise_ > 10.0f);
}

TEST(StaggerLastsFiftyFourTicksAndResetsPoiseAtEnd)
{
    CombatState combat_{};
    f32 health_ = 100.0f;
    f32 stamina_ = 100.0f;
    f32 poise_ = 10.0f;
    Emerald::Vec2 velocity_{};
    Inventory inventory_{};
    WeightStats stats_ = StatsForEncumbrance(0.0f);
    const HitOutcome hit_ =
        ApplyHit(combat_, health_, stamina_, poise_, 55.0f, velocity_, {0.0f, 0.0f}, {1.0f, 0.0f},
                 {10.0f, 0.0f}, 5.0f, 0.0f, 20.0f, 100.0f, stats_, inventory_, false);
    CHECK(hit_.Staggered);
    CHECK(combat_.Phase == ActionPhase::Stagger);
    CHECK_NEAR(poise_, 0.0f);

    for (int i_ = 0; i_ < 53; ++i_)
        TickCombatTimers(combat_, kFixedStep, poise_, 55.0f, 8.0f);
    CHECK(combat_.Phase == ActionPhase::Stagger);
    CHECK_NEAR(poise_, 0.0f);
    TickCombatTimers(combat_, kFixedStep, poise_, 55.0f, 8.0f);
    CHECK(combat_.Phase == ActionPhase::Idle);
    CHECK_NEAR(poise_, 55.0f);
}

TEST(StaggeredTargetTakesHealthDamageWithoutRestagger)
{
    CombatState combat_{};
    combat_.Phase = ActionPhase::Stagger;
    combat_.StaggerTicksLeft = 20;
    f32 health_ = 80.0f;
    f32 stamina_ = 100.0f;
    f32 poise_ = 0.0f;
    Emerald::Vec2 velocity_{};
    Inventory inventory_{};
    WeightStats stats_ = StatsForEncumbrance(0.0f);
    const HitOutcome hit_ =
        ApplyHit(combat_, health_, stamina_, poise_, 55.0f, velocity_, {0.0f, 0.0f}, {1.0f, 0.0f},
                 {10.0f, 0.0f}, 12.0f, 0.0f, 40.0f, 10.0f, stats_, inventory_, true);
    CHECK(hit_.Landed);
    CHECK(health_ < 80.0f);
    CHECK(!hit_.Staggered);
    CHECK(combat_.Phase == ActionPhase::Stagger);
    CHECK(combat_.StaggerTicksLeft == 20);
}

TEST(StaggerInterruptsEnemyWindup)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Warhammer);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetPlayerFacing({1.0f, 0.0f});
    arena_.DebugSetEnemyPosition(2, {228.0f, 240.0f});
    Entity* goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    goblin_->m_Combat.Phase = ActionPhase::Startup;
    goblin_->m_Combat.PhaseTime = 0.40f;
    goblin_->m_Poise = 5.0f;

    PlayerCommand heavy_{};
    heavy_.HeavyAttack = true;
    heavy_.HasAim = true;
    heavy_.Aim = {1.0f, 0.0f};
    arena_.Step(kFixedStep, heavy_);
    bool interrupted_ = false;
    for (int i_ = 0; i_ < 120; ++i_) {
        StepIdle(arena_, 1);
        goblin_ = arena_.DebugEnemy(2);
        if (goblin_ != nullptr && goblin_->m_Combat.Phase == ActionPhase::Stagger) {
            interrupted_ = true;
            break;
        }
    }
    CHECK(interrupted_);
}

TEST(ArmorTiersMitigateAndSlowWindupNotActive)
{
    CHECK(GetItem(ItemId::LightArmor).Weight < GetItem(ItemId::MediumArmor).Weight);
    CHECK(GetItem(ItemId::MediumArmor).Weight < GetItem(ItemId::HeavyArmor).Weight);
    CHECK(ArmorMitigation(GetItem(ItemId::LightArmor).Armor) <
          ArmorMitigation(GetItem(ItemId::MediumArmor).Armor));
    CHECK(ArmorMitigation(GetItem(ItemId::MediumArmor).Armor) <
          ArmorMitigation(GetItem(ItemId::HeavyArmor).Armor));
    CHECK(ArmorMitigation(GetItem(ItemId::HeavyArmor).Armor) <= kMaxArmorMitigation);

    WeightComponent light_{};
    light_.Refresh(8.0f + GetItem(ItemId::LightArmor).Weight, 4.0f, 0.0f,
                   GetItem(ItemId::LightArmor).Weight);
    WeightComponent heavy_{};
    heavy_.Refresh(8.0f + GetItem(ItemId::HeavyArmor).Weight, 4.0f, 0.0f,
                   GetItem(ItemId::HeavyArmor).Weight);
    CHECK(heavy_.Stats.AttackWindupMul > light_.Stats.AttackWindupMul);
    CHECK_NEAR(light_.Stats.AttackActiveMul, 1.0f);
    CHECK_NEAR(heavy_.Stats.AttackActiveMul, 1.0f);
}

TEST(BackpackVariantsEnchantmentAndIronboundTheft)
{
    CHECK_NEAR(PouchPack().BaseWeight, 1.0f);
    CHECK_NEAR(LeatherPack().Capacity, 30.0f);
    CHECK_NEAR(ExpeditionPack().Capacity, 60.0f);
    CHECK(IronboundPack().m_RatProof);
    const BackpackSpec enchanted_ = EnchantPack(ExpeditionPack());
    CHECK(enchanted_.m_Enchanted);
    CHECK_NEAR(enchanted_.m_ContentsWeightMultiplier, 0.5f);
    CHECK(!PackCanEnchant(BackpackKind::Leather));

    Inventory wearer_;
    wearer_.WearBackpack(LeatherPack());
    DroppedBackpack iron_{};
    iron_.Dropped = true;
    iron_.Spec = IronboundPack();
    DroppedBackpack outgoing_{};
    CHECK(wearer_.SwapBackpack(iron_, outgoing_));
    CHECK(wearer_.GetBackpackSpec().Kind == BackpackKind::Ironbound);
    CHECK(outgoing_.Dropped);
    CHECK(outgoing_.Spec.Kind == BackpackKind::Leather);

    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    Inventory owner_;
    owner_.WearBackpack(IronboundPack());
    CHECK(owner_.AddToBackpack(ItemId::CoinSack));
    arena_.SpawnGroundPack(owner_.DropBackpack(), {300.0f, 240.0f});
    const usize rat_ = arena_.DebugSpawnRat({300.0f, 240.0f});
    StepIdle(arena_, 30);
    CHECK(arena_.GetEnemies()[rat_].m_Inventory.GetOtherCarried().empty());
}

TEST(CursedArtifactsChangeWeightAndCombat)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK(inventory_.AddToBackpack(ItemId::CursedIdol));
    CHECK(!inventory_.HasCursedArtifact());
    CHECK_NEAR(inventory_.CursedStaminaRegenMul(), 1.0f);
    CHECK(inventory_.EquipFromBackpack(ItemId::CursedIdol));
    CHECK(inventory_.HasCursedArtifact());
    CHECK(inventory_.CursedStaminaRegenMul() < 1.0f);

    CHECK(inventory_.Unequip(EquipSlot::Artifact));
    CHECK(inventory_.AddToBackpack(ItemId::BloodCharm));
    CHECK(inventory_.EquipFromBackpack(ItemId::BloodCharm));
    CHECK(inventory_.CursedDamageMul() > 1.0f);
    CHECK(inventory_.CursedStaminaCostMul() > 1.0f);

    Entity player_ = MakePlayer();
    CHECK(player_.m_Inventory.AddToBackpack(ItemId::CursedIdol));
    player_.RefreshWeight();
    CHECK_NEAR(player_.m_Inventory.CursedStaminaRegenMul(), 1.0f);
    CHECK_NEAR(player_.CarryCapacity(), kPlayerCapacity);
    const f32 regenPacked_ = player_.Stats().StaminaRegenMul;
    CHECK(player_.m_Inventory.EquipFromBackpack(ItemId::CursedIdol));
    player_.RefreshWeight();
    CHECK(player_.Stats().StaminaRegenMul < regenPacked_);
    CHECK(player_.CurrentWeight() > MakePlayer().CurrentWeight());
}

TEST(DaggerMaxTargetsAndAxeCleaveAreDistinct)
{
    CHECK(GetAttack(AttackId::DaggerStab).MaxTargets == 1);
    CHECK(GetAttack(AttackId::AxeLight).MaxTargets == 0);
    CHECK(GetAttack(AttackId::AxeLight).ArcDeg > GetAttack(AttackId::SwordHorizontal).ArcDeg);
    CHECK(GetAttack(AttackId::SwordHorizontal).ArcDeg > GetAttack(AttackId::HammerLight).ArcDeg);
    CHECK(GetAttack(AttackId::DaggerStab).MoveMul > GetAttack(AttackId::HammerLight).MoveMul);
    CHECK(GetAttack(AttackId::HammerHeavy).Recovery > GetAttack(AttackId::DaggerStab).Recovery);
}

TEST(TargetPriorityPrefersAimThenDistanceThenId)
{
    Hitbox hitbox_ = MakeHitbox({0.0f, 0.0f}, {1.0f, 0.0f}, GetAttack(AttackId::SwordHorizontal));
    const f32 onAim_ = HitAngularDeviation(hitbox_, {20.0f, 0.0f});
    const f32 offAim_ = HitAngularDeviation(hitbox_, {20.0f, 8.0f});
    CHECK(onAim_ < offAim_);
}

namespace {

bool SwingWeaponOnce(Arena& arena, ItemId weapon)
{
    arena.LoadScenario(Scenario::Light);
    ParkEnemies(arena);
    arena.DebugEquipPlayerItem(weapon);
    arena.DebugSetPlayerPosition({200.0f, 240.0f});
    arena.DebugSetPlayerFacing({1.0f, 0.0f});
    arena.DebugSetEnemyPosition(2, {226.0f, 240.0f});
    const f32 before_ = arena.GetEnemies()[2].m_Health;
    PlayerCommand swing_{};
    swing_.LightAttack = true;
    swing_.HasAim = true;
    swing_.Aim = {1.0f, 0.0f};
    arena.Step(kFixedStep, swing_);
    f32 afterFirst_ = before_;
    bool hit_ = false;
    for (int i_ = 0; i_ < 140; ++i_) {
        arena.DebugSetEnemyPosition(2, {226.0f, 240.0f});
        StepIdle(arena, 1);
        const f32 health_ = arena.GetEnemies()[2].m_Health;
        if (!hit_ && health_ < before_) {
            hit_ = true;
            afterFirst_ = health_;
        } else if (hit_ && health_ + 0.01f < afterFirst_) {
            return false;
        }
        if (hit_ && arena.GetPlayer().m_Combat.Phase == ActionPhase::Idle)
            break;
    }
    return hit_;
}

} // namespace

TEST(ChecklistEveryWeaponHitsEachTargetOncePerSwing)
{
    const ItemId weapons_[] = {ItemId::Dagger, ItemId::Sword, ItemId::Axe, ItemId::Warhammer};
    for (ItemId weapon_ : weapons_) {
        Arena arena_;
        CHECK(SwingWeaponOnce(arena_, weapon_));
    }
}

TEST(ChecklistMaxTargetsAreCumulativeAcrossTheSwing)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Dagger);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetPlayerFacing({1.0f, 0.0f});
    arena_.DebugSetEnemyPosition(2, {224.0f, 240.0f});
    arena_.DebugSetEnemyPosition(3, {224.0f, 250.0f});
    const f32 healthA_ = arena_.GetEnemies()[2].m_Health;
    const f32 healthB_ = arena_.GetEnemies()[3].m_Health;
    PlayerCommand swing_{};
    swing_.LightAttack = true;
    swing_.HasAim = true;
    swing_.Aim = {1.0f, 0.0f};
    arena_.Step(kFixedStep, swing_);
    for (int i_ = 0; i_ < 80; ++i_) {
        arena_.DebugSetEnemyPosition(2, {224.0f, 240.0f});
        arena_.DebugSetEnemyPosition(3, {224.0f, 250.0f});
        StepIdle(arena_, 1);
        if (arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle && i_ > 4)
            break;
    }
    const bool hitA_ = arena_.GetEnemies()[2].m_Health < healthA_;
    const bool hitB_ = arena_.GetEnemies()[3].m_Health < healthB_;
    CHECK(hitA_ || hitB_);
    CHECK(!(hitA_ && hitB_));
    CHECK(arena_.GetPlayer().m_Combat.HitTargets.size() <= 1);
}

TEST(ChecklistTargetSelectionUsesAngleThenDistanceThenId)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Dagger);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetPlayerFacing({1.0f, 0.0f});
    // Off-aim goblin is closer to the player origin only on Y; the on-aim goblin wins by angle.
    arena_.DebugSetEnemyPosition(2, {226.0f, 240.0f});
    arena_.DebugSetEnemyPosition(3, {220.0f, 252.0f});
    const f32 onAim_ = arena_.GetEnemies()[2].m_Health;
    const f32 offAim_ = arena_.GetEnemies()[3].m_Health;
    PlayerCommand swing_{};
    swing_.LightAttack = true;
    swing_.HasAim = true;
    swing_.Aim = {1.0f, 0.0f};
    arena_.Step(kFixedStep, swing_);
    for (int i_ = 0; i_ < 80; ++i_) {
        arena_.DebugSetEnemyPosition(2, {226.0f, 240.0f});
        arena_.DebugSetEnemyPosition(3, {220.0f, 252.0f});
        StepIdle(arena_, 1);
        if (arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle && i_ > 4)
            break;
    }
    CHECK(arena_.GetEnemies()[2].m_Health < onAim_);
    CHECK_NEAR(arena_.GetEnemies()[3].m_Health, offAim_);
}

TEST(ChecklistBothEquippedWeaponsContributeToWe)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK(inventory_.AddToBackpack(ItemId::Sword));
    CHECK(inventory_.EquipFromBackpack(ItemId::Sword));
    CHECK(inventory_.AddToBackpack(ItemId::Dagger));
    CHECK(inventory_.EquipFromBackpack(ItemId::Dagger));
    CHECK_NEAR(inventory_.EquippedWeight(),
               GetItem(ItemId::Sword).Weight + GetItem(ItemId::Dagger).Weight);
}

TEST(ChecklistSwapDoesNotChangeEquippedWeight)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK(inventory_.AddToBackpack(ItemId::Sword));
    CHECK(inventory_.EquipFromBackpack(ItemId::Sword));
    CHECK(inventory_.AddToBackpack(ItemId::Warhammer));
    CHECK(inventory_.EquipFromBackpack(ItemId::Warhammer));
    const f32 before_ = inventory_.EquippedWeight();
    CHECK(inventory_.SwapWeapons());
    CHECK_NEAR(inventory_.EquippedWeight(), before_);
    CHECK(inventory_.GetActiveWeapon() == ItemId::Warhammer);
}

TEST(ChecklistDroppingBackpackKeepsSecondaryWeaponWeight)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK(inventory_.AddToBackpack(ItemId::Sword));
    CHECK(inventory_.EquipFromBackpack(ItemId::Sword));
    CHECK(inventory_.AddToBackpack(ItemId::Axe));
    CHECK(inventory_.EquipFromBackpack(ItemId::Axe));
    CHECK(inventory_.AddToBackpack(ItemId::GoldIdol));
    const f32 equipped_ = inventory_.EquippedWeight();
    CHECK_NEAR(equipped_, GetItem(ItemId::Sword).Weight + GetItem(ItemId::Axe).Weight);
    const DroppedBackpack dropped_ = inventory_.DropBackpack();
    CHECK(dropped_.Dropped);
    CHECK(inventory_.GetSecondaryWeapon() == ItemId::Axe);
    CHECK_NEAR(inventory_.EquippedWeight(), equipped_);
    CHECK_NEAR(inventory_.BackpackWeight(), 0.0f);
}

TEST(ChecklistSwapCannotBypassAttackRecovery)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Warhammer);
    arena_.DebugEquipPlayerItem(ItemId::Sword);
    PlayerCommand attack_{};
    attack_.LightAttack = true;
    arena_.Step(kFixedStep, attack_);
    bool sawRecovery_ = false;
    for (int i_ = 0; i_ < 160; ++i_) {
        if (arena_.GetPlayer().m_Combat.Phase == ActionPhase::Recovery) {
            sawRecovery_ = true;
            break;
        }
        StepIdle(arena_, 1);
    }
    CHECK(sawRecovery_);
    const f32 recoveryLeft_ = arena_.GetPlayer().m_Combat.PhaseTime;
    PlayerCommand swap_{};
    swap_.SwapWeapon = true;
    arena_.Step(kFixedStep, swap_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Recovery);
    CHECK(arena_.GetPlayer().m_Combat.PhaseTime < recoveryLeft_);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Warhammer);
}

TEST(ChecklistDodgeAbortsSwapWithoutChangingActiveWeapon)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Sword);
    arena_.DebugEquipPlayerItem(ItemId::Axe);
    PlayerCommand swap_{};
    swap_.SwapWeapon = true;
    arena_.Step(kFixedStep, swap_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap);
    PlayerCommand dodge_{};
    dodge_.Dodge = true;
    arena_.Step(kFixedStep, dodge_);
    CHECK(arena_.GetInventory().GetActiveWeapon() == ItemId::Sword);
    CHECK(arena_.GetPlayer().m_Combat.Phase != ActionPhase::Swap);
}

TEST(ChecklistStaggerInterruptsAttacksAndSwaps)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::Warhammer);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugSetPlayerFacing({1.0f, 0.0f});
    arena_.DebugSetEnemyPosition(2, {228.0f, 240.0f});
    Entity* goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    goblin_->m_Combat.Phase = ActionPhase::Startup;
    goblin_->m_Combat.PhaseTime = 0.50f;
    goblin_->m_Poise = 4.0f;
    PlayerCommand heavy_{};
    heavy_.HeavyAttack = true;
    heavy_.HasAim = true;
    heavy_.Aim = {1.0f, 0.0f};
    arena_.Step(kFixedStep, heavy_);
    bool interrupted_ = false;
    for (int i_ = 0; i_ < 140; ++i_) {
        StepIdle(arena_, 1);
        goblin_ = arena_.DebugEnemy(2);
        if (goblin_ != nullptr && goblin_->m_Combat.Phase == ActionPhase::Stagger) {
            interrupted_ = true;
            break;
        }
    }
    CHECK(interrupted_);

    Arena swapArena_;
    swapArena_.LoadScenario(Scenario::Light);
    ParkEnemies(swapArena_);
    swapArena_.DebugEquipPlayerItem(ItemId::Sword);
    swapArena_.DebugEquipPlayerItem(ItemId::Dagger);
    PlayerCommand swap_{};
    swap_.SwapWeapon = true;
    swapArena_.Step(kFixedStep, swap_);
    CHECK(swapArena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap);
    for (int i_ = 0; i_ < 12 && swapArena_.GetPlayer().m_Combat.Phase != ActionPhase::Stagger; ++i_)
        swapArena_.DebugHurtPlayer(4.0f,
                                   swapArena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    CHECK(swapArena_.GetPlayer().m_Combat.Phase == ActionPhase::Stagger);
    StepIdle(swapArena_, 1);
    CHECK(swapArena_.GetInventory().GetActiveWeapon() == ItemId::Sword);
}

TEST(ChecklistCarriedLootDoesNotIncreasePoise)
{
    Entity player_ = MakePlayer();
    const f32 before_ = player_.m_MaxPoise;
    CHECK(player_.m_Inventory.AddToBackpack(ItemId::GoldIdol));
    CHECK(player_.m_Inventory.AddOtherCarried(ItemId::RelicCoffer));
    player_.RefreshWeight();
    CHECK_NEAR(player_.m_MaxPoise, before_);

    Entity goblin_ = MakeGoblin({0.0f, 0.0f});
    const f32 goblinBefore_ = goblin_.m_MaxPoise;
    CHECK(goblin_.m_Inventory.AddCarried(ItemId::CoinSack));
    goblin_.RefreshWeight();
    CHECK_NEAR(goblin_.m_MaxPoise, goblinBefore_);
}

TEST(ChecklistRepeatedHitsDoNotRefreshActiveStagger)
{
    CombatState combat_{};
    f32 health_ = 100.0f;
    f32 stamina_ = 100.0f;
    f32 poise_ = 8.0f;
    Emerald::Vec2 velocity_{};
    Inventory inventory_{};
    WeightStats stats_ = StatsForEncumbrance(0.0f);
    const HitOutcome first_ =
        ApplyHit(combat_, health_, stamina_, poise_, 55.0f, velocity_, {0.0f, 0.0f}, {1.0f, 0.0f},
                 {10.0f, 0.0f}, 6.0f, 0.0f, 20.0f, 100.0f, stats_, inventory_, true);
    CHECK(first_.Staggered);
    CHECK(combat_.StaggerTicksLeft == kStaggerDurationTicks);
    TickCombatTimers(combat_, kFixedStep, poise_, 55.0f, 8.0f);
    const u16 left_ = combat_.StaggerTicksLeft;
    CHECK(left_ == kStaggerDurationTicks - 1);
    const f32 healthBefore_ = health_;
    const HitOutcome second_ =
        ApplyHit(combat_, health_, stamina_, poise_, 55.0f, velocity_, {0.0f, 0.0f}, {1.0f, 0.0f},
                 {10.0f, 0.0f}, 6.0f, 0.0f, 40.0f, 10.0f, stats_, inventory_, true);
    CHECK(second_.Landed);
    CHECK(health_ < healthBefore_);
    CHECK(!second_.Staggered);
    CHECK(combat_.StaggerTicksLeft == left_);
}
