#include "Sim/Inventory.h"

#include <algorithm>

namespace Deadweight {

BackpackSpec DefaultBackpack()
{
    return BackpackSpec{};
}

void Inventory::Clear()
{
    m_Weapon = ItemId::None;
    m_Offhand = ItemId::None;
    m_Armor = ItemId::None;
    m_Backpack.clear();
}

ItemId Inventory::GetEquipped(EquipSlot slot) const
{
    const ItemId* slot_ = SlotRef(slot);
    return slot_ != nullptr ? *slot_ : ItemId::None;
}

bool Inventory::HasInBackpack(ItemId item) const
{
    return std::find(m_Backpack.begin(), m_Backpack.end(), item) != m_Backpack.end();
}

bool Inventory::CanAccept(ItemId item) const
{
    return item != ItemId::None && m_Backpack.size() < m_BackpackSpec.SlotLimit;
}

f32 Inventory::EquippedWeight() const
{
    return GetItem(m_Weapon).Weight + GetItem(m_Offhand).Weight + GetItem(m_Armor).Weight;
}

f32 Inventory::BackpackWeight() const
{
    f32 weight_ = 0.0f;
    for (ItemId item_ : m_Backpack)
        weight_ += GetItem(item_).Weight;
    return weight_ * m_BackpackSpec.ContentsWeightMul;
}

f32 Inventory::TotalWeight() const
{
    return EquippedWeight() + BackpackWeight();
}

f32 Inventory::ArmorRating() const
{
    return GetItem(m_Weapon).Armor + GetItem(m_Offhand).Armor + GetItem(m_Armor).Armor;
}

f32 Inventory::BlockBonus() const
{
    return GetItem(m_Offhand).BlockBonus;
}

f32 Inventory::DamageBonus() const
{
    return GetItem(m_Weapon).DamageBonus;
}

f32 Inventory::PoiseBonus() const
{
    return GetItem(m_Weapon).PoiseBonus + GetItem(m_Offhand).PoiseBonus +
           GetItem(m_Armor).PoiseBonus;
}

bool Inventory::AddToBackpack(ItemId item)
{
    if (!CanAccept(item))
        return false;
    m_Backpack.push_back(item);
    return true;
}

bool Inventory::EquipFromBackpack(ItemId item)
{
    const ItemDef& def_ = GetItem(item);
    if (def_.Kind != ItemKind::Weapon && def_.Kind != ItemKind::Offhand &&
        def_.Kind != ItemKind::Armor)
        return false;

    const auto found_ = std::find(m_Backpack.begin(), m_Backpack.end(), item);
    if (found_ == m_Backpack.end())
        return false;

    ItemId* slot_ = SlotRef(SlotFor(def_.Kind));
    if (slot_ == nullptr)
        return false;

    m_Backpack.erase(found_);
    if (*slot_ != ItemId::None)
        m_Backpack.push_back(*slot_);
    *slot_ = item;
    return true;
}

bool Inventory::Unequip(EquipSlot slot)
{
    ItemId* slot_ = SlotRef(slot);
    if (slot_ == nullptr || *slot_ == ItemId::None)
        return false;
    if (!CanAccept(*slot_))
        return false;
    m_Backpack.push_back(*slot_);
    *slot_ = ItemId::None;
    return true;
}

bool Inventory::ToggleGear(ItemId item)
{
    const ItemDef& def_ = GetItem(item);
    if (def_.Kind != ItemKind::Weapon && def_.Kind != ItemKind::Offhand &&
        def_.Kind != ItemKind::Armor)
        return false;
    const EquipSlot slot_ = SlotFor(def_.Kind);
    if (GetEquipped(slot_) == item)
        return Unequip(slot_);
    if (HasInBackpack(item))
        return EquipFromBackpack(item);
    return false;
}

ItemId Inventory::ConsumeFirst()
{
    for (usize i_ = 0; i_ < m_Backpack.size(); ++i_) {
        if (GetItem(m_Backpack[i_]).Kind != ItemKind::Consumable)
            continue;
        const ItemId item_ = m_Backpack[i_];
        m_Backpack.erase(m_Backpack.begin() + static_cast<isize>(i_));
        return item_;
    }
    return ItemId::None;
}

u32 Inventory::Count(ItemId item) const
{
    u32 count_ = 0;
    for (ItemId held_ : m_Backpack) {
        if (held_ == item)
            ++count_;
    }
    return count_;
}

ItemId Inventory::DropLast()
{
    for (usize i_ = m_Backpack.size(); i_ > 0; --i_) {
        const ItemId item_ = m_Backpack[i_ - 1];
        if (HasItemFlag(item_, ItemFlag::Bound))
            continue;
        m_Backpack.erase(m_Backpack.begin() + static_cast<isize>(i_ - 1));
        return item_;
    }
    if (m_Armor != ItemId::None && !HasItemFlag(m_Armor, ItemFlag::Bound)) {
        const ItemId item_ = m_Armor;
        m_Armor = ItemId::None;
        return item_;
    }
    if (m_Offhand != ItemId::None && !HasItemFlag(m_Offhand, ItemFlag::Bound)) {
        const ItemId item_ = m_Offhand;
        m_Offhand = ItemId::None;
        return item_;
    }
    if (m_Weapon != ItemId::None && !HasItemFlag(m_Weapon, ItemFlag::Bound)) {
        const ItemId item_ = m_Weapon;
        m_Weapon = ItemId::None;
        return item_;
    }
    return ItemId::None;
}

std::vector<ItemId> Inventory::DropBackpack()
{
    std::vector<ItemId> dropped_;
    std::vector<ItemId> kept_;
    for (ItemId item_ : m_Backpack) {
        if (HasItemFlag(item_, ItemFlag::Bound))
            kept_.push_back(item_);
        else
            dropped_.push_back(item_);
    }
    m_Backpack = std::move(kept_);
    return dropped_;
}

ItemId Inventory::StealOne()
{
    if (!AllowsTheft())
        return ItemId::None;
    for (usize i_ = m_Backpack.size(); i_ > 0; --i_) {
        const ItemId item_ = m_Backpack[i_ - 1];
        if (HasItemFlag(item_, ItemFlag::Bound))
            continue;
        m_Backpack.erase(m_Backpack.begin() + static_cast<isize>(i_ - 1));
        return item_;
    }
    return ItemId::None;
}

ItemId* Inventory::SlotRef(EquipSlot slot)
{
    switch (slot) {
    case EquipSlot::Weapon:
        return &m_Weapon;
    case EquipSlot::Offhand:
        return &m_Offhand;
    case EquipSlot::Armor:
        return &m_Armor;
    }
    return nullptr;
}

const ItemId* Inventory::SlotRef(EquipSlot slot) const
{
    switch (slot) {
    case EquipSlot::Weapon:
        return &m_Weapon;
    case EquipSlot::Offhand:
        return &m_Offhand;
    case EquipSlot::Armor:
        return &m_Armor;
    }
    return nullptr;
}

EquipSlot Inventory::SlotFor(ItemKind kind)
{
    if (kind == ItemKind::Offhand)
        return EquipSlot::Offhand;
    if (kind == ItemKind::Armor)
        return EquipSlot::Armor;
    return EquipSlot::Weapon;
}

} // namespace Deadweight
