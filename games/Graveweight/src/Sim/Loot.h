#pragma once

// Physical loot on the ground. Pickup, drop, and steal all go through this world so later greed
// thresholds, pack theft rules, and cursed items stay out of movement and combat.

#include <vector>

#include <Emerald/Math/Vec2.h>

#include "Sim/Inventory.h"

namespace Graveweight {

inline constexpr f32 kPlayerLootRange = 36.0f;
inline constexpr f32 kCreatureLootRange = 18.0f;

struct GroundItem {
    ItemId Id = ItemId::None; // mirrors Item.Id so older ItemId checks stay valid
    ItemInstance Item{};
    Emerald::Vec2 Position{};
    bool Alive = true;
    bool PlayerOwned = false;
};

struct GroundPack {
    DroppedBackpack Pack{};
    Emerald::Vec2 Position{};
    bool Alive = true;
    bool PlayerOwned = false;
};

// Who is allowed to take which ground item. Phase 0 goblins take anything above MinGreedValue.
struct GreedProfile {
    bool SeeksLoot = false;
    f32 NoticeRange = 88.0f;
    f32 PickupRange = kCreatureLootRange;
    f32 MinGreedValue = 0.0f;
    f32 CautionPlayerRange = 70.0f;
};

[[nodiscard]] f32 PackGreedValue(const DroppedBackpack& pack);

class LootWorld {
public:
    void Clear();
    void Spawn(ItemId item, Emerald::Vec2 position, bool playerOwned = false);
    void Spawn(ItemInstance item, Emerald::Vec2 position, bool playerOwned = false);
    void SpawnMany(const std::vector<ItemId>& items, Emerald::Vec2 position, bool playerOwned = false);
    void SpawnMany(const std::vector<ItemInstance>& items, Emerald::Vec2 position,
                   bool playerOwned = false);
    void SpawnPack(const DroppedBackpack& pack, Emerald::Vec2 position, bool playerOwned = false);

    [[nodiscard]] std::vector<GroundItem>& GetItems() { return m_Items; }
    [[nodiscard]] const std::vector<GroundItem>& GetItems() const { return m_Items; }
    [[nodiscard]] const std::vector<GroundPack>& GetPacks() const { return m_Packs; }
    [[nodiscard]] GroundItem* FindNearest(Emerald::Vec2 position, f32 range, f32 minGreedValue);
    [[nodiscard]] const GroundItem* FindNearest(Emerald::Vec2 position, f32 range,
                                                f32 minGreedValue) const;
    [[nodiscard]] GroundPack* FindNearestPack(Emerald::Vec2 position, f32 range, f32 minGreedValue);
    [[nodiscard]] const GroundPack* FindNearestPack(Emerald::Vec2 position, f32 range,
                                                    f32 minGreedValue) const;

    // Moves nearby ground items into the inventory. Recovers a dropped pack when none is worn.
    // Returns how many pickups succeeded (items plus a recovered pack).
    u32 PickupNearby(Inventory& inventory, Emerald::Vec2 position, f32 range, f32 minGreedValue);
    bool TryPickupOne(Inventory& inventory, GroundItem& item);
    bool TryPickupPack(Inventory& inventory, GroundPack& pack);
    // Steals one eligible item from an abandoned pack. Prefers highest greed / equipment.
    ItemInstance StealBestFromPack(Inventory& inventory, GroundPack& pack, f32 capacity,
                                   ThiefKind thief);
    bool TryTakePack(Inventory& inventory, GroundPack& pack, ThiefKind thief);
    void ClampPositions(Emerald::Vec2 (*clampPoint)(Emerald::Vec2, f32, void*), void* context,
                        f32 radius);
    // Overflow from a smaller replacement pack is left on the ground beside the swapped pack.
    void SpillItems(const std::vector<ItemInstance>& items, Emerald::Vec2 position,
                    bool playerOwned = false);

private:
    std::vector<GroundItem> m_Items;
    std::vector<GroundPack> m_Packs;
};

} // namespace Graveweight
