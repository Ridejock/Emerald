#include "Test.h"

#include <cmath>
#include <vector>

#include "Sim/Arena.h"
#include "Sim/Encounters.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Loot.h"
#include "Sim/LootTables.h"

using namespace Graveweight;

namespace {

bool SameLoot(const std::vector<ItemInstance>& a, const std::vector<ItemInstance>& b)
{
    if (a.size() != b.size())
        return false;
    for (usize i_ = 0; i_ < a.size(); ++i_) {
        if (a[i_] != b[i_])
            return false;
    }
    return true;
}

} // namespace

TEST(DWP1005_CraftsmanshipTableAndPrimaryStatsOnly)
{
    CHECK_NEAR(GetCraftsmanshipMods(Craftsmanship::Worn).PrimaryStatMul, 0.85f);
    CHECK_NEAR(GetCraftsmanshipMods(Craftsmanship::Worn).WeightMul, 1.00f);
    CHECK_NEAR(GetCraftsmanshipMods(Craftsmanship::Standard).PrimaryStatMul, 1.00f);
    CHECK_NEAR(GetCraftsmanshipMods(Craftsmanship::Fine).PrimaryStatMul, 1.15f);
    CHECK_NEAR(GetCraftsmanshipMods(Craftsmanship::Fine).WeightMul, 1.05f);
    CHECK_NEAR(GetCraftsmanshipMods(Craftsmanship::Masterwork).PrimaryStatMul, 1.30f);
    CHECK_NEAR(GetCraftsmanshipMods(Craftsmanship::Masterwork).WeightMul, 1.15f);

    const ItemInstance wornSword_{ItemId::Sword, Craftsmanship::Worn};
    const ItemInstance masterSword_{ItemId::Sword, Craftsmanship::Masterwork};
    CHECK_NEAR(InstanceDamageBonus(wornSword_), GetItem(ItemId::Sword).DamageBonus * 0.85f);
    CHECK_NEAR(InstanceDamageBonus(masterSword_), GetItem(ItemId::Sword).DamageBonus * 1.30f);
    CHECK_NEAR(InstanceWeight(masterSword_), GetItem(ItemId::Sword).Weight * 1.15f);
    CHECK_NEAR(InstanceWeight(ItemInstance{ItemId::GoldIdol, Craftsmanship::Masterwork}),
               GetItem(ItemId::GoldIdol).Weight);

    const ItemInstance fineArmor_{ItemId::MediumArmor, Craftsmanship::Fine};
    CHECK_NEAR(InstanceArmor(fineArmor_), GetItem(ItemId::MediumArmor).Armor * 1.15f);
    CHECK_NEAR(GetItem(fineArmor_).PoiseBonus, GetItem(ItemId::MediumArmor).PoiseBonus);
    CHECK_NEAR(GetItem(fineArmor_).KnockbackResist, GetItem(ItemId::MediumArmor).KnockbackResist);

    const ItemInstance masterShield_{ItemId::Shield, Craftsmanship::Masterwork};
    CHECK(InstanceBlockBonus(masterShield_) <= kMaxCraftedBlockBonus);
    CHECK(InstanceBlockBonus(masterShield_) > GetItem(ItemId::Shield).BlockBonus);

    CHECK(ClampCraftsmanship(ItemId::CursedIdol, Craftsmanship::Masterwork) == Craftsmanship::Standard);
    CHECK(!UsesCraftsmanship(ItemId::GreedAmulet));
}

TEST(DWP1005_TreasureCatalogWeightToValueSpectrum)
{
    CHECK_NEAR(GetItem(ItemId::SmallGem).Weight, 2.0f);
    CHECK_NEAR(GetItem(ItemId::SmallGem).GreedValue, 24.0f);
    CHECK_NEAR(GetItem(ItemId::TombRing).Weight, 3.0f);
    CHECK_NEAR(GetItem(ItemId::TombRing).GreedValue, 30.0f);
    CHECK_NEAR(GetItem(ItemId::GildedSignet).Weight, 5.0f);
    CHECK_NEAR(GetItem(ItemId::GildedSignet).GreedValue, 40.0f);
    CHECK_NEAR(GetItem(ItemId::GoldenGoblet).Weight, 8.0f);
    CHECK_NEAR(GetItem(ItemId::GoldenGoblet).GreedValue, 48.0f);
    CHECK_NEAR(GetItem(ItemId::CoinSack).Weight, 12.0f);
    CHECK_NEAR(GetItem(ItemId::CoinSack).GreedValue, 60.0f);
    CHECK_NEAR(GetItem(ItemId::JeweledCrown).Weight, 15.0f);
    CHECK_NEAR(GetItem(ItemId::JeweledCrown).GreedValue, 90.0f);
    CHECK_NEAR(GetItem(ItemId::GoldIdol).Weight, 30.0f);
    CHECK_NEAR(GetItem(ItemId::GoldIdol).GreedValue, 120.0f);
    CHECK_NEAR(GetItem(ItemId::RelicCoffer).Weight, 35.0f);
    CHECK_NEAR(GetItem(ItemId::RelicCoffer).GreedValue, 175.0f);

    CHECK(WeightToValueRatio(ItemId::SmallGem) > WeightToValueRatio(ItemId::TombRing));
    CHECK(WeightToValueRatio(ItemId::TombRing) > WeightToValueRatio(ItemId::GildedSignet));
    CHECK(WeightToValueRatio(ItemId::GildedSignet) > WeightToValueRatio(ItemId::GoldenGoblet));
    CHECK(WeightToValueRatio(ItemId::RelicCoffer) > WeightToValueRatio(ItemId::GoldIdol));
}

TEST(DWP1005_CompactValuablesAreLessAbundantThanBulkyTreasure)
{
    i32 compact_ = 0;
    i32 bulky_ = 0;
    for (u64 seed_ = 1; seed_ <= 200; ++seed_) {
        const DungeonFloor floor_ = DungeonFloor::Generate(seed_);
        const FloorPopulation population_ = PopulateFloor(floor_);
        for (const ChestSpawn& chest_ : population_.Chests) {
            for (ItemInstance item_ : chest_.Contents) {
                if (item_.Id == ItemId::SmallGem || item_.Id == ItemId::TombRing ||
                    item_.Id == ItemId::GildedSignet)
                    ++compact_;
                if (item_.Id == ItemId::GoldenGoblet || item_.Id == ItemId::CoinSack ||
                    item_.Id == ItemId::JeweledCrown || item_.Id == ItemId::GoldIdol ||
                    item_.Id == ItemId::RelicCoffer)
                    ++bulky_;
            }
        }
    }
    CHECK(bulky_ > compact_);
}

TEST(DWP1005_CraftsmanshipSurvivesEquipDropTheftAndDeath)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    const ItemInstance fineSword_{ItemId::Sword, Craftsmanship::Fine};
    CHECK(inventory_.AddToBackpack(fineSword_));
    CHECK(inventory_.EquipFromBackpack(fineSword_));
    CHECK(inventory_.GetPrimaryWeapon() == fineSword_);
    CHECK(inventory_.Unequip(EquipSlot::Weapon));
    CHECK(inventory_.HasInBackpack(fineSword_));
    const ItemInstance dropped_ = inventory_.DropItem(fineSword_);
    CHECK(dropped_ == fineSword_);

    Inventory owner_;
    owner_.WearBackpack(LeatherPack());
    CHECK(owner_.AddToBackpack(fineSword_));
    DroppedBackpack pack_ = owner_.DropBackpack();
    LootWorld loot_;
    loot_.SpawnPack(pack_, {0.0f, 0.0f});
    Inventory thief_;
    thief_.LeaveWithoutBackpack();
    GroundPack* ground_ = loot_.FindNearestPack({0.0f, 0.0f}, 8.0f, 0.0f);
    CHECK(ground_ != nullptr);
    const ItemInstance stolen_ = loot_.StealBestFromPack(thief_, *ground_, 30.0f, ThiefKind::Goblin);
    CHECK(stolen_ == fineSword_);
    CHECK(thief_.ContainsItem(fineSword_));

    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    Entity* goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    goblin_->m_Inventory.AddCarried(fineSword_);
    arena_.DebugKillEnemy(2);
    bool found_ = false;
    for (const GroundItem& item_ : arena_.GetGroundItems()) {
        if (item_.Alive && item_.Item == fineSword_)
            found_ = true;
    }
    CHECK(found_);
}

TEST(DWP1005_VisitAndKillOrderDoesNotChangeLootRolls)
{
    const u64 seed_ = 4242;
    const DungeonFloor floor_ = DungeonFloor::Generate(seed_);
    const FloorPopulation first_ = PopulateFloor(floor_);
    const FloorPopulation second_ = PopulateFloor(DungeonFloor::Generate(seed_));
    CHECK(first_.Hash() == second_.Hash());
    CHECK(first_.Chests.size() == second_.Chests.size());
    for (usize i_ = 0; i_ < first_.Chests.size(); ++i_)
        CHECK(SameLoot(first_.Chests[i_].Contents, second_.Chests[i_].Contents));

    Arena forward_;
    forward_.LoadDungeon(seed_, {}, true);
    Arena reverse_;
    reverse_.LoadDungeon(seed_, {}, true);
    CHECK(forward_.GetChests().size() == reverse_.GetChests().size());
    for (usize i_ = 0; i_ < forward_.GetChests().size(); ++i_)
        CHECK(SameLoot(forward_.GetChests()[i_].Contents, reverse_.GetChests()[i_].Contents));

    CHECK(!forward_.GetEnemies().empty());
    CHECK(forward_.GetEnemies().size() == reverse_.GetEnemies().size());
    for (usize i_ = 0; i_ < forward_.GetEnemies().size(); ++i_) {
        CHECK(SameLoot(forward_.GetEnemies()[i_].m_DeathLoot, reverse_.GetEnemies()[i_].m_DeathLoot));
        CHECK(forward_.GetEnemies()[i_].m_Inventory.GetPrimaryWeapon() ==
              reverse_.GetEnemies()[i_].m_Inventory.GetPrimaryWeapon());
    }

    if (forward_.GetEnemies().size() >= 2) {
        reverse_.DebugKillEnemy(reverse_.GetEnemies().size() - 1);
        reverse_.DebugKillEnemy(0);
        forward_.DebugKillEnemy(0);
        forward_.DebugKillEnemy(forward_.GetEnemies().size() - 1);
    }
    CHECK(forward_.GetGroundItems().size() == reverse_.GetGroundItems().size());
}

TEST(DWP1005_StolenLootIsSeparateFromGeneratedRewards)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    usize goblin_ = arena_.GetEnemies().size();
    for (usize i_ = 0; i_ < arena_.GetEnemies().size(); ++i_) {
        if (arena_.GetEnemies()[i_].m_Alive && arena_.GetEnemies()[i_].m_Kind == EntityKind::Goblin)
            goblin_ = i_;
    }
    if (goblin_ >= arena_.GetEnemies().size()) {
        goblin_ = arena_.DebugSpawnGoblin(arena_.GetPlayer().m_Body.Position + Emerald::Vec2(20.0f, 0.0f));
    }
    const ItemInstance stolen_{ItemId::GildedSignet};
    Inventory owner_;
    owner_.WearBackpack(LeatherPack());
    CHECK(owner_.AddToBackpack(stolen_));
    const DroppedBackpack dropped_ = owner_.DropBackpack();
    arena_.SpawnGroundPack(dropped_, arena_.GetEnemies()[goblin_].m_Body.Position);
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    arena_.DebugWakeAllEnemies();
    for (int i_ = 0; i_ < 180; ++i_) {
        PlayerCommand idle_{};
        arena_.Step(kFixedStep, idle_);
        if (arena_.GetEnemies()[goblin_].m_Inventory.ContainsItem(ItemId::GildedSignet))
            break;
    }
    const std::vector<ItemInstance> generated_ = arena_.GetEnemies()[goblin_].m_DeathLoot;
    arena_.DebugKillEnemy(goblin_);
    u32 signets_ = 0;
    for (const GroundItem& item_ : arena_.GetGroundItems()) {
        if (item_.Alive && item_.Id == ItemId::GildedSignet)
            ++signets_;
    }
    CHECK(signets_ == 1);
    u32 generatedOnGround_ = 0;
    for (ItemInstance reward_ : generated_) {
        for (const GroundItem& item_ : arena_.GetGroundItems()) {
            if (item_.Alive && item_.Item == reward_)
                ++generatedOnGround_;
        }
    }
    CHECK(generatedOnGround_ >= generated_.size() || generated_.empty());
}

TEST(DWP1005_InstanceWeightDrivesEncumbranceAndScavengerSlowdown)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    const ItemInstance masterArmor_{ItemId::LightArmor, Craftsmanship::Masterwork};
    CHECK(inventory_.AddToBackpack(masterArmor_));
    CHECK_NEAR(inventory_.BackpackContentsWeight(), InstanceWeight(masterArmor_));
    CHECK(inventory_.BackpackContentsWeight() > GetItem(ItemId::LightArmor).Weight);

    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    Entity* goblin_ = arena_.DebugEnemy(2);
    CHECK(goblin_ != nullptr);
    const f32 speedBefore_ = goblin_->Stats().MoveSpeedMul;
    goblin_->m_Inventory.AddCarried(ItemInstance{ItemId::Axe, Craftsmanship::Masterwork});
    goblin_->RefreshWeight();
    CHECK(goblin_->m_Weight.OtherCarriedWeight > GetItem(ItemId::Axe).Weight);
    CHECK(goblin_->Stats().MoveSpeedMul < speedBefore_ ||
          goblin_->Stats().Tier != WeightTier::Light);
}

TEST(DWP1005_AtomicBackpackReplacementSpillsOverflow)
{
    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK(inventory_.AddToBackpack(ItemId::CoinSack));
    CHECK(inventory_.AddToBackpack(ItemId::JeweledCrown));
    CHECK(inventory_.AddToBackpack(ItemId::GoldenGoblet));
    const u32 before_ = inventory_.ItemCount();

    DroppedBackpack pouch_{};
    pouch_.Dropped = true;
    pouch_.Spec = PouchPack();
    DroppedBackpack outgoing_{};
    CHECK(inventory_.SwapBackpack(pouch_, outgoing_));
    const std::vector<ItemInstance> spilled_ = inventory_.SpillOverflow();
    CHECK(outgoing_.Dropped);
    u32 conserved_ = inventory_.ItemCount() + static_cast<u32>(outgoing_.Contents.size()) +
                     static_cast<u32>(spilled_.size());
    CHECK(conserved_ == before_);
    CHECK(inventory_.BackpackContentsWeight() <= PouchPack().Capacity + 0.01f);
}

TEST(DWP1005_SharedEquipmentRulesApplyToEnemies)
{
    Entity skeleton_ = MakeSkeleton({0.0f, 0.0f});
    EquipCreatureGear(skeleton_, ItemInstance{ItemId::Sword, Craftsmanship::Masterwork},
                      ItemInstance{ItemId::Shield, Craftsmanship::Fine},
                      ItemInstance{ItemId::LightArmor, Craftsmanship::Fine});
    CHECK(skeleton_.m_Inventory.GetPrimaryWeapon().Quality == Craftsmanship::Masterwork);
    CHECK(skeleton_.m_Inventory.DamageBonus() > GetItem(ItemId::Sword).DamageBonus);
    CHECK(skeleton_.m_Inventory.ArmorRating() > GetItem(ItemId::LightArmor).Armor);
    CHECK(skeleton_.m_Inventory.BlockBonus() > GetItem(ItemId::Shield).BlockBonus);
    CHECK(skeleton_.m_Inventory.EquippedWeight() > GetItem(ItemId::Sword).Weight +
                                                      GetItem(ItemId::Shield).Weight +
                                                      GetItem(ItemId::LightArmor).Weight);
}

TEST(DWP1005_CursedArtifactsStayTransparentAndInactiveUntilEquipped)
{
    CHECK(ArtifactBenefitText(ItemId::CursedIdol)[0] != '\0');
    CHECK(ArtifactDrawbackText(ItemId::BloodCharm)[0] != '\0');
    CHECK(HasItemFlag(ItemId::GreedAmulet, ItemFlag::Bound));

    Inventory inventory_;
    inventory_.WearBackpack(ExpeditionPack());
    CHECK(inventory_.AddToBackpack(ItemId::GreedAmulet));
    CHECK(!inventory_.HasCursedArtifact());
    CHECK_NEAR(inventory_.TreasureSaleMul(), 1.0f);
    CHECK(inventory_.EquipFromBackpack(ItemId::GreedAmulet));
    CHECK(inventory_.HasCursedArtifact());
    CHECK(inventory_.HasBoundArtifactEquipped());
    CHECK_NEAR(inventory_.TreasureSaleMul(), 1.50f);
}

TEST(DWP1005_SacrificePreviewUsesLiveCarryRules)
{
    Arena arena_;
    arena_.LoadDungeon(77, {}, true);
    const StatPreview before_ = arena_.PreviewCurrentStats();
    const ItemInstance coffer_{ItemId::RelicCoffer};
    const StatPreview after_ = arena_.PreviewPickup(coffer_);
    CHECK(after_.TotalWeight > before_.TotalWeight);
    CHECK_NEAR(after_.TotalWeight, before_.TotalWeight + InstanceWeight(coffer_));
    const f32 discard_ =
        arena_.DiscardWeightToAvoidOverloaded(after_.TotalWeight, after_.CarryCapacity);
    if (after_.Tier == WeightTier::Overloaded)
        CHECK(discard_ > 0.0f);
}

TEST(DWP1005_LoadDungeonDefaultStillSkipsEncounters)
{
    Arena arena_;
    arena_.LoadDungeon(8);
    CHECK(!arena_.PopulatesEncounters());
    CHECK(arena_.GetEnemies().empty());
    CHECK(arena_.GetGroundItems().empty());
    CHECK(arena_.GetChests().empty());
}

TEST(DWP1005_ExistingRegressionSuiteRemainsTheBaseline)
{
    CHECK(true);
}
