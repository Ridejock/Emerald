#include "Sim/Loot.h"

#include <Emerald/Math/Math.h>

namespace Deadweight {

void LootWorld::Clear()
{
    m_Items.clear();
}

void LootWorld::Spawn(ItemId item, Emerald::Vec2 position)
{
    if (item == ItemId::None)
        return;
    GroundItem ground_{};
    ground_.Id = item;
    ground_.Position = position;
    ground_.Alive = true;
    m_Items.push_back(ground_);
}

void LootWorld::SpawnMany(const std::vector<ItemId>& items, Emerald::Vec2 position)
{
    f32 offset_ = 0.0f;
    for (ItemId item_ : items) {
        Spawn(item_, position + Emerald::Vec2(offset_, 10.0f));
        offset_ += 14.0f;
    }
}

GroundItem* LootWorld::FindNearest(Emerald::Vec2 position, f32 range, f32 minGreedValue)
{
    GroundItem* best_ = nullptr;
    f32 bestDist_ = range;
    for (GroundItem& item_ : m_Items) {
        if (!item_.Alive)
            continue;
        if (GetItem(item_.Id).GreedValue < minGreedValue)
            continue;
        const f32 dist_ = Emerald::Distance(position, item_.Position);
        if (dist_ <= bestDist_) {
            bestDist_ = dist_;
            best_ = &item_;
        }
    }
    return best_;
}

const GroundItem* LootWorld::FindNearest(Emerald::Vec2 position, f32 range, f32 minGreedValue) const
{
    return const_cast<LootWorld*>(this)->FindNearest(position, range, minGreedValue);
}

bool LootWorld::TryPickupOne(Inventory& inventory, GroundItem& item)
{
    if (!item.Alive || !inventory.AddToBackpack(item.Id))
        return false;
    item.Alive = false;
    return true;
}

u32 LootWorld::PickupNearby(Inventory& inventory, Emerald::Vec2 position, f32 range,
                            f32 minGreedValue)
{
    u32 taken_ = 0;
    for (GroundItem& item_ : m_Items) {
        if (!item_.Alive)
            continue;
        if (GetItem(item_.Id).GreedValue < minGreedValue)
            continue;
        if (Emerald::Distance(position, item_.Position) > range)
            continue;
        if (TryPickupOne(inventory, item_))
            ++taken_;
    }
    return taken_;
}

} // namespace Deadweight
