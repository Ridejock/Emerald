#include "Sim/Encounters.h"

#include <algorithm>
#include <cmath>

#include <Emerald/Math/Math.h>

#include "Sim/LootTables.h"
#include "Sim/Rng.h"

namespace Graveweight {

namespace {

using Emerald::Distance;
using Emerald::Vec2;

constexpr u64 kEncounterSalt = 0xE4C01404A11CEull;
constexpr u64 kLootSalt = 0x10071404C0FFEEull;

struct Candidate {
    i32 X = 0;
    i32 Y = 0;
    Vec2 Position{};
};

void ShuffleCandidates(std::vector<Candidate>& candidates, Rng& rng)
{
    for (usize i_ = candidates.size(); i_ > 1; --i_) {
        const usize j_ = static_cast<usize>(rng.NextI32(0, static_cast<i32>(i_) - 1));
        std::swap(candidates[i_ - 1], candidates[j_]);
    }
}

std::vector<Candidate> CollectRoomCandidates(const DungeonFloor& floor, i32 roomId, f32 radius)
{
    std::vector<Candidate> candidates_;
    if (roomId < 0 || static_cast<usize>(roomId) >= floor.GetRooms().size())
        return candidates_;
    const DungeonRoom& room_ = floor.GetRooms()[static_cast<usize>(roomId)];
    for (i32 y_ = room_.MinY; y_ <= room_.MaxY; ++y_) {
        for (i32 x_ = room_.MinX; x_ <= room_.MaxX; ++x_) {
            if (floor.RoomIdAt(x_, y_) != roomId)
                continue;
            if (floor.TileAt(x_, y_) != TileKind::Floor)
                continue;
            const Vec2 position_ = floor.TileCenter(x_, y_);
            if (!IsValidEncounterTile(floor, roomId, position_, radius))
                continue;
            candidates_.push_back({x_, y_, position_});
        }
    }
    return candidates_;
}

bool FarFromPicked(Vec2 position, const std::vector<Vec2>& picked)
{
    for (Vec2 other_ : picked) {
        if (Distance(position, other_) < kSpawnSeparation)
            return false;
    }
    return true;
}

bool TakeSpawn(std::vector<Candidate>& candidates, std::vector<Vec2>& picked, Vec2& out)
{
    for (const Candidate& candidate_ : candidates) {
        if (!FarFromPicked(candidate_.Position, picked))
            continue;
        out = candidate_.Position;
        picked.push_back(out);
        return true;
    }
    return false;
}

i32 MaxGraphDistance(const DungeonFloor& floor)
{
    i32 farthest_ = 1;
    for (const DungeonRoom& room_ : floor.GetRooms())
        farthest_ = std::max(farthest_, floor.GraphDistance(floor.GetStartRoom(), room_.Id));
    return farthest_;
}

void AddEnemy(FloorPopulation& population, EntityKind kind, Vec2 position, i32 roomId, u64 seed)
{
    EncounterSpawn spawn_{};
    spawn_.Kind = kind;
    spawn_.Armor = ItemId::None;
    spawn_.Position = position;
    spawn_.RoomId = roomId;
    RollEnemyEquipment(seed, spawn_, static_cast<i32>(population.Enemies.size()));
    population.Enemies.push_back(spawn_);
}

void AddLoot(FloorPopulation& population, ItemInstance item, Vec2 position, i32 roomId,
             bool clearReward)
{
    LootSpawn spawn_{};
    spawn_.Item = item;
    spawn_.Id = item.Id;
    spawn_.Position = position;
    spawn_.RoomId = roomId;
    spawn_.ClearReward = clearReward;
    population.Loot.push_back(spawn_);
}

void PlaceKinds(FloorPopulation& population, const DungeonFloor& floor, i32 roomId,
                const std::vector<EntityKind>& kinds, Rng& rng, std::vector<Vec2>& picked)
{
    std::vector<Candidate> tiles_ = CollectRoomCandidates(floor, roomId, 13.0f);
    ShuffleCandidates(tiles_, rng);
    for (EntityKind kind_ : kinds) {
        Vec2 position_{};
        if (!TakeSpawn(tiles_, picked, position_))
            break;
        AddEnemy(population, kind_, position_, roomId, floor.GetSeed());
    }
}

EncounterTemplate PickCombatTemplate(Rng& rng, f32 depth)
{
    const i32 roll_ = rng.NextI32(0, 99);
    if (depth < 0.34f) {
        if (roll_ < 40)
            return EncounterTemplate::RatNest;
        if (roll_ < 75)
            return EncounterTemplate::GoblinAmbush;
        return EncounterTemplate::TreasureRaiders;
    }
    if (depth < 0.67f) {
        if (roll_ < 35)
            return EncounterTemplate::InfestedGuardroom;
        if (roll_ < 70)
            return EncounterTemplate::MixedPatrol;
        return EncounterTemplate::TreasureRaiders;
    }
    if (roll_ < 40)
        return EncounterTemplate::BonePatrol;
    if (roll_ < 75)
        return EncounterTemplate::MixedPatrol;
    return EncounterTemplate::InfestedGuardroom;
}

std::vector<EntityKind> CombatTemplateKinds(EncounterTemplate encounter, Rng& rng)
{
    std::vector<EntityKind> kinds_;
    switch (encounter) {
    case EncounterTemplate::BonePatrol:
        kinds_ = {EntityKind::Skeleton, EntityKind::Skeleton};
        break;
    case EncounterTemplate::RatNest: {
        const i32 count_ = rng.NextI32(3, 4);
        kinds_.assign(static_cast<usize>(count_), EntityKind::Rat);
        break;
    }
    case EncounterTemplate::GoblinAmbush:
        kinds_ = {EntityKind::Goblin, EntityKind::Goblin};
        break;
    case EncounterTemplate::MixedPatrol:
        kinds_ = {EntityKind::Skeleton, EntityKind::Skeleton, EntityKind::Goblin};
        break;
    case EncounterTemplate::InfestedGuardroom:
        kinds_ = {EntityKind::Skeleton, EntityKind::Rat, EntityKind::Rat};
        break;
    case EncounterTemplate::TreasureRaiders:
        kinds_ = {EntityKind::Goblin, EntityKind::Rat, EntityKind::Rat};
        break;
    default:
        break;
    }
    return kinds_;
}

void PopulateCombatRoom(const DungeonFloor& floor, const DungeonRoom& room, Rng& enemyRng, Rng& lootRng,
                        i32 maxDistance, FloorPopulation& population)
{
    const i32 distance_ = std::max(1, floor.GraphDistance(floor.GetStartRoom(), room.Id));
    const f32 depth_ =
        maxDistance <= 1 ? 0.0f
                         : static_cast<f32>(distance_ - 1) / static_cast<f32>(maxDistance - 1);
    const EncounterTemplate encounter_ = PickCombatTemplate(enemyRng, depth_);
    const std::vector<EntityKind> kinds_ = CombatTemplateKinds(encounter_, enemyRng);
    std::vector<Vec2> picked_;
    PlaceKinds(population, floor, room.Id, kinds_, enemyRng, picked_);
    population.Rooms.push_back({room.Id, encounter_});

    std::vector<Candidate> lootTiles_ = CollectRoomCandidates(floor, room.Id, 8.0f);
    ShuffleCandidates(lootTiles_, lootRng);
    std::vector<Vec2> lootPicked_ = picked_;
    Vec2 lootAt_{};
    if (TakeSpawn(lootTiles_, lootPicked_, lootAt_)) {
        AddLoot(population, RollCombatRoomLoot(floor.GetSeed(), room.Id, false), lootAt_, room.Id,
                false);
    }
    Vec2 rewardAt_{};
    if (TakeSpawn(lootTiles_, lootPicked_, rewardAt_)) {
        AddLoot(population, RollCombatRoomLoot(floor.GetSeed(), room.Id, true), rewardAt_, room.Id,
                true);
    }
}

void PopulateLootRoom(const DungeonFloor& floor, const DungeonRoom& room, Rng& enemyRng, Rng& lootRng,
                      FloorPopulation& population)
{
    std::vector<Candidate> lootTiles_ = CollectRoomCandidates(floor, room.Id, 8.0f);
    ShuffleCandidates(lootTiles_, lootRng);
    std::vector<Vec2> picked_;

    ChestSpawn chest_{};
    chest_.RoomId = room.Id;
    chest_.Closed = true;
    const ChestRoll rolled_ =
        RollChestLoot(floor.GetSeed(), room.Id, static_cast<i32>(population.Chests.size()));
    chest_.Contents = rolled_.Items;
    chest_.HasPack = rolled_.HasPack;
    chest_.Pack = rolled_.Pack;
    if (!TakeSpawn(lootTiles_, picked_, chest_.Position))
        chest_.Position = room.Spawn;
    population.Chests.push_back(chest_);

    const i32 guardRoll_ = enemyRng.NextI32(0, 99);
    EncounterTemplate guard_ = EncounterTemplate::LootEmpty;
    std::vector<EntityKind> kinds_;
    if (guardRoll_ < 25) {
        guard_ = EncounterTemplate::LootEmpty;
    } else if (guardRoll_ < 50) {
        guard_ = EncounterTemplate::LootRats;
        kinds_.assign(enemyRng.NextBool() ? 1u : 2u, EntityKind::Rat);
    } else if (guardRoll_ < 80) {
        guard_ = EncounterTemplate::LootGoblin;
        kinds_ = {EntityKind::Goblin};
    } else {
        guard_ = EncounterTemplate::LootGoblins;
        kinds_ = {EntityKind::Goblin, EntityKind::Goblin};
    }
    PlaceKinds(population, floor, room.Id, kinds_, enemyRng, picked_);
    population.Rooms.push_back({room.Id, guard_});
}

i32 CountKind(const std::vector<EntityKind>& kinds, EntityKind kind)
{
    i32 count_ = 0;
    for (EntityKind current_ : kinds) {
        if (current_ == kind)
            ++count_;
    }
    return count_;
}

} // namespace

bool IsClearOfDoorways(const DungeonFloor& floor, Vec2 position, f32 clearance)
{
    for (const DungeonDoorway& doorway_ : floor.GetDoorways()) {
        if (Distance(position, doorway_.Position) < clearance)
            return false;
        if (Distance(position, floor.TileCenter(doorway_.TileX, doorway_.TileY)) < clearance)
            return false;
    }
    const f32 tile_ = floor.GetTileSize();
    const i32 radiusTiles_ = std::max(1, static_cast<i32>(std::ceil(clearance / tile_)));
    const i32 x_ = static_cast<i32>(std::floor(position.x / tile_));
    const i32 y_ = static_cast<i32>(std::floor(position.y / tile_));
    for (i32 yy_ = y_ - radiusTiles_; yy_ <= y_ + radiusTiles_; ++yy_) {
        for (i32 xx_ = x_ - radiusTiles_; xx_ <= x_ + radiusTiles_; ++xx_) {
            if (floor.TileAt(xx_, yy_) != TileKind::Doorway)
                continue;
            if (Distance(position, floor.TileCenter(xx_, yy_)) < clearance)
                return false;
        }
    }
    return true;
}

bool IsValidEncounterTile(const DungeonFloor& floor, i32 roomId, Vec2 position, f32 radius)
{
    if (roomId < 0)
        return false;
    if (floor.FindRoomAt(position) != roomId)
        return false;
    if (!floor.IsWalkable(position) || !floor.CircleFits(position, radius))
        return false;
    const i32 x_ = static_cast<i32>(std::floor(position.x / floor.GetTileSize()));
    const i32 y_ = static_cast<i32>(std::floor(position.y / floor.GetTileSize()));
    if (floor.TileAt(x_, y_) != TileKind::Floor)
        return false;
    if (floor.RoomIdAt(x_, y_) != roomId)
        return false;
    return IsClearOfDoorways(floor, position, kDoorwaySpawnClearance);
}

bool MatchesCombatTemplate(const std::vector<EntityKind>& kinds)
{
    const i32 rats_ = CountKind(kinds, EntityKind::Rat);
    const i32 goblins_ = CountKind(kinds, EntityKind::Goblin);
    const i32 skeletons_ = CountKind(kinds, EntityKind::Skeleton);
    const i32 total_ = static_cast<i32>(kinds.size());
    if (skeletons_ == 2 && goblins_ == 0 && rats_ == 0 && total_ == 2)
        return true; // Bone Patrol
    if (rats_ >= 3 && rats_ <= 4 && goblins_ == 0 && skeletons_ == 0 && total_ == rats_)
        return true; // Rat Nest
    if (goblins_ == 2 && rats_ == 0 && skeletons_ == 0 && total_ == 2)
        return true; // Goblin Ambush
    if (skeletons_ == 2 && goblins_ == 1 && rats_ == 0 && total_ == 3)
        return true; // Mixed Patrol
    if (skeletons_ == 1 && rats_ == 2 && goblins_ == 0 && total_ == 3)
        return true; // Infested Guardroom
    if (goblins_ == 1 && rats_ == 2 && skeletons_ == 0 && total_ == 3)
        return true; // Treasure Raiders
    return false;
}

EncounterTemplate ClassifyLootGuard(const std::vector<EntityKind>& kinds)
{
    const i32 rats_ = CountKind(kinds, EntityKind::Rat);
    const i32 goblins_ = CountKind(kinds, EntityKind::Goblin);
    const i32 skeletons_ = CountKind(kinds, EntityKind::Skeleton);
    if (kinds.empty())
        return EncounterTemplate::LootEmpty;
    if (skeletons_ != 0)
        return EncounterTemplate::None;
    if (rats_ >= 1 && rats_ <= 2 && goblins_ == 0)
        return EncounterTemplate::LootRats;
    if (goblins_ == 1 && rats_ == 0)
        return EncounterTemplate::LootGoblin;
    if (goblins_ == 2 && rats_ == 0)
        return EncounterTemplate::LootGoblins;
    return EncounterTemplate::None;
}

const char* RoomStateName(RoomState state)
{
    switch (state) {
    case RoomState::Undiscovered:
        return "UNDISCOVERED";
    case RoomState::Discovered:
        return "DISCOVERED";
    case RoomState::Contested:
        return "CONTESTED";
    case RoomState::Cleared:
        return "CLEARED";
    }
    return "UNDISCOVERED";
}

const char* EncounterTemplateName(EncounterTemplate encounter)
{
    switch (encounter) {
    case EncounterTemplate::BonePatrol:
        return "BONE PATROL";
    case EncounterTemplate::RatNest:
        return "RAT NEST";
    case EncounterTemplate::GoblinAmbush:
        return "GOBLIN AMBUSH";
    case EncounterTemplate::MixedPatrol:
        return "MIXED PATROL";
    case EncounterTemplate::InfestedGuardroom:
        return "INFESTED GUARDROOM";
    case EncounterTemplate::TreasureRaiders:
        return "TREASURE RAIDERS";
    case EncounterTemplate::LootEmpty:
        return "LOOT EMPTY";
    case EncounterTemplate::LootRats:
        return "LOOT RATS";
    case EncounterTemplate::LootGoblin:
        return "LOOT GOBLIN";
    case EncounterTemplate::LootGoblins:
        return "LOOT GOBLINS";
    case EncounterTemplate::None:
        return "NONE";
    }
    return "NONE";
}

u64 FloorPopulation::Hash() const
{
    u64 hash_ = 0xD3AD1004C0FFEEULL;
    auto mix_ = [&](u64 value) {
        hash_ ^= value + 0x9E3779B97F4A7C15ULL + (hash_ << 6) + (hash_ >> 2);
    };
    mix_(static_cast<u64>(Enemies.size()));
    for (const EncounterSpawn& enemy_ : Enemies) {
        mix_(static_cast<u64>(enemy_.Kind));
        mix_(static_cast<u64>(enemy_.Armor));
        mix_(static_cast<u64>(enemy_.ArmorItem.Id));
        mix_(static_cast<u64>(enemy_.ArmorItem.Quality));
        mix_(static_cast<u64>(enemy_.Weapon.Id));
        mix_(static_cast<u64>(enemy_.Weapon.Quality));
        mix_(static_cast<u64>(enemy_.Offhand.Id));
        mix_(static_cast<u64>(enemy_.Offhand.Quality));
        mix_(static_cast<u64>(enemy_.DeathLoot.size()));
        for (ItemInstance drop_ : enemy_.DeathLoot) {
            mix_(static_cast<u64>(drop_.Id));
            mix_(static_cast<u64>(drop_.Quality));
        }
        mix_(static_cast<u64>(enemy_.RoomId));
        mix_(static_cast<u64>(enemy_.SpawnIndex));
        mix_(static_cast<u64>(static_cast<i32>(enemy_.Position.x)));
        mix_(static_cast<u64>(static_cast<i32>(enemy_.Position.y)));
    }
    mix_(static_cast<u64>(Loot.size()));
    for (const LootSpawn& loot_ : Loot) {
        mix_(static_cast<u64>(loot_.Id));
        mix_(static_cast<u64>(loot_.Item.Quality));
        mix_(static_cast<u64>(loot_.RoomId));
        mix_(loot_.ClearReward ? 1u : 0u);
        mix_(static_cast<u64>(static_cast<i32>(loot_.Position.x)));
        mix_(static_cast<u64>(static_cast<i32>(loot_.Position.y)));
    }
    mix_(static_cast<u64>(Chests.size()));
    for (const ChestSpawn& chest_ : Chests) {
        mix_(static_cast<u64>(chest_.RoomId));
        mix_(static_cast<u64>(static_cast<i32>(chest_.Position.x)));
        mix_(static_cast<u64>(static_cast<i32>(chest_.Position.y)));
        mix_(chest_.HasPack ? 1u : 0u);
        mix_(static_cast<u64>(chest_.Pack));
        mix_(static_cast<u64>(chest_.Contents.size()));
        for (ItemInstance item_ : chest_.Contents) {
            mix_(static_cast<u64>(item_.Id));
            mix_(static_cast<u64>(item_.Quality));
        }
    }
    mix_(static_cast<u64>(Rooms.size()));
    for (const RoomEncounter& room_ : Rooms) {
        mix_(static_cast<u64>(room_.RoomId));
        mix_(static_cast<u64>(room_.Template));
    }
    return hash_;
}

FloorPopulation PopulateFloor(const DungeonFloor& floor)
{
    FloorPopulation population_{};
    Rng enemyRng_(MixSeed(floor.GetSeed(), kEncounterSalt));
    Rng lootRng_(MixSeed(floor.GetSeed(), kLootSalt));
    const i32 maxDistance_ = MaxGraphDistance(floor);

    for (const DungeonRoom& room_ : floor.GetRooms()) {
        if (room_.Type == RoomType::Start || room_.Type == RoomType::Boss) {
            population_.Rooms.push_back({room_.Id, EncounterTemplate::None});
            continue;
        }
        if (room_.Type == RoomType::Loot)
            PopulateLootRoom(floor, room_, enemyRng_, lootRng_, population_);
        else
            PopulateCombatRoom(floor, room_, enemyRng_, lootRng_, maxDistance_, population_);
    }
    return population_;
}

} // namespace Graveweight
