#include "Test.h"

#include <cmath>

#include "Sim/Arena.h"
#include "Sim/Attacks.h"
#include "Sim/Combat.h"
#include "Sim/Entity.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Loot.h"
#include "Sim/Weight.h"

using namespace Graveweight;

namespace {

void ParkEnemies(Arena& arena)
{
    arena.DebugSetEnemyPosition(0, {740.0f, 40.0f});
    arena.DebugSetEnemyPosition(1, {740.0f, 440.0f});
    arena.DebugSetEnemyPosition(2, {40.0f, 40.0f});
    arena.DebugSetEnemyPosition(3, {40.0f, 440.0f});
}

f32 HurtAmount(Inventory& inventory, f32 damage, bool blocking)
{
    CombatState combat_{};
    combat_.Blocking = blocking;
    f32 health_ = 100.0f;
    f32 stamina_ = 100.0f;
    f32 poise_ = 80.0f;
    Emerald::Vec2 velocity_{};
    WeightStats stats_ = StatsForEncumbrance(0.0f);
    const HitOutcome hit_ =
        ApplyHit(combat_, health_, stamina_, poise_, 80.0f, velocity_, {0.0f, 0.0f}, {1.0f, 0.0f},
                 {10.0f, 0.0f}, damage, 100.0f, 4.0f, 100.0f, stats_, inventory, false);
    (void)hit_;
    return 100.0f - health_;
}

f32 KnockbackAmount(Inventory& inventory)
{
    CombatState combat_{};
    f32 health_ = 100.0f;
    f32 stamina_ = 100.0f;
    f32 poise_ = 80.0f;
    Emerald::Vec2 velocity_{};
    WeightStats stats_ = StatsForEncumbrance(0.0f);
    ApplyHit(combat_, health_, stamina_, poise_, 80.0f, velocity_, {0.0f, 0.0f}, {1.0f, 0.0f},
             {10.0f, 0.0f}, 8.0f, 100.0f, 1.0f, 100.0f, stats_, inventory, false);
    return Emerald::Length(velocity_);
}

Inventory WearArmor(ItemId armor)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    inventory_.AddToBackpack(armor);
    inventory_.EquipFromBackpack(armor);
    return inventory_;
}

} // namespace

TEST(DWP1002B_ArmorMitigationMatchesDefenseFormulaAndAppliesToEnemies)
{
    CHECK_NEAR(kArmorDefenseK, 50.0f);
    CHECK_NEAR(GetItem(ItemId::LightArmor).Weight, 14.0f);
    CHECK_NEAR(GetItem(ItemId::MediumArmor).Weight, 26.0f);
    CHECK_NEAR(GetItem(ItemId::HeavyArmor).Weight, 40.0f);
    CHECK_NEAR(GetItem(ItemId::LightArmor).Armor, 10.0f);
    CHECK_NEAR(GetItem(ItemId::MediumArmor).Armor, 25.0f);
    CHECK_NEAR(GetItem(ItemId::HeavyArmor).Armor, 55.0f);
    CHECK_NEAR(ArmorMitigation(10.0f), 10.0f / 60.0f);
    CHECK_NEAR(ArmorMitigation(25.0f), 25.0f / 75.0f);
    CHECK_NEAR(ArmorMitigation(55.0f), 55.0f / 105.0f);
    CHECK(std::fabs(ArmorMitigation(10.0f) * 100.0f - 16.7f) < 0.05f);
    CHECK(std::fabs(ArmorMitigation(25.0f) * 100.0f - 33.3f) < 0.05f);
    CHECK(std::fabs(ArmorMitigation(55.0f) * 100.0f - 52.4f) < 0.05f);

    Inventory light_ = WearArmor(ItemId::LightArmor);
    Inventory heavy_ = WearArmor(ItemId::HeavyArmor);
    CHECK_NEAR(HurtAmount(light_, 30.0f, false), 30.0f * (1.0f - ArmorMitigation(10.0f)));
    CHECK_NEAR(HurtAmount(heavy_, 30.0f, false), 30.0f * (1.0f - ArmorMitigation(55.0f)));

    Entity goblin_ = MakeGoblin({0.0f, 0.0f});
    CHECK(goblin_.m_Inventory.AddCarried(ItemId::HeavyArmor));
    CHECK(goblin_.m_Inventory.EquipFromBackpack(ItemId::HeavyArmor));
    goblin_.RefreshWeight();
    CombatState combat_{};
    f32 health_ = goblin_.m_Health;
    f32 stamina_ = goblin_.m_Stamina;
    f32 poise_ = goblin_.m_Poise;
    Emerald::Vec2 velocity_{};
    const f32 before_ = health_;
    ApplyHit(combat_, health_, stamina_, poise_, goblin_.m_MaxPoise, velocity_, {0.0f, 0.0f},
             {1.0f, 0.0f}, {10.0f, 0.0f}, 30.0f, 0.0f, 1.0f, 100.0f, goblin_.Stats(),
             goblin_.m_Inventory, false);
    CHECK_NEAR(before_ - health_, 30.0f * (1.0f - ArmorMitigation(55.0f)));
}

TEST(DWP1002B_ArmorPoiseBonusesMatchRebalance)
{
    CHECK_NEAR(GetItem(ItemId::LightArmor).PoiseBonus, 6.0f);
    CHECK_NEAR(GetItem(ItemId::MediumArmor).PoiseBonus, 18.0f);
    CHECK_NEAR(GetItem(ItemId::HeavyArmor).PoiseBonus, 50.0f);

    Entity player_ = MakePlayer();
    const f32 bare_ = player_.m_MaxPoise;
    CHECK(player_.m_Inventory.AddToBackpack(ItemId::HeavyArmor));
    CHECK(player_.m_Inventory.EquipFromBackpack(ItemId::HeavyArmor));
    player_.RefreshWeight();
    CHECK_NEAR(player_.m_MaxPoise, bare_ + 50.0f);

    Entity goblin_ = MakeGoblin({0.0f, 0.0f});
    const f32 goblinBare_ = goblin_.m_MaxPoise;
    CHECK(goblin_.m_Inventory.AddCarried(ItemId::LightArmor));
    CHECK(goblin_.m_Inventory.EquipFromBackpack(ItemId::LightArmor));
    goblin_.RefreshWeight();
    CHECK_NEAR(goblin_.m_MaxPoise, goblinBare_ + 6.0f);
}

TEST(DWP1002B_ArmorKnockbackAndBlockChipResistance)
{
    CHECK_NEAR(GetItem(ItemId::LightArmor).KnockbackResist, 0.0f);
    CHECK_NEAR(GetItem(ItemId::MediumArmor).KnockbackResist, 0.15f);
    CHECK_NEAR(GetItem(ItemId::HeavyArmor).KnockbackResist, 0.35f);
    CHECK_NEAR(GetItem(ItemId::LightArmor).BlockChipResist, 0.0f);
    CHECK_NEAR(GetItem(ItemId::MediumArmor).BlockChipResist, 0.10f);
    CHECK_NEAR(GetItem(ItemId::HeavyArmor).BlockChipResist, 0.25f);

    Inventory bare_;
    Inventory light_ = WearArmor(ItemId::LightArmor);
    Inventory medium_ = WearArmor(ItemId::MediumArmor);
    Inventory heavy_ = WearArmor(ItemId::HeavyArmor);
    const f32 bareKnock_ = KnockbackAmount(bare_);
    CHECK_NEAR(KnockbackAmount(light_), bareKnock_);
    CHECK(KnockbackAmount(medium_) < bareKnock_);
    CHECK(KnockbackAmount(heavy_) < KnockbackAmount(medium_));
    CHECK_NEAR(KnockbackAmount(medium_), bareKnock_ * 0.85f);
    CHECK_NEAR(KnockbackAmount(heavy_), bareKnock_ * 0.65f);

    const f32 blockedBare_ = HurtAmount(bare_, 40.0f, true);
    const f32 postBlock_ = 40.0f * (1.0f - kBlockMitigation);
    CHECK_NEAR(blockedBare_, postBlock_);
    CHECK_NEAR(HurtAmount(light_, 40.0f, true),
               postBlock_ * (1.0f - ArmorMitigation(10.0f)));
    CHECK_NEAR(HurtAmount(medium_, 40.0f, true),
               postBlock_ * 0.90f * (1.0f - ArmorMitigation(25.0f)));
    CHECK_NEAR(HurtAmount(heavy_, 40.0f, true),
               postBlock_ * 0.75f * (1.0f - ArmorMitigation(55.0f)));
}

TEST(DWP1002B_ArmorTimingModifiersComposeWithCreatureTiming)
{
    CHECK_NEAR(GetItem(ItemId::LightArmor).AttackTimingMul, 1.00f);
    CHECK_NEAR(GetItem(ItemId::MediumArmor).AttackTimingMul, 1.05f);
    CHECK_NEAR(GetItem(ItemId::HeavyArmor).AttackTimingMul, 1.13f);

    Entity light_ = MakePlayer();
    CHECK(light_.m_Inventory.AddToBackpack(ItemId::LightArmor));
    CHECK(light_.m_Inventory.EquipFromBackpack(ItemId::LightArmor));
    light_.RefreshWeight();
    CHECK_NEAR(light_.Stats().AttackWindupMul, 1.00f);

    Entity medium_ = MakePlayer();
    CHECK(medium_.m_Inventory.AddToBackpack(ItemId::MediumArmor));
    CHECK(medium_.m_Inventory.EquipFromBackpack(ItemId::MediumArmor));
    medium_.RefreshWeight();
    CHECK_NEAR(medium_.Stats().AttackWindupMul, 1.05f);
    medium_.m_AttackTimingMultiplier = GetCreatureDef(CreaturePreset::Ogre).AttackTimingMultiplier;
    CHECK_NEAR(medium_.EffectiveAttackTimingScale(),
               GetCreatureDef(CreaturePreset::Ogre).AttackTimingMultiplier * 1.05f);

    Entity heavy_ = MakePlayer();
    CHECK(heavy_.m_Inventory.AddToBackpack(ItemId::HeavyArmor));
    CHECK(heavy_.m_Inventory.EquipFromBackpack(ItemId::HeavyArmor));
    heavy_.RefreshWeight();
    CHECK_NEAR(heavy_.Stats().AttackWindupMul, 1.13f);
    CHECK_NEAR(heavy_.Stats().AttackActiveMul, 1.0f);

    Entity goblin_ = MakeGoblin({0.0f, 0.0f});
    CHECK(goblin_.m_Inventory.AddCarried(ItemId::HeavyArmor));
    CHECK(goblin_.m_Inventory.EquipFromBackpack(ItemId::HeavyArmor));
    goblin_.RefreshWeight();
    CHECK_NEAR(goblin_.Stats().AttackWindupMul, 1.13f);
    CHECK_NEAR(goblin_.EffectiveAttackTimingScale(), goblin_.m_AttackTimingMultiplier * 1.13f);
}

TEST(DWP1002B_CursedIdolCapacityWithoutPackStorageChange)
{
    Entity player_ = MakePlayer();
    const f32 capacityBefore_ = player_.CarryCapacity();
    const f32 packBefore_ = player_.m_Inventory.GetBackpackSpec().Capacity;
    const f32 regenBefore_ = player_.Stats().StaminaRegenMul;
    CHECK(player_.m_Inventory.AddToBackpack(ItemId::CursedIdol));
    player_.RefreshWeight();
    CHECK_NEAR(player_.CarryCapacity(), capacityBefore_);
    const f32 regenPacked_ = player_.Stats().StaminaRegenMul;
    CHECK(player_.m_Inventory.EquipFromBackpack(ItemId::CursedIdol));
    player_.RefreshWeight();
    CHECK_NEAR(player_.CarryCapacity(), capacityBefore_ * 1.25f);
    CHECK_NEAR(player_.m_Inventory.GetBackpackSpec().Capacity, packBefore_);
    CHECK_NEAR(player_.m_Inventory.CursedStaminaRegenMul(), 0.70f);
    CHECK(player_.Stats().StaminaRegenMul < regenPacked_);
    (void)regenBefore_;
}

TEST(DWP1002B_BloodCharmDamageAndAttackStaminaCost)
{
    Entity player_ = MakePlayer();
    CHECK(player_.m_Inventory.AddToBackpack(ItemId::Sword));
    player_.m_Inventory.EquipFromBackpack(ItemId::Sword);
    player_.RefreshWeight();
    CHECK(player_.m_Inventory.AddToBackpack(ItemId::BloodCharm));
    CHECK_NEAR(player_.m_Inventory.CursedDamageMul(), 1.0f);
    CHECK(player_.m_Inventory.EquipFromBackpack(ItemId::BloodCharm));
    player_.RefreshWeight();
    CHECK_NEAR(player_.m_Inventory.CursedDamageMul(), 1.30f);
    CHECK_NEAR(player_.m_Inventory.CursedStaminaCostMul(), 1.25f);
    CHECK(player_.Stats().DamageMul > 1.20f);
    CHECK(player_.Stats().StaminaCostMul > 1.20f);
    const AttackDef after_ =
        ScaleAttack(player_.LightAttack(), player_.Stats(), player_.m_AttackTimingMultiplier);
    CHECK_NEAR(after_.Damage, player_.LightAttack().Damage * player_.Stats().DamageMul);
    CHECK_NEAR(after_.StaminaCost, player_.LightAttack().StaminaCost * player_.Stats().StaminaCostMul);
}

TEST(DWP1002B_GreedAmuletTreasureSaleOnlyPlusStaminaPenalties)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK_NEAR(TreasureSaleValue(ItemId::GoldIdol, inventory_), BaseSaleValue(ItemId::GoldIdol));
    CHECK_NEAR(ItemSaleValue(ItemId::Sword, inventory_), BaseSaleValue(ItemId::Sword));
    CHECK(inventory_.AddToBackpack(ItemId::GreedAmulet));
    CHECK_NEAR(TreasureSaleValue(ItemId::GoldIdol, inventory_), BaseSaleValue(ItemId::GoldIdol));
    CHECK(inventory_.EquipFromBackpack(ItemId::GreedAmulet));
    CHECK_NEAR(TreasureSaleValue(ItemId::GoldIdol, inventory_), BaseSaleValue(ItemId::GoldIdol) * 1.50f);
    CHECK_NEAR(ItemSaleValue(ItemId::Sword, inventory_), BaseSaleValue(ItemId::Sword));
    CHECK_NEAR(ItemSaleValue(ItemId::HeavyArmor, inventory_), BaseSaleValue(ItemId::HeavyArmor));

    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugEquipPlayerItem(ItemId::GreedAmulet);
    CHECK(arena_.GetInventory().GetArtifact() == ItemId::GreedAmulet);
    const u32 beforeCount_ = arena_.GetInventory().Count(ItemId::CoinSack);
    arena_.DebugSetPlayerPosition({400.0f, 240.0f});
    arena_.SpawnGroundItem(ItemId::CoinSack, {400.0f, 240.0f});
    PlayerCommand loot_{};
    loot_.Interact = true;
    arena_.Step(kFixedStep, loot_);
    CHECK(arena_.GetInventory().Count(ItemId::CoinSack) == beforeCount_ + 1);
    CHECK_NEAR(TreasureSaleValue(ItemId::CoinSack, arena_.GetInventory()),
               BaseSaleValue(ItemId::CoinSack) * 1.50f);

    Entity player_ = MakePlayer();
    CHECK(player_.m_Inventory.AddToBackpack(ItemId::GreedAmulet));
    player_.RefreshWeight();
    const f32 regenPacked_ = player_.Stats().StaminaRegenMul;
    const f32 costPacked_ = player_.Stats().StaminaCostMul;
    CHECK(player_.m_Inventory.EquipFromBackpack(ItemId::GreedAmulet));
    player_.RefreshWeight();
    CHECK_NEAR(player_.Stats().StaminaRegenMul, regenPacked_ * 0.85f);
    CHECK_NEAR(player_.Stats().StaminaCostMul, costPacked_ * 1.10f);
}

TEST(DWP1002B_InactiveArtifactsProvideNoBonusesOrDrawbacks)
{
    Entity player_ = MakePlayer();
    const f32 capacityBefore_ = player_.CarryCapacity();
    CHECK(player_.m_Inventory.AddToBackpack(ItemId::BloodCharm));
    CHECK(player_.m_Inventory.AddToBackpack(ItemId::CursedIdol));
    CHECK(player_.m_Inventory.AddOtherCarried(ItemId::GreedAmulet));
    player_.RefreshWeight();
    CHECK_NEAR(player_.CarryCapacity(), capacityBefore_);
    CHECK_NEAR(player_.m_Inventory.CursedDamageMul(), 1.0f);
    CHECK_NEAR(player_.m_Inventory.CursedStaminaRegenMul(), 1.0f);
    CHECK_NEAR(player_.m_Inventory.CursedStaminaCostMul(), 1.0f);
    CHECK_NEAR(player_.m_Inventory.CarryCapacityMul(), 1.0f);
    CHECK_NEAR(player_.m_Inventory.StaminaActionCostMul(), 1.0f);
    CHECK_NEAR(player_.m_Inventory.TreasureSaleMul(), 1.0f);
    CHECK(!player_.m_Inventory.HasCursedArtifact());
}

TEST(DWP1002B_BoundArtifactsCannotBeUnequippedDroppedTransferredOrReplaced)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK(inventory_.AddToBackpack(ItemId::GreedAmulet));
    CHECK(inventory_.AddToBackpack(ItemId::BloodCharm));
    CHECK(inventory_.EquipFromBackpack(ItemId::GreedAmulet));
    CHECK(inventory_.GetArtifact() == ItemId::GreedAmulet);
    CHECK(!inventory_.Unequip(EquipSlot::Artifact));
    CHECK(inventory_.GetArtifact() == ItemId::GreedAmulet);
    CHECK(inventory_.DropItem(ItemId::GreedAmulet) == ItemId::None);
    CHECK(!inventory_.TransferItem(ItemId::GreedAmulet));
    CHECK(!inventory_.EquipFromBackpack(ItemId::BloodCharm));
    CHECK(inventory_.GetArtifact() == ItemId::GreedAmulet);
    CHECK(inventory_.HasInBackpack(ItemId::BloodCharm));

    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    arena_.DebugEquipPlayerItem(ItemId::GreedAmulet);
    CHECK(arena_.GetInventory().GetArtifact() == ItemId::GreedAmulet);
    arena_.Reset();
    CHECK(arena_.GetInventory().GetArtifact() == ItemId::None);
}

TEST(DWP1002B_EquipmentTransfersConserveItemsAndTotalWeight)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK(inventory_.AddToBackpack(ItemId::Sword));
    CHECK(inventory_.AddToBackpack(ItemId::Shield));
    CHECK(inventory_.AddToBackpack(ItemId::LightArmor));
    const u32 countBefore_ = inventory_.ItemCount();
    const f32 weightBefore_ = inventory_.TotalWeight();
    CHECK(inventory_.EquipFromBackpack(ItemId::Sword));
    CHECK(inventory_.TransferItem(ItemId::Shield));
    CHECK(inventory_.Unequip(EquipSlot::Offhand));
    CHECK(inventory_.EquipFromBackpack(ItemId::LightArmor));
    CHECK(inventory_.ItemCount() == countBefore_);
    CHECK_NEAR(inventory_.TotalWeight(), weightBefore_);
}

TEST(DWP1002B_InsufficientBackpackCapacityRejectsTransactionsAtomically)
{
    Inventory inventory_;
    inventory_.WearBackpack(PouchPack());
    CHECK(inventory_.AddToBackpack(ItemId::Draught));
    CHECK(inventory_.AddToBackpack(ItemId::Dagger));
    CHECK(inventory_.EquipFromBackpack(ItemId::Dagger));
    CHECK(inventory_.AddToBackpack(ItemId::Draught));
    CHECK(inventory_.AddToBackpack(ItemId::Draught));
    const ItemId weaponBefore_ = inventory_.GetPrimaryWeapon();
    const usize packBefore_ = inventory_.GetBackpack().size();
    const f32 weightBefore_ = inventory_.TotalWeight();
    CHECK(!inventory_.Unequip(EquipSlot::Weapon));
    CHECK(inventory_.GetPrimaryWeapon() == weaponBefore_);
    CHECK(inventory_.GetBackpack().size() == packBefore_);
    CHECK_NEAR(inventory_.TotalWeight(), weightBefore_);
}

TEST(DWP1002B_TwoHandedWeaponAndOffhandConflictsResolveSafely)
{
    CHECK(IsTwoHanded(ItemId::Warhammer));
    CHECK(GetWeapon(ItemId::Warhammer).TwoHanded);
    CHECK(!IsTwoHanded(ItemId::Sword));

    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK(inventory_.AddToBackpack(ItemId::Warhammer));
    CHECK(inventory_.AddToBackpack(ItemId::Shield));
    CHECK(inventory_.EquipFromBackpack(ItemId::Shield));
    CHECK(inventory_.EquipFromBackpack(ItemId::Warhammer));
    CHECK(inventory_.GetPrimaryWeapon() == ItemId::Warhammer);
    CHECK(inventory_.GetEquipped(EquipSlot::Offhand) == ItemId::None);
    CHECK(inventory_.HasInBackpack(ItemId::Shield));

    CHECK(inventory_.Unequip(EquipSlot::Weapon));
    CHECK(inventory_.EquipFromBackpack(ItemId::Warhammer));
    CHECK(inventory_.GetEquipped(EquipSlot::Offhand) == ItemId::None);
    CHECK(!inventory_.HasShield());
    CHECK(inventory_.EquipFromBackpack(ItemId::Shield));
    CHECK(inventory_.GetPrimaryWeapon() != ItemId::Warhammer ||
          inventory_.GetEquipped(EquipSlot::Offhand) == ItemId::None);
    CHECK(!(inventory_.GetPrimaryWeapon() == ItemId::Warhammer && inventory_.HasShield()));

    Inventory tight_;
    tight_.WearBackpack(LeatherPack());
    CHECK(tight_.AddToBackpack(ItemId::Shield));
    CHECK(tight_.EquipFromBackpack(ItemId::Shield));
    CHECK(tight_.AddToBackpack(ItemId::GoldIdol));
    CHECK(tight_.AddOtherCarried(ItemId::Warhammer));
    const ItemId primaryBefore_ = tight_.GetPrimaryWeapon();
    const ItemId offhandBefore_ = tight_.GetEquipped(EquipSlot::Offhand);
    const usize packBefore_ = tight_.GetBackpack().size();
    CHECK(!tight_.EquipFromBackpack(ItemId::Warhammer));
    CHECK(tight_.GetPrimaryWeapon() == primaryBefore_);
    CHECK(tight_.GetEquipped(EquipSlot::Offhand) == offhandBefore_);
    CHECK(tight_.GetBackpack().size() == packBefore_);
    CHECK(tight_.HasShield());
    CHECK(tight_.GetOtherCarried().size() == 1);
}

TEST(DWP1002B_InventoryPreviewsMatchResultingSimulationStatistics)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugGivePlayerItem(ItemId::MediumArmor);
    arena_.SetInventoryOpen(true);
    const StatPreview preview_ = arena_.PreviewEquip(ItemId::MediumArmor);
    CHECK(arena_.TryInventoryEquip(ItemId::MediumArmor));
    const StatPreview actual_ = arena_.PreviewCurrentStats();
    CHECK_NEAR(preview_.TotalWeight, actual_.TotalWeight);
    CHECK(preview_.Tier == actual_.Tier);
    CHECK_NEAR(preview_.Defense, actual_.Defense);
    CHECK_NEAR(preview_.Poise, actual_.Poise);
    CHECK_NEAR(preview_.Damage, actual_.Damage);
    CHECK_NEAR(preview_.AttackTiming, actual_.AttackTiming);
    CHECK_NEAR(preview_.MoveSpeed, actual_.MoveSpeed);
    CHECK_NEAR(preview_.StaminaRegen, actual_.StaminaRegen);
    CHECK_NEAR(preview_.StaminaCostMul, actual_.StaminaCostMul);
}

TEST(DWP1002B_DroppedBackpackContentsCannotBeAccessedRemotely)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugGivePlayerItem(ItemId::CoinSack);
    CHECK(arena_.GetInventory().HasInBackpack(ItemId::CoinSack));
    PlayerCommand escape_{};
    escape_.DesperateEscape = true;
    arena_.Step(kFixedStep, escape_);
    CHECK(!arena_.GetInventory().HasBackpack());
    CHECK(!arena_.CanAccessWornBackpackContents());
    CHECK(!arena_.GetInventory().HasInBackpack(ItemId::CoinSack));
    arena_.SetInventoryOpen(true);
    CHECK(!arena_.TryInventoryEquip(ItemId::CoinSack));
    CHECK(arena_.GetInventory().GetEquipped(EquipSlot::Armor) == ItemId::None);

    bool packHasGold_ = false;
    for (const GroundPack& pack_ : arena_.GetGroundPacks()) {
        if (!pack_.Alive)
            continue;
        for (ItemId item_ : pack_.Pack.Contents) {
            if (item_ == ItemId::CoinSack)
                packHasGold_ = true;
        }
    }
    CHECK(packHasGold_);
}

TEST(DWP1002B_RatAndGoblinTheftRulesRemainUnchanged)
{
    CHECK(IronboundPack().m_RatProof);
    CHECK(!PackAllowsTheft(IronboundPack(), ThiefKind::Rat));
    CHECK(PackAllowsTheft(IronboundPack(), ThiefKind::Goblin));
    CHECK(PackAllowsTheft(LeatherPack(), ThiefKind::Rat));
    CHECK(PackAllowsTheft(PouchPack(), ThiefKind::Goblin));
    CHECK(PackAllowsTheft(ExpeditionPack(), ThiefKind::Rat));

    DroppedBackpack iron_{};
    iron_.Dropped = true;
    iron_.Spec = IronboundPack();
    iron_.Contents.push_back(ItemId::Draught);
    LootWorld loot_;
    loot_.SpawnPack(iron_, {0.0f, 0.0f});
    GroundPack* pack_ = loot_.FindNearestPack({0.0f, 0.0f}, 8.0f, 0.0f);
    CHECK(pack_ != nullptr);
    Inventory rat_;
    rat_.LeaveWithoutBackpack();
    CHECK(loot_.StealBestFromPack(rat_, *pack_, kRatCapacity, ThiefKind::Rat) == ItemId::None);
    Inventory goblin_;
    goblin_.LeaveWithoutBackpack();
    CHECK(loot_.StealBestFromPack(goblin_, *pack_, kGoblinCapacity, ThiefKind::Goblin) ==
          ItemId::Draught);
}

TEST(DWP1002B_InventoryClosesOnDamageAndBlocksMoveAttackAndBusyEdits)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    ParkEnemies(arena_);
    arena_.DebugSetPlayerPosition({200.0f, 240.0f});
    arena_.DebugGivePlayerItem(ItemId::LightArmor);
    arena_.SetInventoryOpen(true);
    CHECK(arena_.IsInventoryOpen());

    const Emerald::Vec2 start_ = arena_.GetPlayer().m_Body.Position;
    PlayerCommand move_{};
    move_.Move = {1.0f, 0.0f};
    move_.LightAttack = true;
    move_.InventoryOpen = true;
    arena_.Step(kFixedStep, move_);
    CHECK(arena_.GetPlayer().m_Body.Position.x <= start_.x + 0.05f);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle);

    arena_.SetInventoryOpen(true);
    arena_.DebugHurtPlayer(8.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    CHECK(!arena_.IsInventoryOpen());

    arena_.SetInventoryOpen(true);
    PlayerCommand attack_{};
    attack_.LightAttack = true;
    arena_.SetInventoryOpen(false);
    arena_.Step(kFixedStep, attack_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Startup);
    arena_.SetInventoryOpen(true);
    CHECK(!arena_.TryInventoryEquip(ItemId::LightArmor));
    CHECK(arena_.GetInventory().GetEquipped(EquipSlot::Armor) == ItemId::None);

    Arena dodgeArena_;
    dodgeArena_.LoadScenario(Scenario::Light);
    ParkEnemies(dodgeArena_);
    dodgeArena_.DebugGivePlayerItem(ItemId::LightArmor);
    PlayerCommand dodge_{};
    dodge_.Dodge = true;
    dodgeArena_.Step(kFixedStep, dodge_);
    dodgeArena_.SetInventoryOpen(true);
    CHECK(!dodgeArena_.TryInventoryEquip(ItemId::LightArmor));

    Arena staggerArena_;
    staggerArena_.LoadScenario(Scenario::Light);
    ParkEnemies(staggerArena_);
    staggerArena_.DebugGivePlayerItem(ItemId::LightArmor);
    for (int i_ = 0; i_ < 16 && staggerArena_.GetPlayer().m_Combat.Phase != ActionPhase::Stagger; ++i_)
        staggerArena_.DebugHurtPlayer(6.0f, staggerArena_.GetPlayer().m_Body.Position +
                                                Emerald::Vec2(10.0f, 0.0f));
    CHECK(staggerArena_.GetPlayer().m_Combat.Phase == ActionPhase::Stagger);
    staggerArena_.SetInventoryOpen(true);
    CHECK(!staggerArena_.TryInventoryEquip(ItemId::LightArmor));

    Arena swapArena_;
    swapArena_.LoadScenario(Scenario::Light);
    ParkEnemies(swapArena_);
    swapArena_.DebugEquipPlayerItem(ItemId::Sword);
    swapArena_.DebugEquipPlayerItem(ItemId::Dagger);
    swapArena_.DebugGivePlayerItem(ItemId::LightArmor);
    PlayerCommand swap_{};
    swap_.SwapWeapon = true;
    swapArena_.Step(kFixedStep, swap_);
    CHECK(swapArena_.GetPlayer().m_Combat.Phase == ActionPhase::Swap);
    swapArena_.SetInventoryOpen(true);
    CHECK(!swapArena_.TryInventoryEquip(ItemId::LightArmor));
}

TEST(InventorySimulationRunsAtHalfSpeedWhileOpen)
{
    auto setupChase_ = [](Arena& arena) {
        arena.LoadScenario(Scenario::Light);
        ParkEnemies(arena);
        arena.DebugSetPlayerPosition({200.0f, 240.0f});
        arena.DebugSetEnemyPosition(0, {360.0f, 240.0f});
    };
    auto stepIdle_ = [](Arena& arena, int steps) {
        PlayerCommand idle_{};
        for (int i_ = 0; i_ < steps; ++i_)
            arena.Step(kFixedStep, idle_);
    };

    Arena closed_;
    setupChase_(closed_);
    const f32 closedStart_ = closed_.GetEnemies()[0].m_Body.Position.x;
    stepIdle_(closed_, 40);
    const f32 closedTravel_ = closedStart_ - closed_.GetEnemies()[0].m_Body.Position.x;
    CHECK(closedTravel_ > 1.0f);

    Arena opened_;
    setupChase_(opened_);
    opened_.SetInventoryOpen(true);
    const f32 openedStart_ = opened_.GetEnemies()[0].m_Body.Position.x;
    stepIdle_(opened_, 40);
    const f32 openedTravel_ = openedStart_ - opened_.GetEnemies()[0].m_Body.Position.x;
    CHECK(opened_.IsInventoryOpen());
    CHECK(openedTravel_ > 0.4f);
    CHECK(openedTravel_ < closedTravel_ * 0.75f);

    Arena half_;
    setupChase_(half_);
    const f32 halfStart_ = half_.GetEnemies()[0].m_Body.Position.x;
    stepIdle_(half_, 20);
    const f32 halfTravel_ = halfStart_ - half_.GetEnemies()[0].m_Body.Position.x;
    CHECK_NEAR(openedTravel_, halfTravel_);

    opened_.SetInventoryOpen(false);
    const f32 resumeStart_ = opened_.GetEnemies()[0].m_Body.Position.x;
    stepIdle_(opened_, 20);
    const f32 resumeTravel_ = resumeStart_ - opened_.GetEnemies()[0].m_Body.Position.x;
    CHECK(!opened_.IsInventoryOpen());
    CHECK(resumeTravel_ > openedTravel_ * 0.75f);

    Arena hurt_;
    setupChase_(hurt_);
    hurt_.SetInventoryOpen(true);
    hurt_.DebugHurtPlayer(4.0f, hurt_.GetPlayer().m_Body.Position + Emerald::Vec2(10.0f, 0.0f));
    CHECK(!hurt_.IsInventoryOpen());
    const f32 hurtStart_ = hurt_.GetEnemies()[0].m_Body.Position.x;
    stepIdle_(hurt_, 20);
    const f32 hurtTravel_ = hurtStart_ - hurt_.GetEnemies()[0].m_Body.Position.x;
    CHECK_NEAR(hurtTravel_, halfTravel_);
}

TEST(PlaytestLoadoutsShareEquivalentEnemyEncounters)
{
    Arena skirmisher_;
    skirmisher_.LoadScenario(Scenario::Skirmisher);
    CHECK(skirmisher_.GetInventory().GetPrimaryWeapon() == ItemId::Dagger);
    CHECK(skirmisher_.GetInventory().GetEquipped(EquipSlot::Armor) == ItemId::LightArmor);
    CHECK(skirmisher_.GetInventory().GetEquipped(EquipSlot::Offhand) == ItemId::None);

    Arena adventurer_;
    adventurer_.LoadScenario(Scenario::Adventurer);
    CHECK(adventurer_.GetInventory().GetPrimaryWeapon() == ItemId::Sword);
    CHECK(adventurer_.GetInventory().GetEquipped(EquipSlot::Offhand) == ItemId::Shield);
    CHECK(adventurer_.GetInventory().GetEquipped(EquipSlot::Armor) == ItemId::MediumArmor);

    Arena juggernaut_;
    juggernaut_.LoadScenario(Scenario::Juggernaut);
    CHECK(juggernaut_.GetInventory().GetPrimaryWeapon() == ItemId::Warhammer);
    CHECK(juggernaut_.GetInventory().GetEquipped(EquipSlot::Armor) == ItemId::HeavyArmor);
    CHECK(juggernaut_.GetInventory().GetEquipped(EquipSlot::Offhand) == ItemId::None);

    CHECK(skirmisher_.GetEnemies().size() == adventurer_.GetEnemies().size());
    CHECK(adventurer_.GetEnemies().size() == juggernaut_.GetEnemies().size());
    for (usize i_ = 0; i_ < skirmisher_.GetEnemies().size(); ++i_) {
        CHECK(skirmisher_.GetEnemies()[i_].m_Kind == adventurer_.GetEnemies()[i_].m_Kind);
        CHECK(adventurer_.GetEnemies()[i_].m_Kind == juggernaut_.GetEnemies()[i_].m_Kind);
        CHECK_NEAR(skirmisher_.GetEnemies()[i_].m_Body.Position.x,
                   adventurer_.GetEnemies()[i_].m_Body.Position.x);
        CHECK_NEAR(adventurer_.GetEnemies()[i_].m_Body.Position.x,
                   juggernaut_.GetEnemies()[i_].m_Body.Position.x);
        CHECK_NEAR(skirmisher_.GetEnemies()[i_].m_Body.Position.y,
                   juggernaut_.GetEnemies()[i_].m_Body.Position.y);
        CHECK_NEAR(skirmisher_.GetEnemies()[i_].m_Health, juggernaut_.GetEnemies()[i_].m_Health);
    }
}

TEST(DWP1002B_ExistingRegressionSuiteRemainsTheBaseline)
{
    CHECK_NEAR(GetItem(ItemId::Dagger).Weight, 3.0f);
    CHECK_NEAR(GetWeapon(ItemId::Dagger).Light.Damage, 8.0f);
    CHECK_NEAR(GetWeapon(ItemId::Dagger).Heavy.Damage, 16.0f);
    CHECK_NEAR(GetWeapon(ItemId::Dagger).Light.LungeImpulse, 48.0f);
    CHECK_NEAR(GetWeapon(ItemId::Dagger).Heavy.LungeImpulse, 105.0f);
    CHECK_NEAR(LeatherPack().Capacity, 30.0f);
    CHECK_NEAR(IronboundPack().Capacity, 25.0f);
    CHECK_NEAR(ExpeditionPack().Capacity, 60.0f);
    CHECK(IronboundPack().m_RatProof);
}
