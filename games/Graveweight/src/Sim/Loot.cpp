#include "Sim/Loot.h"

#include <Emerald/Math/Math.h>

namespace Graveweight {

f32 PackGreedValue(const DroppedBackpack& pack)
{
    f32 value_ = pack.Spec.BaseWeight;
    for (ItemInstance item_ : pack.Contents)
        value_ += InstanceSaleValue(item_);
    return value_;
}

void LootWorld::Clear()
{
    m_Items.clear();
    m_Packs.clear();
}

void LootWorld::Spawn(ItemId item, Emerald::Vec2 position, bool playerOwned)
{
    Spawn(ItemInstance{item}, position, playerOwned);
}

void LootWorld::Spawn(ItemInstance item, Emerald::Vec2 position, bool playerOwned)
{
    if (item.Empty())
        return;
    item.Quality = ClampCraftsmanship(item.Id, item.Quality);
    GroundItem ground_{};
    ground_.Item = item;
    ground_.Id = item.Id;
    ground_.Position = position;
    ground_.Alive = true;
    ground_.PlayerOwned = playerOwned;
    m_Items.push_back(ground_);
}

void LootWorld::SpawnMany(const std::vector<ItemId>& items, Emerald::Vec2 position, bool playerOwned)
{
    f32 offset_ = 0.0f;
    for (ItemId item_ : items) {
        Spawn(item_, position + Emerald::Vec2(offset_, 10.0f), playerOwned);
        offset_ += 14.0f;
    }
}

void LootWorld::SpawnMany(const std::vector<ItemInstance>& items, Emerald::Vec2 position,
                          bool playerOwned)
{
    f32 offset_ = 0.0f;
    for (ItemInstance item_ : items) {
        Spawn(item_, position + Emerald::Vec2(offset_, 10.0f), playerOwned);
        offset_ += 14.0f;
    }
}

void LootWorld::SpawnPack(const DroppedBackpack& pack, Emerald::Vec2 position, bool playerOwned)
{
    if (!pack.Dropped)
        return;
    GroundPack ground_{};
    ground_.Pack = pack;
    ground_.Position = position;
    ground_.Alive = true;
    ground_.PlayerOwned = playerOwned;
    m_Packs.push_back(ground_);
}

void LootWorld::SpillItems(const std::vector<ItemInstance>& items, Emerald::Vec2 position,
                           bool playerOwned)
{
    SpawnMany(items, position, playerOwned);
}

GroundItem* LootWorld::FindNearest(Emerald::Vec2 position, f32 range, f32 minGreedValue)
{
    GroundItem* best_ = nullptr;
    f32 bestDist_ = range;
    for (GroundItem& item_ : m_Items) {
        if (!item_.Alive)
            continue;
        if (InstanceSaleValue(item_.Item) < minGreedValue)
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

GroundPack* LootWorld::FindNearestPack(Emerald::Vec2 position, f32 range, f32 minGreedValue)
{
    GroundPack* best_ = nullptr;
    f32 bestDist_ = range;
    for (GroundPack& pack_ : m_Packs) {
        if (!pack_.Alive)
            continue;
        if (PackGreedValue(pack_.Pack) < minGreedValue)
            continue;
        const f32 dist_ = Emerald::Distance(position, pack_.Position);
        if (dist_ <= bestDist_) {
            bestDist_ = dist_;
            best_ = &pack_;
        }
    }
    return best_;
}

const GroundPack* LootWorld::FindNearestPack(Emerald::Vec2 position, f32 range,
                                             f32 minGreedValue) const
{
    return const_cast<LootWorld*>(this)->FindNearestPack(position, range, minGreedValue);
}

bool LootWorld::TryPickupOne(Inventory& inventory, GroundItem& item)
{
    if (!item.Alive || !inventory.AddCarried(item.Item))
        return false;
    item.Alive = false;
    return true;
}

ItemInstance LootWorld::StealBestFromPack(Inventory& inventory, GroundPack& pack, f32 capacity,
                                          ThiefKind thief)
{
    if (!pack.Alive || !pack.Pack.Dropped)
        return {};
    if (!PackAllowsTheft(pack.Pack.Spec, thief))
        return {};

    isize bestIndex_ = -1;
    f32 bestValue_ = -1.0f;
    bool bestGear_ = false;
    for (usize i_ = 0; i_ < pack.Pack.Contents.size(); ++i_) {
        const ItemInstance item_ = pack.Pack.Contents[i_];
        if (InstanceWeight(item_) > capacity)
            continue;
        const bool gear_ = IsGear(item_.Id);
        const f32 value_ = InstanceSaleValue(item_);
        if (bestIndex_ < 0 || value_ > bestValue_ ||
            (value_ == bestValue_ && gear_ && !bestGear_)) {
            bestIndex_ = static_cast<isize>(i_);
            bestValue_ = value_;
            bestGear_ = gear_;
        }
    }
    if (bestIndex_ < 0)
        return {};

    const ItemInstance stolen_ = pack.Pack.Contents[static_cast<usize>(bestIndex_)];
    if (!inventory.AddCarried(stolen_))
        return {};
    pack.Pack.Contents.erase(pack.Pack.Contents.begin() + bestIndex_);
    return stolen_;
}

bool LootWorld::TryTakePack(Inventory& inventory, GroundPack& pack, ThiefKind thief)
{
    if (!pack.Alive || !pack.Pack.Dropped)
        return false;
    if (thief == ThiefKind::Rat && pack.Pack.Spec.m_RatProof)
        return false;
    if (inventory.HasBackpack())
        return false;
    if (!inventory.RecoverBackpack(pack.Pack))
        return false;
    pack.Alive = false;
    return true;
}

bool LootWorld::TryPickupPack(Inventory& inventory, GroundPack& pack)
{
    if (!pack.Alive || !pack.Pack.Dropped)
        return false;
    if (!inventory.HasBackpack()) {
        if (!inventory.RecoverBackpack(pack.Pack))
            return false;
        const std::vector<ItemInstance> spilled_ = inventory.SpillOverflow();
        pack.Alive = false;
        SpillItems(spilled_, pack.Position, pack.PlayerOwned);
        return true;
    }
    DroppedBackpack outgoing_{};
    if (!inventory.SwapBackpack(pack.Pack, outgoing_))
        return inventory.TakePackContents(pack.Pack) > 0;
    const std::vector<ItemInstance> spilled_ = inventory.SpillOverflow();
    pack.Pack = outgoing_;
    pack.Alive = outgoing_.Dropped;
    SpillItems(spilled_, pack.Position, pack.PlayerOwned);
    return true;
}

void LootWorld::ClampPositions(Emerald::Vec2 (*clampPoint)(Emerald::Vec2, f32, void*), void* context,
                               f32 radius)
{
    if (clampPoint == nullptr)
        return;
    for (GroundItem& item_ : m_Items) {
        if (item_.Alive)
            item_.Position = clampPoint(item_.Position, radius, context);
    }
    for (GroundPack& pack_ : m_Packs) {
        if (pack_.Alive)
            pack_.Position = clampPoint(pack_.Position, radius, context);
    }
}

u32 LootWorld::PickupNearby(Inventory& inventory, Emerald::Vec2 position, f32 range,
                            f32 minGreedValue)
{
    u32 taken_ = 0;
    GroundPack* nearestPack_ = FindNearestPack(position, range, minGreedValue);
    if (nearestPack_ != nullptr && TryPickupPack(inventory, *nearestPack_))
        ++taken_;
    for (GroundItem& item_ : m_Items) {
        if (!item_.Alive)
            continue;
        if (InstanceSaleValue(item_.Item) < minGreedValue)
            continue;
        if (Emerald::Distance(position, item_.Position) > range)
            continue;
        if (TryPickupOne(inventory, item_))
            ++taken_;
    }
    return taken_;
}

} // namespace Graveweight
