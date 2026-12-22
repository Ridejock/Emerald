#pragma once

// Deterministic Phase 1.4 floor population: encounter templates, loot chests, and spawn validation.
// Layout stays in Dungeon; this module only places creatures, chests, and items from the floor seed.

#include <vector>

#include <Emerald/Math/Vec2.h>

#include "Sim/Dungeon.h"
#include "Sim/Entity.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"

namespace Graveweight {

inline constexpr f32 kDoorwaySpawnClearance = 72.0f;
inline constexpr f32 kSpawnSeparation = 28.0f;

enum class RoomState { Undiscovered, Discovered, Contested, Cleared };

enum class EncounterTemplate : u8 {
    None,
    BonePatrol,
    RatNest,
    GoblinAmbush,
    MixedPatrol,
    InfestedGuardroom,
    TreasureRaiders,
    LootEmpty,
    LootRats,
    LootGoblin,
    LootGoblins
};

struct EncounterSpawn {
    EntityKind Kind = EntityKind::Rat;
    ItemId Armor = ItemId::None;
    ItemInstance ArmorItem{};
    ItemInstance Weapon{};
    ItemInstance Offhand{};
    std::vector<ItemInstance> DeathLoot;
    Emerald::Vec2 Position{};
    i32 RoomId = -1;
    i32 SpawnIndex = 0;
};

struct LootSpawn {
    ItemId Id = ItemId::None;
    ItemInstance Item{};
    Emerald::Vec2 Position{};
    i32 RoomId = -1;
    bool ClearReward = false;
};

struct ChestSpawn {
    i32 RoomId = -1;
    Emerald::Vec2 Position{};
    std::vector<ItemInstance> Contents;
    bool HasPack = false;
    BackpackKind Pack = BackpackKind::Pouch;
    bool Closed = true;
};

struct RoomEncounter {
    i32 RoomId = -1;
    EncounterTemplate Template = EncounterTemplate::None;
};

struct FloorPopulation {
    std::vector<EncounterSpawn> Enemies;
    std::vector<LootSpawn> Loot;
    std::vector<ChestSpawn> Chests;
    std::vector<RoomEncounter> Rooms;

    [[nodiscard]] u64 Hash() const;
};

[[nodiscard]] FloorPopulation PopulateFloor(const DungeonFloor& floor);
[[nodiscard]] bool IsClearOfDoorways(const DungeonFloor& floor, Emerald::Vec2 position,
                                     f32 clearance = kDoorwaySpawnClearance);
[[nodiscard]] bool IsValidEncounterTile(const DungeonFloor& floor, i32 roomId, Emerald::Vec2 position,
                                        f32 radius);
[[nodiscard]] bool MatchesCombatTemplate(const std::vector<EntityKind>& kinds);
[[nodiscard]] EncounterTemplate ClassifyLootGuard(const std::vector<EntityKind>& kinds);
[[nodiscard]] const char* RoomStateName(RoomState state);
[[nodiscard]] const char* EncounterTemplateName(EncounterTemplate encounter);

} // namespace Graveweight
