#include "Test.h"

#include "Sim/Arena.h"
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
    CHECK_NEAR(inventory_.TotalWeight(), 76.0f);

    CHECK(inventory_.EquipFromBackpack(ItemId::Sword));
    CHECK(inventory_.GetEquipped(EquipSlot::Weapon) == ItemId::Sword);
    CHECK_NEAR(inventory_.TotalWeight(), 76.0f);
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

    PlayerCommand escape_{};
    escape_.DesperateEscape = true;
    arena_.Step(kFixedStep, escape_);
    CHECK(arena_.GetPlayerStats().Tier == WeightTier::Heavy);
    CHECK(arena_.GetInventory().GetBackpack().empty());

    bool foundTreasure_ = false;
    for (const GroundItem& item_ : arena_.GetGroundItems()) {
        if (item_.Alive && IsTreasure(item_.Id))
            foundTreasure_ = true;
    }
    CHECK(foundTreasure_);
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
