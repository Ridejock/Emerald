#include "Sim/Inventory.h"

#include <algorithm>

namespace Graveweight {

bool PackAllowsTheft(const BackpackSpec& spec, ThiefKind thief)
{
    if (spec.TheftResist >= 1.0f)
        return false;
    if (thief == ThiefKind::Rat && spec.m_RatProof)
        return false;
    return true;
}

BackpackSpec LeatherPack()
{
    BackpackSpec spec_{};
    spec_.Kind = BackpackKind::Leather;
    spec_.Name = "LEATHER PACK";
    spec_.Capacity = 30.0f;
    spec_.BaseWeight = 4.0f;
    spec_.m_ContentsWeightMultiplier = 1.0f;
    spec_.m_RatProof = false;
    spec_.SlotLimit = 30;
    return spec_;
}

BackpackSpec IronboundPack()
{
    BackpackSpec spec_{};
    spec_.Kind = BackpackKind::Ironbound;
    spec_.Name = "IRONBOUND PACK";
    spec_.Capacity = 25.0f;
    spec_.BaseWeight = 12.0f;
    spec_.m_ContentsWeightMultiplier = 1.0f;
    spec_.m_RatProof = true;
    spec_.SlotLimit = 25;
    spec_.Metal = Material::Iron;
    return spec_;
}

BackpackSpec ExpeditionPack()
{
    BackpackSpec spec_{};
    spec_.Kind = BackpackKind::Expedition;
    spec_.Name = "EXPEDITION PACK";
    spec_.Capacity = 60.0f;
    spec_.BaseWeight = 10.0f;
    spec_.m_ContentsWeightMultiplier = 1.0f;
    spec_.m_RatProof = false;
    spec_.SlotLimit = 60;
    return spec_;
}

BackpackSpec EnchantedPack()
{
    BackpackSpec spec_{};
    spec_.Kind = BackpackKind::Enchanted;
    spec_.Name = "ENCHANTED PACK";
    spec_.Capacity = 40.0f;
    spec_.BaseWeight = 6.0f;
    spec_.m_ContentsWeightMultiplier = 0.5f;
    spec_.m_RatProof = false;
    spec_.m_Enchanted = true;
    spec_.SlotLimit = 40;
    return spec_;
}

BackpackSpec PouchPack()
{
    BackpackSpec spec_{};
    spec_.Kind = BackpackKind::Pouch;
    spec_.Name = "POUCH";
    spec_.Capacity = 12.0f;
    spec_.BaseWeight = 1.0f;
    spec_.m_ContentsWeightMultiplier = 1.0f;
    spec_.m_RatProof = false;
    spec_.m_Enchanted = false;
    spec_.SlotLimit = 12;
    return spec_;
}

BackpackSpec PackFromKind(BackpackKind kind)
{
    switch (kind) {
    case BackpackKind::Ironbound:
        return IronboundPack();
    case BackpackKind::Expedition:
        return ExpeditionPack();
    case BackpackKind::Enchanted:
        return EnchantedPack();
    case BackpackKind::Pouch:
        return PouchPack();
    case BackpackKind::Leather:
        return LeatherPack();
    }
    return LeatherPack();
}

bool PackCanEnchant(BackpackKind kind)
{
    return kind == BackpackKind::Expedition || kind == BackpackKind::Ironbound;
}

BackpackSpec EnchantPack(BackpackSpec spec)
{
    if (!PackCanEnchant(spec.Kind))
        return spec;
    spec.m_Enchanted = true;
    spec.m_ContentsWeightMultiplier = 0.5f;
    if (spec.Kind == BackpackKind::Expedition)
        spec.Name = "ENCHANTED EXPEDITION";
    else
        spec.Name = "ENCHANTED IRONBOUND";
    return spec;
}

BackpackSpec DefaultBackpack()
{
    return LeatherPack();
}

const char* BackpackKindName(BackpackKind kind)
{
    switch (kind) {
    case BackpackKind::Pouch:
        return "POUCH";
    case BackpackKind::Leather:
        return "LEATHER PACK";
    case BackpackKind::Expedition:
        return "EXPEDITION PACK";
    case BackpackKind::Ironbound:
        return "IRONBOUND PACK";
    case BackpackKind::Enchanted:
        return "ENCHANTED PACK";
    }
    return "PACK";
}

ItemInstance Inventory::Normalize(ItemInstance item)
{
    item.Quality = ClampCraftsmanship(item.Id, item.Quality);
    return item;
}

void Inventory::Clear()
{
    m_Weapon = {};
    m_Secondary = {};
    m_Offhand = {};
    m_Armor = {};
    m_Artifact = {};
    m_Backpack.clear();
    m_OtherCarried.clear();
    m_BackpackSpec = DefaultBackpack();
    m_HasBackpack = true;
}

void Inventory::WearBackpack(BackpackSpec spec)
{
    m_BackpackSpec = spec;
    m_HasBackpack = true;
}

void Inventory::LeaveWithoutBackpack()
{
    m_Backpack.clear();
    m_HasBackpack = false;
}

ItemInstance Inventory::GetEquipped(EquipSlot slot) const
{
    const ItemInstance* slot_ = SlotRef(slot);
    return slot_ != nullptr ? *slot_ : ItemInstance{};
}

bool Inventory::HasInBackpack(ItemId item) const
{
    return std::find(m_Backpack.begin(), m_Backpack.end(), item) != m_Backpack.end();
}

bool Inventory::HasInBackpack(ItemInstance item) const
{
    return std::find(m_Backpack.begin(), m_Backpack.end(), Normalize(item)) != m_Backpack.end();
}

f32 Inventory::BackpackContentsWeight() const
{
    return SumItemWeight(m_Backpack);
}

bool Inventory::CanAccept(ItemId item) const
{
    return CanAccept(ItemInstance{item});
}

bool Inventory::CanAccept(ItemInstance item) const
{
    item = Normalize(item);
    if (!m_HasBackpack || item.Empty() || m_Backpack.size() >= m_BackpackSpec.SlotLimit)
        return false;
    const f32 nextContents_ = BackpackContentsWeight() + InstanceWeight(item);
    return nextContents_ <= m_BackpackSpec.Capacity;
}

f32 Inventory::SumItemWeight(const std::vector<ItemInstance>& items)
{
    f32 weight_ = 0.0f;
    for (ItemInstance item_ : items)
        weight_ += InstanceWeight(item_);
    return weight_;
}

f32 Inventory::EquippedWeight() const
{
    return InstanceWeight(m_Weapon) + InstanceWeight(m_Secondary) + InstanceWeight(m_Offhand) +
           InstanceWeight(m_Armor) + InstanceWeight(m_Artifact);
}

f32 Inventory::ArmorWeight() const
{
    return InstanceWeight(m_Armor);
}

f32 Inventory::BackpackWeight() const
{
    if (!m_HasBackpack)
        return 0.0f;
    return m_BackpackSpec.BaseWeight +
           SumItemWeight(m_Backpack) * m_BackpackSpec.m_ContentsWeightMultiplier;
}

f32 Inventory::OtherCarriedWeight() const
{
    return SumItemWeight(m_OtherCarried);
}

f32 Inventory::TotalWeight() const
{
    return EquippedWeight() + BackpackWeight() + OtherCarriedWeight();
}

f32 Inventory::ArmorRating() const
{
    f32 rating_ = InstanceArmor(m_Armor);
    if (GetItem(m_Offhand).Kind == ItemKind::Offhand)
        rating_ += GetItem(m_Offhand).Armor; // shield defense is not the primary block stat
    return rating_;
}

f32 Inventory::BlockBonus() const
{
    return InstanceBlockBonus(m_Offhand);
}

f32 Inventory::DamageBonus() const
{
    return InstanceDamageBonus(m_Weapon);
}

f32 Inventory::PoiseBonus() const
{
    // Only equipped armor contributes poise. Backpack contents and loose treasure add none.
    return GetItem(m_Armor).PoiseBonus;
}

ArmorTier Inventory::GetArmorTier() const
{
    return ArmorTierOf(m_Armor.Id);
}

f32 Inventory::ArmorAttackTimingMul() const
{
    if (m_Armor.Empty())
        return 1.0f;
    return GetItem(m_Armor).AttackTimingMul;
}

f32 Inventory::ArmorKnockbackResist() const
{
    if (m_Armor.Empty())
        return 0.0f;
    return GetItem(m_Armor).KnockbackResist;
}

f32 Inventory::ArmorBlockChipResist() const
{
    if (m_Armor.Empty())
        return 0.0f;
    return GetItem(m_Armor).BlockChipResist;
}

f32 Inventory::CursedStaminaRegenMul() const
{
    if (!IsArtifact(m_Artifact.Id))
        return 1.0f;
    return GetItem(m_Artifact).StaminaRegenMul;
}

f32 Inventory::CursedStaminaCostMul() const
{
    if (m_Artifact.Id != ItemId::BloodCharm)
        return 1.0f;
    return GetItem(m_Artifact).StaminaCostMul;
}

f32 Inventory::CursedDamageMul() const
{
    if (!IsArtifact(m_Artifact.Id))
        return 1.0f;
    return GetItem(m_Artifact).DamageMul;
}

f32 Inventory::CarryCapacityMul() const
{
    if (!IsArtifact(m_Artifact.Id))
        return 1.0f;
    return GetItem(m_Artifact).CarryCapacityMul;
}

f32 Inventory::TreasureSaleMul() const
{
    if (!IsArtifact(m_Artifact.Id))
        return 1.0f;
    return GetItem(m_Artifact).TreasureSaleMul;
}

f32 Inventory::StaminaActionCostMul() const
{
    if (m_Artifact.Id != ItemId::GreedAmulet)
        return 1.0f;
    return GetItem(m_Artifact).StaminaCostMul;
}

bool Inventory::HasCursedArtifact() const
{
    return IsCursed(m_Artifact.Id);
}

bool Inventory::HasBoundArtifactEquipped() const
{
    return ArtifactIsBound(m_Artifact);
}

bool Inventory::ArtifactIsBound(ItemInstance item) const
{
    return InstanceIsBound(item);
}

bool Inventory::CleanseEquippedArtifact()
{
    if (m_Artifact.Empty() || !InstanceIsBound(m_Artifact))
        return false;
    m_Artifact.Unbound = true;
    return true;
}

bool Inventory::ArtifactLocked() const
{
    return HasBoundArtifactEquipped();
}

bool Inventory::HoldsWeapon(ItemId item) const
{
    return item != ItemId::None && (m_Weapon.Id == item || m_Secondary.Id == item);
}

bool Inventory::StoreUnequipped(ItemInstance item)
{
    if (item.Empty())
        return true;
    if (!m_HasBackpack)
        return false;
    if (!CanAccept(item))
        return false;
    m_Backpack.push_back(Normalize(item));
    return true;
}

bool Inventory::AddToBackpack(ItemId item)
{
    return AddToBackpack(ItemInstance{item});
}

bool Inventory::AddToBackpack(ItemInstance item)
{
    item = Normalize(item);
    if (!CanAccept(item))
        return false;
    m_Backpack.push_back(item);
    return true;
}

bool Inventory::AddOtherCarried(ItemId item)
{
    return AddOtherCarried(ItemInstance{item});
}

bool Inventory::AddOtherCarried(ItemInstance item)
{
    item = Normalize(item);
    if (item.Empty())
        return false;
    m_OtherCarried.push_back(item);
    return true;
}

bool Inventory::AddCarried(ItemId item)
{
    return AddCarried(ItemInstance{item});
}

bool Inventory::AddCarried(ItemInstance item)
{
    if (m_HasBackpack)
        return AddToBackpack(item);
    return AddOtherCarried(item);
}

bool Inventory::RemoveFromCarry(ItemInstance item, std::vector<ItemInstance>*& source, isize& index)
{
    item = Normalize(item);
    auto foundPack_ = std::find(m_Backpack.begin(), m_Backpack.end(), item);
    if (foundPack_ != m_Backpack.end()) {
        source = &m_Backpack;
        index = static_cast<isize>(foundPack_ - m_Backpack.begin());
        return true;
    }
    auto foundLoose_ = std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item);
    if (foundLoose_ != m_OtherCarried.end()) {
        source = &m_OtherCarried;
        index = static_cast<isize>(foundLoose_ - m_OtherCarried.begin());
        return true;
    }
    source = nullptr;
    index = -1;
    return false;
}

bool Inventory::RemoveFromCarry(ItemId item, std::vector<ItemInstance>*& source, isize& index)
{
    auto foundPack_ = std::find(m_Backpack.begin(), m_Backpack.end(), item);
    if (foundPack_ != m_Backpack.end()) {
        source = &m_Backpack;
        index = static_cast<isize>(foundPack_ - m_Backpack.begin());
        return true;
    }
    auto foundLoose_ = std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item);
    if (foundLoose_ != m_OtherCarried.end()) {
        source = &m_OtherCarried;
        index = static_cast<isize>(foundLoose_ - m_OtherCarried.begin());
        return true;
    }
    source = nullptr;
    index = -1;
    return false;
}

bool Inventory::ResolveTwoHandedConflict(ItemInstance incoming, EquipSlot slot)
{
    if (slot == EquipSlot::Weapon && IsTwoHanded(incoming.Id) && !m_Offhand.Empty())
        return StoreUnequipped(m_Offhand) ? (m_Offhand = {}, true) : false;
    if (slot == EquipSlot::Secondary && IsTwoHanded(incoming.Id) && m_Weapon.Empty() &&
        !m_Offhand.Empty())
        return StoreUnequipped(m_Offhand) ? (m_Offhand = {}, true) : false;
    if (slot == EquipSlot::Offhand && IsTwoHanded(m_Weapon.Id)) {
        if (!StoreUnequipped(m_Weapon))
            return false;
        m_Weapon = {};
        if (!m_Secondary.Empty()) {
            m_Weapon = m_Secondary;
            m_Secondary = {};
        }
        return true;
    }
    return true;
}

bool Inventory::EquipFromBackpackImpl(ItemInstance item)
{
    item = Normalize(item);
    const ItemDef& def_ = GetItem(item);
    if (def_.Kind != ItemKind::Weapon && def_.Kind != ItemKind::Offhand &&
        def_.Kind != ItemKind::Armor && def_.Kind != ItemKind::Cursed)
        return false;

    std::vector<ItemInstance>* source_ = nullptr;
    isize index_ = -1;
    if (item.Quality != Craftsmanship::Standard) {
        if (!RemoveFromCarry(item, source_, index_) || source_ == nullptr)
            return false;
    } else if (!RemoveFromCarry(item.Id, source_, index_) || source_ == nullptr) {
        return false;
    }

    ItemInstance held_ = (*source_)[static_cast<usize>(index_)];
    source_->erase(source_->begin() + index_);

    if (def_.Kind == ItemKind::Weapon) {
        EquipSlot slot_ = EquipSlot::Weapon;
        if (m_Weapon.Empty()) {
            if (!ResolveTwoHandedConflict(held_, slot_)) {
                source_->push_back(held_);
                return false;
            }
            m_Weapon = held_;
            return true;
        }
        if (m_Secondary.Empty()) {
            slot_ = EquipSlot::Secondary;
            if (!ResolveTwoHandedConflict(held_, slot_)) {
                source_->push_back(held_);
                return false;
            }
            m_Secondary = held_;
            return true;
        }
        const ItemInstance previous_ = m_Weapon;
        if (!ResolveTwoHandedConflict(held_, EquipSlot::Weapon) || !StoreUnequipped(previous_)) {
            source_->push_back(held_);
            return false;
        }
        m_Weapon = held_;
        return true;
    }

    const EquipSlot slot_ = SlotFor(def_.Kind);
    ItemInstance* slotRef_ = SlotRef(slot_);
    if (slotRef_ == nullptr) {
        source_->push_back(held_);
        return false;
    }
    if (slot_ == EquipSlot::Artifact && ArtifactLocked()) {
        source_->push_back(held_);
        return false;
    }
    if (!ResolveTwoHandedConflict(held_, slot_)) {
        source_->push_back(held_);
        return false;
    }
    if (!slotRef_->Empty()) {
        if (slot_ == EquipSlot::Artifact && InstanceIsBound(*slotRef_)) {
            source_->push_back(held_);
            return false;
        }
        if (!StoreUnequipped(*slotRef_)) {
            source_->push_back(held_);
            return false;
        }
    }
    if (slot_ == EquipSlot::Artifact)
        held_.Unbound = false;
    *slotRef_ = held_;
    return true;
}

bool Inventory::EquipFromBackpack(ItemId item)
{
    return EquipFromBackpack(ItemInstance{item});
}

bool Inventory::EquipFromBackpack(ItemInstance item)
{
    const Inventory snapshot_ = *this;
    if (!EquipFromBackpackImpl(item)) {
        *this = snapshot_;
        return false;
    }
    return true;
}

bool Inventory::EquipToSlot(ItemId item, EquipSlot slot)
{
    return EquipToSlot(ItemInstance{item}, slot);
}

bool Inventory::OverwriteEquipped(EquipSlot slot, ItemInstance item)
{
    item = Normalize(item);
    ItemInstance* slotRef_ = SlotRef(slot);
    if (slotRef_ == nullptr || item.Empty())
        return false;
    const ItemDef& def_ = GetItem(item);
    const bool kindOk_ =
        (slot == EquipSlot::Weapon || slot == EquipSlot::Secondary) ? def_.Kind == ItemKind::Weapon
        : slot == EquipSlot::Offhand                               ? def_.Kind == ItemKind::Offhand
        : slot == EquipSlot::Armor                                 ? def_.Kind == ItemKind::Armor
        : slot == EquipSlot::Artifact                              ? def_.Kind == ItemKind::Cursed
                                                                   : false;
    if (!kindOk_)
        return false;
    *slotRef_ = item;
    return true;
}

bool Inventory::EquipToSlot(ItemInstance item, EquipSlot slot)
{
    const Inventory snapshot_ = *this;
    item = Normalize(item);
    const ItemDef& def_ = GetItem(item);
    const bool kindOk_ =
        (slot == EquipSlot::Weapon || slot == EquipSlot::Secondary) ? def_.Kind == ItemKind::Weapon
        : slot == EquipSlot::Offhand                               ? def_.Kind == ItemKind::Offhand
        : slot == EquipSlot::Armor                                 ? def_.Kind == ItemKind::Armor
        : slot == EquipSlot::Artifact                              ? def_.Kind == ItemKind::Cursed
                                                                   : false;
    if (!kindOk_)
        return false;

    std::vector<ItemInstance>* source_ = nullptr;
    isize index_ = -1;
    if (item.Quality != Craftsmanship::Standard) {
        if (!RemoveFromCarry(item, source_, index_) || source_ == nullptr)
            return false;
    } else if (!RemoveFromCarry(item.Id, source_, index_) || source_ == nullptr) {
        return false;
    }
    ItemInstance held_ = (*source_)[static_cast<usize>(index_)];
    source_->erase(source_->begin() + index_);

    ItemInstance* slotRef_ = SlotRef(slot);
    if (slotRef_ == nullptr) {
        *this = snapshot_;
        return false;
    }
    if (slot == EquipSlot::Artifact && ArtifactLocked()) {
        *this = snapshot_;
        return false;
    }
    if (!ResolveTwoHandedConflict(held_, slot)) {
        *this = snapshot_;
        return false;
    }
    if (!slotRef_->Empty()) {
        if (slot == EquipSlot::Artifact && InstanceIsBound(*slotRef_)) {
            *this = snapshot_;
            return false;
        }
        if (!StoreUnequipped(*slotRef_)) {
            *this = snapshot_;
            return false;
        }
    }
    if (slot == EquipSlot::Artifact)
        held_.Unbound = false;
    *slotRef_ = held_;
    return true;
}

bool Inventory::UnequipImpl(EquipSlot slot)
{
    ItemInstance* slot_ = SlotRef(slot);
    if (slot_ == nullptr || slot_->Empty())
        return false;
    if (slot == EquipSlot::Artifact && InstanceIsBound(*slot_))
        return false;
    if (!StoreUnequipped(*slot_))
        return false;
    *slot_ = {};
    if (slot == EquipSlot::Weapon && !m_Secondary.Empty()) {
        m_Weapon = m_Secondary;
        m_Secondary = {};
        if (IsTwoHanded(m_Weapon.Id) && !m_Offhand.Empty()) {
            if (!StoreUnequipped(m_Offhand))
                return false;
            m_Offhand = {};
        }
    }
    return true;
}

bool Inventory::Unequip(EquipSlot slot)
{
    const Inventory snapshot_ = *this;
    if (!UnequipImpl(slot)) {
        *this = snapshot_;
        return false;
    }
    return true;
}

bool Inventory::SwapWeaponsImpl()
{
    const ItemInstance incoming_ = m_Secondary;
    if (IsTwoHanded(incoming_.Id) && !m_Offhand.Empty()) {
        if (!StoreUnequipped(m_Offhand))
            return false;
        m_Offhand = {};
    }
    const ItemInstance previous_ = m_Weapon;
    m_Weapon = m_Secondary;
    m_Secondary = previous_;
    return true;
}

bool Inventory::SwapWeapons()
{
    const Inventory snapshot_ = *this;
    if (!SwapWeaponsImpl()) {
        *this = snapshot_;
        return false;
    }
    return true;
}

bool Inventory::SelectWeaponSlot(bool secondary)
{
    if (!secondary)
        return true;
    if (m_Secondary.Empty())
        return false;
    return SwapWeapons();
}

bool Inventory::TransferItem(ItemId item)
{
    return TransferItem(ItemInstance{item});
}

bool Inventory::TransferItem(ItemInstance item)
{
    if (item.Empty())
        return false;
    if (m_Weapon.Id == item.Id && (item.Quality == Craftsmanship::Standard || m_Weapon == item))
        return Unequip(EquipSlot::Weapon);
    if (m_Secondary.Id == item.Id && (item.Quality == Craftsmanship::Standard || m_Secondary == item))
        return Unequip(EquipSlot::Secondary);
    if (m_Offhand.Id == item.Id && (item.Quality == Craftsmanship::Standard || m_Offhand == item))
        return Unequip(EquipSlot::Offhand);
    if (m_Armor.Id == item.Id && (item.Quality == Craftsmanship::Standard || m_Armor == item))
        return Unequip(EquipSlot::Armor);
    if (m_Artifact.Id == item.Id)
        return Unequip(EquipSlot::Artifact);
    if (HasInBackpack(item.Id) ||
        std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item.Id) != m_OtherCarried.end()) {
        if (IsGear(item.Id) || IsArtifact(item.Id))
            return item.Quality == Craftsmanship::Standard ? EquipFromBackpack(item.Id)
                                                           : EquipFromBackpack(item);
        if (!m_HasBackpack)
            return false;
        auto loose_ = std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item.Id);
        if (loose_ != m_OtherCarried.end()) {
            if (!CanAccept(*loose_))
                return false;
            const ItemInstance moved_ = *loose_;
            m_OtherCarried.erase(loose_);
            m_Backpack.push_back(moved_);
            return true;
        }
    }
    return false;
}

bool Inventory::ToggleGear(ItemId item)
{
    return ToggleGear(ItemInstance{item});
}

bool Inventory::ToggleGear(ItemInstance item)
{
    const ItemDef& def_ = GetItem(item);
    if (def_.Kind != ItemKind::Weapon && def_.Kind != ItemKind::Offhand &&
        def_.Kind != ItemKind::Armor && def_.Kind != ItemKind::Cursed)
        return false;
    if (def_.Kind == ItemKind::Weapon) {
        if (m_Weapon.Id == item.Id)
            return Unequip(EquipSlot::Weapon);
        if (m_Secondary.Id == item.Id)
            return Unequip(EquipSlot::Secondary);
        if (HasInBackpack(item.Id) ||
            std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item.Id) != m_OtherCarried.end())
            return EquipFromBackpack(item.Quality == Craftsmanship::Standard ? ItemInstance{item.Id}
                                                                            : item);
        return false;
    }
    const EquipSlot slot_ = SlotFor(def_.Kind);
    if (GetEquipped(slot_).Id == item.Id)
        return Unequip(slot_);
    if (HasInBackpack(item.Id) ||
        std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item.Id) != m_OtherCarried.end())
        return EquipFromBackpack(item.Quality == Craftsmanship::Standard ? ItemInstance{item.Id}
                                                                        : item);
    return false;
}

ItemInstance Inventory::ConsumeFirst()
{
    auto takeConsumable_ = [](std::vector<ItemInstance>& items) -> ItemInstance {
        for (usize i_ = 0; i_ < items.size(); ++i_) {
            if (GetItem(items[i_]).Kind != ItemKind::Consumable)
                continue;
            const ItemInstance item_ = items[i_];
            items.erase(items.begin() + static_cast<isize>(i_));
            return item_;
        }
        return {};
    };

    const ItemInstance fromPack_ = takeConsumable_(m_Backpack);
    if (!fromPack_.Empty())
        return fromPack_;
    return takeConsumable_(m_OtherCarried);
}

u32 Inventory::Count(ItemId item) const
{
    u32 count_ = 0;
    for (ItemInstance held_ : m_Backpack) {
        if (held_.Id == item)
            ++count_;
    }
    for (ItemInstance held_ : m_OtherCarried) {
        if (held_.Id == item)
            ++count_;
    }
    return count_;
}

u32 Inventory::ItemCount() const
{
    u32 count_ = static_cast<u32>(m_Backpack.size() + m_OtherCarried.size());
    if (!m_Weapon.Empty())
        ++count_;
    if (!m_Secondary.Empty())
        ++count_;
    if (!m_Offhand.Empty())
        ++count_;
    if (!m_Armor.Empty())
        ++count_;
    if (!m_Artifact.Empty())
        ++count_;
    return count_;
}

bool Inventory::ContainsItem(ItemId item) const
{
    if (item == ItemId::None)
        return false;
    if (m_Weapon.Id == item || m_Secondary.Id == item || m_Offhand.Id == item || m_Armor.Id == item ||
        m_Artifact.Id == item)
        return true;
    if (HasInBackpack(item))
        return true;
    return std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item) != m_OtherCarried.end();
}

bool Inventory::ContainsItem(ItemInstance item) const
{
    item = Normalize(item);
    if (item.Empty())
        return false;
    if (m_Weapon == item || m_Secondary == item || m_Offhand == item || m_Armor == item ||
        m_Artifact == item)
        return true;
    if (HasInBackpack(item))
        return true;
    return std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item) != m_OtherCarried.end();
}

ItemInstance Inventory::DropItem(ItemId item)
{
    return DropItem(ItemInstance{item});
}

ItemInstance Inventory::DropItem(ItemInstance item)
{
    item = Normalize(item);
    if (item.Empty())
        return {};

    auto dropFrom_ = [item](std::vector<ItemInstance>& items) -> ItemInstance {
        auto found_ = item.Quality == Craftsmanship::Standard
                          ? std::find(items.begin(), items.end(), item.Id)
                          : std::find(items.begin(), items.end(), item);
        if (found_ == items.end() || InstanceIsBound(*found_))
            return {};
        const ItemInstance dropped_ = *found_;
        items.erase(found_);
        return dropped_;
    };
    const ItemInstance fromPack_ = dropFrom_(m_Backpack);
    if (!fromPack_.Empty())
        return fromPack_;
    const ItemInstance fromLoose_ = dropFrom_(m_OtherCarried);
    if (!fromLoose_.Empty())
        return fromLoose_;

    auto dropSlot_ = [item](ItemInstance& slot) -> ItemInstance {
        if (slot.Id != item.Id || InstanceIsBound(slot))
            return {};
        if (item.Quality != Craftsmanship::Standard && slot != item)
            return {};
        const ItemInstance dropped_ = slot;
        slot = {};
        return dropped_;
    };
    if (m_Artifact.Id == item.Id)
        return dropSlot_(m_Artifact);
    if (m_Armor.Id == item.Id)
        return dropSlot_(m_Armor);
    if (m_Offhand.Id == item.Id)
        return dropSlot_(m_Offhand);
    if (m_Secondary.Id == item.Id)
        return dropSlot_(m_Secondary);
    if (m_Weapon.Id == item.Id) {
        const ItemInstance dropped_ = dropSlot_(m_Weapon);
        if (!m_Secondary.Empty()) {
            m_Weapon = m_Secondary;
            m_Secondary = {};
        }
        return dropped_;
    }
    return {};
}

ItemInstance Inventory::ExtractItem(ItemInstance item)
{
    return DropItem(item);
}

ItemInstance Inventory::DropLast()
{
    auto dropFrom_ = [](std::vector<ItemInstance>& items) -> ItemInstance {
        for (usize i_ = items.size(); i_ > 0; --i_) {
            const ItemInstance item_ = items[i_ - 1];
            if (InstanceIsBound(item_))
                continue;
            items.erase(items.begin() + static_cast<isize>(i_ - 1));
            return item_;
        }
        return {};
    };

    const ItemInstance fromPack_ = dropFrom_(m_Backpack);
    if (!fromPack_.Empty())
        return fromPack_;
    const ItemInstance fromLoose_ = dropFrom_(m_OtherCarried);
    if (!fromLoose_.Empty())
        return fromLoose_;

    if (!m_Artifact.Empty() && !InstanceIsBound(m_Artifact)) {
        const ItemInstance item_ = m_Artifact;
        m_Artifact = {};
        return item_;
    }
    if (!m_Armor.Empty() && !HasItemFlag(m_Armor.Id, ItemFlag::Bound)) {
        const ItemInstance item_ = m_Armor;
        m_Armor = {};
        return item_;
    }
    if (!m_Offhand.Empty() && !HasItemFlag(m_Offhand.Id, ItemFlag::Bound)) {
        const ItemInstance item_ = m_Offhand;
        m_Offhand = {};
        return item_;
    }
    if (!m_Secondary.Empty() && !HasItemFlag(m_Secondary.Id, ItemFlag::Bound)) {
        const ItemInstance item_ = m_Secondary;
        m_Secondary = {};
        return item_;
    }
    if (!m_Weapon.Empty() && !HasItemFlag(m_Weapon.Id, ItemFlag::Bound)) {
        const ItemInstance item_ = m_Weapon;
        m_Weapon = {};
        return item_;
    }
    return {};
}

DroppedBackpack Inventory::DropBackpack()
{
    DroppedBackpack dropped_{};
    if (!m_HasBackpack)
        return dropped_;

    dropped_.Dropped = true;
    dropped_.Spec = m_BackpackSpec;
    std::vector<ItemInstance> kept_;
    for (ItemInstance item_ : m_Backpack) {
        if (InstanceIsBound(item_))
            kept_.push_back(item_);
        else
            dropped_.Contents.push_back(item_);
    }
    m_Backpack.clear();
    m_OtherCarried.insert(m_OtherCarried.end(), kept_.begin(), kept_.end());
    m_HasBackpack = false;
    return dropped_;
}

std::vector<ItemInstance> Inventory::DumpOtherCarried()
{
    std::vector<ItemInstance> dropped_;
    std::vector<ItemInstance> kept_;
    for (ItemInstance item_ : m_OtherCarried) {
        if (InstanceIsBound(item_))
            kept_.push_back(item_);
        else
            dropped_.push_back(item_);
    }
    m_OtherCarried = std::move(kept_);
    return dropped_;
}

std::vector<ItemInstance> Inventory::DumpEquipped()
{
    std::vector<ItemInstance> dropped_;
    auto take_ = [&](ItemInstance& slot) {
        if (slot.Empty() || InstanceIsBound(slot))
            return;
        dropped_.push_back(slot);
        slot = {};
    };
    take_(m_Weapon);
    take_(m_Secondary);
    take_(m_Offhand);
    take_(m_Armor);
    take_(m_Artifact);
    return dropped_;
}

bool Inventory::RecoverBackpack(const DroppedBackpack& pack)
{
    if (!pack.Dropped || m_HasBackpack)
        return false;
    m_BackpackSpec = pack.Spec;
    m_Backpack = pack.Contents;
    m_HasBackpack = true;
    SpillOverflow();
    return true;
}

std::vector<ItemInstance> Inventory::SpillOverflow()
{
    std::vector<ItemInstance> spilled_;
    if (!m_HasBackpack)
        return spilled_;
    while (!m_Backpack.empty() && (m_Backpack.size() > m_BackpackSpec.SlotLimit ||
                                   BackpackContentsWeight() > m_BackpackSpec.Capacity + 0.001f)) {
        spilled_.push_back(m_Backpack.back());
        m_Backpack.pop_back();
    }
    return spilled_;
}

bool Inventory::SwapBackpack(const DroppedBackpack& incoming, DroppedBackpack& outgoing)
{
    outgoing = {};
    if (!incoming.Dropped)
        return false;
    if (!m_HasBackpack)
        return RecoverBackpack(incoming);
    outgoing = DropBackpack();
    if (!RecoverBackpack(incoming)) {
        if (outgoing.Dropped)
            RecoverBackpack(outgoing);
        outgoing = {};
        return false;
    }
    return outgoing.Dropped;
}

u32 Inventory::TakePackContents(DroppedBackpack& pack)
{
    u32 taken_ = 0;
    std::vector<ItemInstance> kept_;
    for (ItemInstance item_ : pack.Contents) {
        if (AddCarried(item_))
            ++taken_;
        else
            kept_.push_back(item_);
    }
    pack.Contents = std::move(kept_);
    return taken_;
}

ItemInstance Inventory::StealOne(ThiefKind thief)
{
    if (!AllowsTheftBy(thief))
        return {};
    for (usize i_ = m_Backpack.size(); i_ > 0; --i_) {
        const ItemInstance item_ = m_Backpack[i_ - 1];
        if (InstanceIsBound(item_))
            continue;
        m_Backpack.erase(m_Backpack.begin() + static_cast<isize>(i_ - 1));
        return item_;
    }
    return {};
}

ItemInstance* Inventory::SlotRef(EquipSlot slot)
{
    switch (slot) {
    case EquipSlot::Weapon:
        return &m_Weapon;
    case EquipSlot::Offhand:
        return &m_Offhand;
    case EquipSlot::Armor:
        return &m_Armor;
    case EquipSlot::Secondary:
        return &m_Secondary;
    case EquipSlot::Artifact:
        return &m_Artifact;
    }
    return nullptr;
}

const ItemInstance* Inventory::SlotRef(EquipSlot slot) const
{
    switch (slot) {
    case EquipSlot::Weapon:
        return &m_Weapon;
    case EquipSlot::Offhand:
        return &m_Offhand;
    case EquipSlot::Armor:
        return &m_Armor;
    case EquipSlot::Secondary:
        return &m_Secondary;
    case EquipSlot::Artifact:
        return &m_Artifact;
    }
    return nullptr;
}

EquipSlot Inventory::SlotFor(ItemKind kind)
{
    if (kind == ItemKind::Offhand)
        return EquipSlot::Offhand;
    if (kind == ItemKind::Armor)
        return EquipSlot::Armor;
    if (kind == ItemKind::Cursed)
        return EquipSlot::Artifact;
    return EquipSlot::Weapon;
}

f32 TreasureSaleValue(ItemId item, const Inventory& inventory)
{
    return TreasureSaleValue(ItemInstance{item}, inventory);
}

f32 TreasureSaleValue(ItemInstance item, const Inventory& inventory)
{
    if (!IsTreasure(item.Id))
        return 0.0f;
    return InstanceSaleValue(item) * inventory.TreasureSaleMul();
}

f32 ItemSaleValue(ItemId item, const Inventory& inventory)
{
    return ItemSaleValue(ItemInstance{item}, inventory);
}

f32 ItemSaleValue(ItemInstance item, const Inventory& inventory)
{
    if (IsTreasure(item.Id))
        return TreasureSaleValue(item, inventory);
    return InstanceSaleValue(item);
}

} // namespace Graveweight
