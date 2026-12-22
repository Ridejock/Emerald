#include "Test.h"

#include "Sim/Arena.h"
#include "Sim/Entity.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Loot.h"

using namespace Graveweight;

TEST(InventoryEquipUnequipChangesWeight)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK(inventory_.AddToBackpack(ItemId::Sword));
    CHECK(inventory_.EquipFromBackpack(ItemId::Sword));
    CHECK(inventory_.AddToBackpack(ItemId::Shield));
    CHECK(inventory_.EquipFromBackpack(ItemId::Shield));
    CHECK(inventory_.AddToBackpack(ItemId::HeavyArmor));
    CHECK(inventory_.EquipFromBackpack(ItemId::HeavyArmor));
    const f32 packBase_ = ExpeditionPack().BaseWeight;
    CHECK_NEAR(inventory_.BackpackWeight(), packBase_);
    CHECK_NEAR(inventory_.EquippedWeight(), 62.0f);
    CHECK_NEAR(inventory_.TotalWeight(), 62.0f + packBase_);
    CHECK(inventory_.DamageBonus() > 0.0f);

    CHECK(inventory_.Unequip(EquipSlot::Weapon));
    CHECK(inventory_.GetEquipped(EquipSlot::Weapon) == ItemId::None);
    CHECK(inventory_.HasInBackpack(ItemId::Sword));
    CHECK_NEAR(inventory_.BackpackWeight(), packBase_ + GetItem(ItemId::Sword).Weight);
}

TEST(ChestLootPushesOverloadedAndDropRelieves)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::HeavyArmor);
    CHECK(arena_.GetPlayerStats().Tier == WeightTier::Heavy);

    arena_.DebugSetPlayerPosition(arena_.GetChestPosition());
    PlayerCommand loot_{};
    loot_.Interact = true;
    arena_.Step(kFixedStep, loot_);
    CHECK(!arena_.IsChestClosed());
    CHECK(arena_.GetPlayerStats().Tier == WeightTier::Overloaded);

    const f32 equippedBefore_ = arena_.GetPlayer().m_Weight.EquippedWeight;
    const f32 otherBefore_ = arena_.GetPlayer().m_Weight.OtherCarriedWeight;
    CHECK(arena_.GetPlayer().m_Weight.BackpackWeight > 0.0f);

    PlayerCommand escape_{};
    escape_.DesperateEscape = true;
    arena_.Step(kFixedStep, escape_);
    CHECK(arena_.GetPlayerStats().Tier == WeightTier::Medium);
    CHECK(!arena_.GetInventory().HasBackpack());
    CHECK(arena_.GetInventory().GetBackpack().empty());
    CHECK_NEAR(arena_.GetPlayer().m_Weight.BackpackWeight, 0.0f);
    CHECK_NEAR(arena_.GetPlayer().m_Weight.EquippedWeight, equippedBefore_);
    CHECK_NEAR(arena_.GetPlayer().m_Weight.OtherCarriedWeight, otherBefore_);

    bool foundPack_ = false;
    bool foundTreasure_ = false;
    for (const GroundPack& pack_ : arena_.GetGroundPacks()) {
        if (!pack_.Alive)
            continue;
        foundPack_ = true;
        for (ItemId item_ : pack_.Pack.Contents) {
            if (IsTreasure(item_))
                foundTreasure_ = true;
        }
    }
    CHECK(foundPack_);
    CHECK(foundTreasure_);

    const f32 droppedPackWeight_ = arena_.GetGroundPacks().front().Pack.Spec.BaseWeight;
    PlayerCommand recover_{};
    recover_.Interact = true;
    arena_.Step(kFixedStep, recover_);
    CHECK(arena_.GetInventory().HasBackpack());
    CHECK(arena_.GetPlayer().m_Weight.BackpackWeight > droppedPackWeight_);
    CHECK(arena_.GetPlayerStats().Tier == WeightTier::Overloaded);
}

TEST(DropLastPutsItemOnTheGround)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    arena_.DebugGivePlayerItem(ItemId::CoinSack);
    CHECK(arena_.GetInventory().HasInBackpack(ItemId::CoinSack));

    PlayerCommand drop_{};
    drop_.Drop = true;
    arena_.Step(kFixedStep, drop_);
    CHECK(!arena_.GetInventory().HasInBackpack(ItemId::GoldIdol));

    bool found_ = false;
    for (const GroundItem& item_ : arena_.GetGroundItems()) {
        if (item_.Alive && item_.Id == ItemId::CoinSack)
            found_ = true;
    }
    CHECK(found_);
}

TEST(ConsumableRestoresHealthAndLeavesThePack)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    CHECK(arena_.GetInventory().Count(ItemId::Draught) == 1);
    arena_.DebugHurtPlayer(40.0f, arena_.GetPlayer().m_Body.Position + Emerald::Vec2(8.0f, 0.0f));
    const f32 hurt_ = arena_.GetPlayer().m_Health;
    CHECK(hurt_ < arena_.GetPlayer().m_MaxHealth);

    PlayerCommand drink_{};
    drink_.UseConsumable = true;
    arena_.Step(kFixedStep, drink_);
    CHECK(arena_.GetPlayer().m_Health > hurt_);
    CHECK(arena_.GetInventory().Count(ItemId::Draught) == 0);
}

TEST(ScenarioHotkeysHitTheThreeTiers)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    CHECK(arena_.GetPlayerStats().Tier == WeightTier::Light);
    arena_.LoadScenario(Scenario::HeavyArmor);
    CHECK(arena_.GetPlayerStats().Tier == WeightTier::Heavy);
    arena_.LoadScenario(Scenario::Overloaded);
    CHECK(arena_.GetPlayerStats().Tier == WeightTier::Overloaded);
    CHECK(arena_.GetInventory().GetBackpackSpec().Kind == BackpackKind::Expedition);
    CHECK(arena_.GetInventory().BackpackContentsWeight() <=
          arena_.GetInventory().GetBackpackSpec().Capacity);
    CHECK(arena_.GetPlayer().CurrentWeight() > arena_.GetPlayer().CarryCapacity());
}

TEST(BackpackTheftSeamHonorsResist)
{
    Inventory inventory_;
    inventory_.AddToBackpack(ItemId::GoldIdol);
    CHECK(inventory_.StealOne() == ItemId::GoldIdol);

    inventory_.AddToBackpack(ItemId::Draught);
    BackpackSpec locked_ = DefaultBackpack();
    locked_.TheftResist = 1.0f;
    inventory_.SetBackpack(locked_);
    CHECK(inventory_.StealOne() == ItemId::None);
    CHECK(inventory_.HasInBackpack(ItemId::Draught));
}

TEST(GreedThresholdIgnoresLowValueLoot)
{
    LootWorld loot_;
    loot_.Spawn(ItemId::Sword, {0.0f, 0.0f});
    loot_.Spawn(ItemId::GoldIdol, {4.0f, 0.0f});
    GroundItem* chosen_ = loot_.FindNearest({0.0f, 0.0f}, 20.0f, 10.0f);
    CHECK(chosen_ != nullptr);
    CHECK(chosen_->Id == ItemId::GoldIdol);
}

TEST(EmptyPackIncludesBaseWeight)
{
    Inventory inventory_;
    CHECK(inventory_.HasBackpack());
    CHECK(DefaultBackpack().BaseWeight > 0.0f);
    CHECK_NEAR(inventory_.EquippedWeight(), 0.0f);
    CHECK_NEAR(inventory_.BackpackWeight(), DefaultBackpack().BaseWeight);
    CHECK_NEAR(inventory_.OtherCarriedWeight(), 0.0f);
    CHECK_NEAR(inventory_.TotalWeight(), DefaultBackpack().BaseWeight);
    CHECK_NEAR(LeatherPack().BaseWeight, DefaultBackpack().BaseWeight);
}

TEST(BackpackDefinitionsMatchErvinStats)
{
    CHECK_NEAR(LeatherPack().Capacity, 30.0f);
    CHECK_NEAR(LeatherPack().BaseWeight, 4.0f);
    CHECK(!LeatherPack().m_RatProof);
    CHECK_NEAR(LeatherPack().m_ContentsWeightMultiplier, 1.0f);

    CHECK_NEAR(IronboundPack().Capacity, 25.0f);
    CHECK_NEAR(IronboundPack().BaseWeight, 12.0f);
    CHECK(IronboundPack().m_RatProof);
    CHECK_NEAR(IronboundPack().m_ContentsWeightMultiplier, 1.0f);

    CHECK_NEAR(ExpeditionPack().Capacity, 60.0f);
    CHECK_NEAR(ExpeditionPack().BaseWeight, 10.0f);
    CHECK(!ExpeditionPack().m_RatProof);
    CHECK_NEAR(ExpeditionPack().m_ContentsWeightMultiplier, 1.0f);

    CHECK_NEAR(EnchantedPack().Capacity, 40.0f);
    CHECK_NEAR(EnchantedPack().BaseWeight, 6.0f);
    CHECK(!EnchantedPack().m_RatProof);
    CHECK_NEAR(EnchantedPack().m_ContentsWeightMultiplier, 0.5f);
}

TEST(EnchantedPackHalvesContentsWeight)
{
    Inventory leather_;
    leather_.WearBackpack(LeatherPack());
    CHECK(leather_.AddToBackpack(ItemId::GoldIdol));
    CHECK_NEAR(leather_.BackpackWeight(), 4.0f + GetItem(ItemId::GoldIdol).Weight);

    Inventory enchanted_;
    enchanted_.WearBackpack(EnchantedPack());
    CHECK(enchanted_.AddToBackpack(ItemId::GoldIdol));
    CHECK_NEAR(enchanted_.BackpackWeight(),
               6.0f + GetItem(ItemId::GoldIdol).Weight * 0.5f);
}

TEST(IronboundPackBlocksRatsButNotGoblins)
{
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
    CHECK(!loot_.TryTakePack(rat_, *pack_, ThiefKind::Rat));
    CHECK(pack_->Alive);
    CHECK(pack_->Pack.Contents.size() == 1);

    Inventory goblin_;
    goblin_.LeaveWithoutBackpack();
    CHECK(loot_.StealBestFromPack(goblin_, *pack_, kGoblinCapacity, ThiefKind::Goblin) ==
          ItemId::Draught);
    CHECK(goblin_.GetOtherCarried().size() == 1);

    DroppedBackpack ironAgain_{};
    ironAgain_.Dropped = true;
    ironAgain_.Spec = IronboundPack();
    ironAgain_.Contents.push_back(ItemId::CoinSack);
    loot_.SpawnPack(ironAgain_, {2.0f, 0.0f});
    GroundPack* second_ = loot_.FindNearestPack({2.0f, 0.0f}, 4.0f, 0.0f);
    CHECK(second_ != nullptr);
    Inventory goblinPack_;
    goblinPack_.LeaveWithoutBackpack();
    CHECK(loot_.TryTakePack(goblinPack_, *second_, ThiefKind::Goblin));
    CHECK(goblinPack_.HasBackpack());
    CHECK(goblinPack_.HasInBackpack(ItemId::CoinSack));
}

TEST(DropAndRecoverKeepsEquippedWeightAndPackContents)
{
    Inventory inventory_;
    CHECK(inventory_.AddToBackpack(ItemId::Sword));
    CHECK(inventory_.EquipFromBackpack(ItemId::Sword));
    CHECK(inventory_.AddToBackpack(ItemId::CoinSack));
    CHECK(inventory_.AddToBackpack(ItemId::Draught));
    const f32 equipped_ = inventory_.EquippedWeight();
    CHECK_NEAR(equipped_, GetItem(ItemId::Sword).Weight);

    const DroppedBackpack dropped_ = inventory_.DropBackpack();
    CHECK(dropped_.Dropped);
    CHECK(!inventory_.HasBackpack());
    CHECK_NEAR(inventory_.BackpackWeight(), 0.0f);
    CHECK_NEAR(inventory_.EquippedWeight(), equipped_);
    CHECK(inventory_.GetEquipped(EquipSlot::Weapon) == ItemId::Sword);
    CHECK(dropped_.Contents.size() == 2);

    CHECK(inventory_.RecoverBackpack(dropped_));
    CHECK(inventory_.HasBackpack());
    CHECK(inventory_.HasInBackpack(ItemId::CoinSack));
    CHECK(inventory_.HasInBackpack(ItemId::Draught));
    CHECK_NEAR(inventory_.EquippedWeight(), equipped_);
    CHECK(inventory_.BackpackWeight() > dropped_.Spec.BaseWeight);
}

TEST(InventoryWeightIsEquippedPlusPackPlusOther)
{
    Inventory inventory_;
    CHECK(inventory_.AddToBackpack(ItemId::Sword));
    CHECK(inventory_.EquipFromBackpack(ItemId::Sword));
    CHECK(inventory_.AddToBackpack(ItemId::Draught));
    CHECK(inventory_.AddOtherCarried(ItemId::CoinSack));

    CHECK_NEAR(inventory_.EquippedWeight(), GetItem(ItemId::Sword).Weight);
    CHECK_NEAR(inventory_.BackpackWeight(),
               DefaultBackpack().BaseWeight + GetItem(ItemId::Draught).Weight);
    CHECK_NEAR(inventory_.OtherCarriedWeight(), GetItem(ItemId::CoinSack).Weight);
    CHECK_NEAR(inventory_.TotalWeight(), inventory_.EquippedWeight() + inventory_.BackpackWeight() +
                                             inventory_.OtherCarriedWeight());
}

TEST(DesperateEscapeZerosBackpackWeightAndRecoverRestoresIt)
{
    Inventory inventory_;
    CHECK(inventory_.AddToBackpack(ItemId::Sword));
    CHECK(inventory_.EquipFromBackpack(ItemId::Sword));
    CHECK(inventory_.AddToBackpack(ItemId::GoldIdol));
    CHECK(inventory_.AddOtherCarried(ItemId::CoinSack));

    const f32 we_ = inventory_.EquippedWeight();
    const f32 wc_ = inventory_.OtherCarriedWeight();
    CHECK(inventory_.BackpackWeight() > DefaultBackpack().BaseWeight);

    const DroppedBackpack dropped_ = inventory_.DropBackpack();
    CHECK(dropped_.Dropped);
    CHECK(!inventory_.HasBackpack());
    CHECK_NEAR(inventory_.BackpackWeight(), 0.0f);
    CHECK_NEAR(inventory_.EquippedWeight(), we_);
    CHECK_NEAR(inventory_.OtherCarriedWeight(), wc_);
    CHECK_NEAR(inventory_.TotalWeight(), we_ + wc_);

    CHECK(inventory_.RecoverBackpack(dropped_));
    CHECK(inventory_.HasBackpack());
    CHECK_NEAR(inventory_.BackpackWeight(),
               DefaultBackpack().BaseWeight + GetItem(ItemId::GoldIdol).Weight);
    CHECK_NEAR(inventory_.EquippedWeight(), we_);
    CHECK_NEAR(inventory_.OtherCarriedWeight(), wc_);
}

TEST(CanAcceptHonorsBackpackWeightCapacity)
{
    Inventory ironbound_;
    ironbound_.WearBackpack(IronboundPack());
    CHECK(ironbound_.GetBackpack().size() < IronboundPack().SlotLimit);
    CHECK(ironbound_.CanAccept(ItemId::CoinSack));
    CHECK(ironbound_.AddToBackpack(ItemId::CoinSack));
    CHECK(ironbound_.GetBackpack().size() < IronboundPack().SlotLimit);
    CHECK(ironbound_.CanAccept(ItemId::Draught)); // 12 + 4 still fits Ironbound 25
    CHECK(ironbound_.AddToBackpack(ItemId::Draught));
    CHECK(!ironbound_.CanAccept(ItemId::JeweledCrown)); // 16 + 15 exceeds Ironbound 25
    CHECK(!ironbound_.AddToBackpack(ItemId::JeweledCrown));
    CHECK(!ironbound_.CanAccept(ItemId::RelicCoffer)); // 35W item exceeds Ironbound 25
    CHECK_NEAR(ironbound_.BackpackContentsWeight(),
               GetItem(ItemId::CoinSack).Weight + GetItem(ItemId::Draught).Weight);

    Inventory expedition_;
    expedition_.WearBackpack(ExpeditionPack());
    CHECK(expedition_.CanAccept(ItemId::GoldIdol));
    CHECK(expedition_.AddToBackpack(ItemId::GoldIdol));
    CHECK(expedition_.CanAccept(ItemId::Draught));
    CHECK(expedition_.AddToBackpack(ItemId::Draught));
    CHECK(expedition_.CanAccept(ItemId::CoinSack));
    CHECK(expedition_.AddToBackpack(ItemId::CoinSack));
    CHECK(expedition_.BackpackContentsWeight() <= ExpeditionPack().Capacity);

    Inventory leather_;
    CHECK(!leather_.CanAccept(ItemId::HeavyArmor)); // 40W armor exceeds Leather 30
    CHECK(!leather_.AddToBackpack(ItemId::HeavyArmor));
}

TEST(EnemyStolenLootFlowsThroughSharedWeight)
{
    Entity goblin_ = MakeGoblin({0.0f, 0.0f});
    CHECK(!goblin_.m_Inventory.HasBackpack());
    CHECK_NEAR(goblin_.m_Weight.EquippedWeight, 8.0f);
    CHECK_NEAR(goblin_.m_Weight.BackpackWeight, 0.0f);
    CHECK_NEAR(goblin_.m_Weight.OtherCarriedWeight, 0.0f);

    CHECK(goblin_.m_Inventory.AddCarried(ItemId::GoldIdol));
    goblin_.RefreshWeight();
    CHECK_NEAR(goblin_.m_Weight.EquippedWeight, 8.0f);
    CHECK_NEAR(goblin_.m_Weight.BackpackWeight, 0.0f);
    CHECK_NEAR(goblin_.m_Weight.OtherCarriedWeight, GetItem(ItemId::GoldIdol).Weight);
    CHECK_NEAR(goblin_.m_Weight.TotalWeight(),
               goblin_.m_Weight.EquippedWeight + goblin_.m_Weight.BackpackWeight +
                   goblin_.m_Weight.OtherCarriedWeight);
    CHECK(goblin_.Stats().MoveSpeedMul < StatsForEncumbrance(8.0f / kGoblinCapacity).MoveSpeedMul);

    Inventory playerPack_;
    CHECK(playerPack_.AddToBackpack(ItemId::GoldIdol));
    const DroppedBackpack stolenPack_ = playerPack_.DropBackpack();
    CHECK(goblin_.m_Inventory.RecoverBackpack(stolenPack_));
    goblin_.RefreshWeight();
    CHECK(goblin_.m_Inventory.HasBackpack());
    CHECK_NEAR(goblin_.m_Weight.BackpackWeight,
               DefaultBackpack().BaseWeight + GetItem(ItemId::GoldIdol).Weight);
    CHECK_NEAR(goblin_.m_Weight.OtherCarriedWeight, GetItem(ItemId::GoldIdol).Weight);
    CHECK_NEAR(goblin_.m_Weight.TotalWeight(),
               goblin_.m_Weight.EquippedWeight + goblin_.m_Weight.BackpackWeight +
                   goblin_.m_Weight.OtherCarriedWeight);
}
