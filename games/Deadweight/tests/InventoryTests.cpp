#include "Test.h"

#include "Sim/Arena.h"
#include "Sim/Entity.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Loot.h"

using namespace Deadweight;

TEST(InventoryEquipUnequipChangesWeight)
{
    Inventory inventory_;
    CHECK(inventory_.AddToBackpack(ItemId::Sword));
    CHECK(inventory_.AddToBackpack(ItemId::Shield));
    CHECK(inventory_.AddToBackpack(ItemId::HeavyArmor));
    const f32 packBase_ = DefaultBackpack().BaseWeight;
    CHECK_NEAR(inventory_.BackpackWeight(), 76.0f + packBase_);
    CHECK_NEAR(inventory_.TotalWeight(), 76.0f + packBase_);

    CHECK(inventory_.EquipFromBackpack(ItemId::Sword));
    CHECK(inventory_.GetEquipped(EquipSlot::Weapon) == ItemId::Sword);
    CHECK_NEAR(inventory_.EquippedWeight(), 10.0f);
    CHECK_NEAR(inventory_.BackpackWeight(), 66.0f + packBase_);
    CHECK_NEAR(inventory_.TotalWeight(), 76.0f + packBase_);
    CHECK(inventory_.DamageBonus() > 0.0f);

    CHECK(inventory_.Unequip(EquipSlot::Weapon));
    CHECK(inventory_.GetEquipped(EquipSlot::Weapon) == ItemId::None);
    CHECK(inventory_.HasInBackpack(ItemId::Sword));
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
    CHECK(arena_.GetPlayerStats().Tier == WeightTier::Heavy);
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
    CHECK(!arena_.GetInventory().HasInBackpack(ItemId::CoinSack));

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
}

TEST(BackpackTheftSeamHonorsResist)
{
    Inventory inventory_;
    inventory_.AddToBackpack(ItemId::GoldIdol);
    CHECK(inventory_.StealOne() == ItemId::GoldIdol);

    inventory_.AddToBackpack(ItemId::CoinSack);
    BackpackSpec locked_ = DefaultBackpack();
    locked_.TheftResist = 1.0f;
    inventory_.SetBackpack(locked_);
    CHECK(inventory_.StealOne() == ItemId::None);
    CHECK(inventory_.HasInBackpack(ItemId::CoinSack));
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
    CHECK(LeatherPack().BaseWeight > DefaultBackpack().BaseWeight);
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
    CHECK(playerPack_.AddToBackpack(ItemId::CoinSack));
    const DroppedBackpack stolenPack_ = playerPack_.DropBackpack();
    CHECK(goblin_.m_Inventory.RecoverBackpack(stolenPack_));
    goblin_.RefreshWeight();
    CHECK(goblin_.m_Inventory.HasBackpack());
    CHECK_NEAR(goblin_.m_Weight.BackpackWeight,
               DefaultBackpack().BaseWeight + GetItem(ItemId::CoinSack).Weight);
    CHECK_NEAR(goblin_.m_Weight.OtherCarriedWeight, GetItem(ItemId::GoldIdol).Weight);
    CHECK_NEAR(goblin_.m_Weight.TotalWeight(),
               goblin_.m_Weight.EquippedWeight + goblin_.m_Weight.BackpackWeight +
                   goblin_.m_Weight.OtherCarriedWeight);
}
