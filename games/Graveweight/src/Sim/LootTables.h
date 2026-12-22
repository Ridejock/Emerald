#pragma once

// Seeded Phase 1.5 loot tables. Rolls are derived from the floor seed and a stable spawn
// identity so visit or kill order never changes a chest, room, or enemy drop.

#include <vector>

#include "Sim/Encounters.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Rng.h"

namespace Graveweight {

inline constexpr u64 kChestLootSalt = 0xC4E5715001005ull;
inline constexpr u64 kEnemyLootSalt = 0xE4E4015001005ull;
inline constexpr u64 kRoomLootSalt = 0xB00B1E15001005ull;

struct ChestRoll {
    std::vector<ItemInstance> Items;
    bool HasPack = false;
    BackpackKind Pack = BackpackKind::Pouch;
};

[[nodiscard]] u64 LootIdentitySeed(u64 floorSeed, u64 salt, i32 a, i32 b = 0, i32 c = 0);
[[nodiscard]] Craftsmanship RollCraftsmanship(Rng& rng, i32 wornWeight, i32 standardWeight,
                                              i32 fineWeight, i32 masterWeight);
[[nodiscard]] ItemInstance MakeGear(ItemId id, Craftsmanship quality);
[[nodiscard]] ChestRoll RollChestLoot(u64 floorSeed, i32 roomId, i32 chestIndex);
[[nodiscard]] std::vector<ItemInstance> RollEnemyDeathLoot(u64 floorSeed, EntityKind kind, i32 roomId,
                                                          i32 spawnIndex);
void RollEnemyEquipment(u64 floorSeed, EncounterSpawn& spawn, i32 spawnIndex);
[[nodiscard]] ItemId RollCombatRoomLoot(u64 floorSeed, i32 roomId, bool clearReward);
[[nodiscard]] BackpackKind RollBackpackKind(Rng& rng);

} // namespace Graveweight
