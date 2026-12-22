#include "Sim/LootTables.h"

#include <algorithm>

namespace Graveweight {

namespace {

i32 CompactTreasureWeight()
{
    return 8; // SmallGem / TombRing / GildedSignet stay rarer than bulky payouts
}

i32 BulkyTreasureWeight()
{
    return 28;
}

ItemId PickWeightedTreasure(Rng& rng, bool preferBulky)
{
    const i32 compact_ = CompactTreasureWeight();
    const i32 bulky_ = BulkyTreasureWeight();
    const i32 compactBand_ = preferBulky ? compact_ : compact_ + 6;
    const i32 roll_ = rng.NextI32(0, compactBand_ * 3 + bulky_ * 5 - 1);
    i32 cursor_ = 0;
    const ItemId compactIds_[] = {ItemId::SmallGem, ItemId::TombRing, ItemId::GildedSignet};
    const ItemId bulkyIds_[] = {ItemId::GoldenGoblet, ItemId::CoinSack, ItemId::JeweledCrown,
                                ItemId::GoldIdol, ItemId::RelicCoffer};
    for (ItemId id_ : compactIds_) {
        cursor_ += compactBand_;
        if (roll_ < cursor_)
            return id_;
    }
    for (ItemId id_ : bulkyIds_) {
        cursor_ += bulky_;
        if (roll_ < cursor_)
            return id_;
    }
    return ItemId::CoinSack;
}

ItemId PickWeapon(Rng& rng, bool light)
{
    if (light) {
        const ItemId ids_[] = {ItemId::Dagger, ItemId::Sword, ItemId::Dagger};
        return ids_[static_cast<usize>(rng.NextI32(0, 2))];
    }
    const ItemId ids_[] = {ItemId::Sword, ItemId::Axe, ItemId::Warhammer, ItemId::Dagger};
    return ids_[static_cast<usize>(rng.NextI32(0, 3))];
}

ItemId PickArmor(Rng& rng)
{
    const i32 roll_ = rng.NextI32(0, 99);
    if (roll_ < 45)
        return ItemId::LightArmor;
    if (roll_ < 80)
        return ItemId::MediumArmor;
    return ItemId::HeavyArmor;
}

ItemId PickCursed(Rng& rng)
{
    const ItemId ids_[] = {ItemId::CursedIdol, ItemId::BloodCharm, ItemId::GreedAmulet};
    return ids_[static_cast<usize>(rng.NextI32(0, 2))];
}

} // namespace

u64 LootIdentitySeed(u64 floorSeed, u64 salt, i32 a, i32 b, i32 c)
{
    u64 mixed_ = MixSeed(floorSeed, salt);
    mixed_ = MixSeed(mixed_, static_cast<u64>(static_cast<u32>(a)) + 0x9E3779B97F4A7C15ULL);
    mixed_ = MixSeed(mixed_, static_cast<u64>(static_cast<u32>(b)) + 0xBF58476D1CE4E5B9ULL);
    mixed_ = MixSeed(mixed_, static_cast<u64>(static_cast<u32>(c)) + 0x94D049BB133111EBULL);
    return mixed_;
}

Craftsmanship RollCraftsmanship(Rng& rng, i32 wornWeight, i32 standardWeight, i32 fineWeight,
                                i32 masterWeight)
{
    const i32 total_ = wornWeight + standardWeight + fineWeight + masterWeight;
    const i32 roll_ = rng.NextI32(0, std::max(0, total_ - 1));
    if (roll_ < wornWeight)
        return Craftsmanship::Worn;
    if (roll_ < wornWeight + standardWeight)
        return Craftsmanship::Standard;
    if (roll_ < wornWeight + standardWeight + fineWeight)
        return Craftsmanship::Fine;
    return Craftsmanship::Masterwork;
}

ItemInstance MakeGear(ItemId id, Craftsmanship quality)
{
    return ItemInstance{id, ClampCraftsmanship(id, quality)};
}

BackpackKind RollBackpackKind(Rng& rng)
{
    const i32 roll_ = rng.NextI32(0, 99);
    if (roll_ < 38)
        return BackpackKind::Pouch;
    if (roll_ < 76)
        return BackpackKind::Leather;
    if (roll_ < 92)
        return BackpackKind::Expedition;
    if (roll_ < 98)
        return BackpackKind::Ironbound;
    return BackpackKind::Enchanted;
}

ChestRoll RollChestLoot(u64 floorSeed, i32 roomId, i32 chestIndex)
{
    ChestRoll roll_{};
    Rng rng_(LootIdentitySeed(floorSeed, kChestLootSalt, roomId, chestIndex, 1));

    const i32 treasureCount_ = rng_.NextI32(2, 3);
    for (i32 i_ = 0; i_ < treasureCount_; ++i_)
        roll_.Items.push_back(PickWeightedTreasure(rng_, true));

    if (rng_.NextI32(0, 99) < 42) {
        const bool armor_ = rng_.NextBool();
        if (armor_)
            roll_.Items.push_back(MakeGear(PickArmor(rng_), RollCraftsmanship(rng_, 20, 45, 28, 7)));
        else if (rng_.NextBool())
            roll_.Items.push_back(MakeGear(ItemId::Shield, RollCraftsmanship(rng_, 18, 50, 26, 6)));
        else
            roll_.Items.push_back(MakeGear(PickWeapon(rng_, false), RollCraftsmanship(rng_, 18, 48, 27, 7)));
    }

    if (rng_.NextI32(0, 99) < 10)
        roll_.Items.push_back(PickCursed(rng_));

    if (rng_.NextI32(0, 99) < 28) {
        roll_.HasPack = true;
        roll_.Pack = RollBackpackKind(rng_);
    }
    return roll_;
}

std::vector<ItemInstance> RollEnemyDeathLoot(u64 floorSeed, EntityKind kind, i32 roomId,
                                             i32 spawnIndex)
{
    std::vector<ItemInstance> loot_;
    Rng rng_(LootIdentitySeed(floorSeed, kEnemyLootSalt, roomId, spawnIndex, static_cast<i32>(kind)));
    const i32 roll_ = rng_.NextI32(0, 99);

    if (kind == EntityKind::Rat) {
        if (roll_ < 55)
            loot_.push_back(ItemId::Draught);
        else if (roll_ < 78)
            loot_.push_back(PickWeightedTreasure(rng_, false));
        else if (roll_ < 88)
            loot_.push_back(ItemId::Draught);
        return loot_;
    }

    if (kind == EntityKind::Goblin) {
        if (roll_ < 40)
            loot_.push_back(ItemId::CoinSack);
        else if (roll_ < 62)
            loot_.push_back(MakeGear(ItemId::Dagger, RollCraftsmanship(rng_, 25, 50, 22, 3)));
        else if (roll_ < 78)
            loot_.push_back(PickWeightedTreasure(rng_, false));
        else if (roll_ < 90)
            loot_.push_back(MakeGear(PickWeapon(rng_, true), RollCraftsmanship(rng_, 20, 50, 25, 5)));
        if (rng_.NextI32(0, 99) < 18)
            loot_.push_back(ItemId::GoldenGoblet);
        return loot_;
    }

    // Skeletons / guards: worn-to-fine arms, tomb relics, rare cursed artifacts.
    if (roll_ < 38)
        loot_.push_back(MakeGear(PickWeapon(rng_, false), RollCraftsmanship(rng_, 40, 40, 20, 0)));
    else if (roll_ < 58)
        loot_.push_back(MakeGear(ItemId::Shield, RollCraftsmanship(rng_, 35, 45, 20, 0)));
    else if (roll_ < 74)
        loot_.push_back(MakeGear(PickArmor(rng_), RollCraftsmanship(rng_, 40, 40, 20, 0)));
    else if (roll_ < 90)
        loot_.push_back(rng_.NextBool() ? ItemId::TombRing : ItemId::JeweledCrown);
    if (rng_.NextI32(0, 99) < 8)
        loot_.push_back(PickCursed(rng_));
    return loot_;
}

void RollEnemyEquipment(u64 floorSeed, EncounterSpawn& spawn, i32 spawnIndex)
{
    spawn.SpawnIndex = spawnIndex;
    spawn.DeathLoot = RollEnemyDeathLoot(floorSeed, spawn.Kind, spawn.RoomId, spawnIndex);
    Rng rng_(LootIdentitySeed(floorSeed, kEnemyLootSalt, spawn.RoomId, spawnIndex, 77));

    if (spawn.Kind == EntityKind::Skeleton) {
        spawn.Weapon = MakeGear(PickWeapon(rng_, false), RollCraftsmanship(rng_, 40, 40, 20, 0));
        if (rng_.NextI32(0, 99) < 45)
            spawn.Offhand = MakeGear(ItemId::Shield, RollCraftsmanship(rng_, 35, 45, 20, 0));
        if (rng_.NextI32(0, 99) < 55) {
            spawn.ArmorItem = MakeGear(PickArmor(rng_), RollCraftsmanship(rng_, 40, 40, 20, 0));
            spawn.Armor = spawn.ArmorItem.Id;
        }
        return;
    }
    if (spawn.Kind == EntityKind::Goblin) {
        if (rng_.NextI32(0, 99) < 50)
            spawn.Weapon = MakeGear(ItemId::Dagger, RollCraftsmanship(rng_, 30, 50, 18, 2));
        if (rng_.NextI32(0, 99) < 20) {
            spawn.ArmorItem = MakeGear(ItemId::LightArmor, RollCraftsmanship(rng_, 40, 45, 15, 0));
            spawn.Armor = spawn.ArmorItem.Id;
        }
    }
}

ItemId RollCombatRoomLoot(u64 floorSeed, i32 roomId, bool clearReward)
{
    Rng rng_(LootIdentitySeed(floorSeed, kRoomLootSalt, roomId, clearReward ? 1 : 0, 3));
    const i32 roll_ = rng_.NextI32(0, 99);
    if (clearReward) {
        if (roll_ < 40)
            return ItemId::Draught;
        if (roll_ < 75)
            return ItemId::CoinSack;
        return ItemId::GoldenGoblet;
    }
    if (roll_ < 30)
        return ItemId::Draught;
    if (roll_ < 55)
        return ItemId::CoinSack;
    if (roll_ < 70)
        return ItemId::Dagger;
    if (roll_ < 82)
        return ItemId::GoldenGoblet;
    return ItemId::GildedSignet;
}

} // namespace Graveweight
