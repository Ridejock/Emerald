#include "Sim/Inventory.h"

#include <algorithm>

namespace Deadweight {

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

void Inventory::Clear()
{
    m_Weapon = ItemId::None;
    m_Secondary = ItemId::None;
    m_Offhand = ItemId::None;
    m_Armor = ItemId::None;
    m_Artifact = ItemId::None;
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

ItemId Inventory::GetEquipped(EquipSlot slot) const
{
    const ItemId* slot_ = SlotRef(slot);
    return slot_ != nullptr ? *slot_ : ItemId::None;
}

bool Inventory::HasInBackpack(ItemId item) const
{
    return std::find(m_Backpack.begin(), m_Backpack.end(), item) != m_Backpack.end();
}

f32 Inventory::BackpackContentsWeight() const
{
    return SumItemWeight(m_Backpack);
}

bool Inventory::CanAccept(ItemId item) const
{
    if (!m_HasBackpack || item == ItemId::None || m_Backpack.size() >= m_BackpackSpec.SlotLimit)
        return false;
    const f32 nextContents_ = BackpackContentsWeight() + GetItem(item).Weight;
    return nextContents_ <= m_BackpackSpec.Capacity;
}

f32 Inventory::SumItemWeight(const std::vector<ItemId>& items)
{
    f32 weight_ = 0.0f;
    for (ItemId item_ : items)
        weight_ += GetItem(item_).Weight;
    return weight_;
}

f32 Inventory::EquippedWeight() const
{
    return GetItem(m_Weapon).Weight + GetItem(m_Secondary).Weight + GetItem(m_Offhand).Weight +
           GetItem(m_Armor).Weight + GetItem(m_Artifact).Weight;
}

f32 Inventory::ArmorWeight() const
{
    return GetItem(m_Armor).Weight;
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
    return GetItem(m_Weapon).Armor + GetItem(m_Secondary).Armor + GetItem(m_Offhand).Armor +
           GetItem(m_Armor).Armor;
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
    // Only equipped armor contributes poise. Backpack contents and loose treasure add none.
    return GetItem(m_Armor).PoiseBonus;
}

ArmorTier Inventory::GetArmorTier() const
{
    return ArmorTierOf(m_Armor);
}

f32 Inventory::ArmorAttackTimingMul() const
{
    if (m_Armor == ItemId::None)
        return 1.0f;
    return GetItem(m_Armor).AttackTimingMul;
}

f32 Inventory::ArmorKnockbackResist() const
{
    if (m_Armor == ItemId::None)
        return 0.0f;
    return GetItem(m_Armor).KnockbackResist;
}

f32 Inventory::ArmorBlockChipResist() const
{
    if (m_Armor == ItemId::None)
        return 0.0f;
    return GetItem(m_Armor).BlockChipResist;
}

f32 Inventory::CursedStaminaRegenMul() const
{
    if (!IsArtifact(m_Artifact))
        return 1.0f;
    return GetItem(m_Artifact).StaminaRegenMul;
}

f32 Inventory::CursedStaminaCostMul() const
{
    if (m_Artifact != ItemId::BloodCharm)
        return 1.0f;
    return GetItem(m_Artifact).StaminaCostMul;
}

f32 Inventory::CursedDamageMul() const
{
    if (!IsArtifact(m_Artifact))
        return 1.0f;
    return GetItem(m_Artifact).DamageMul;
}

f32 Inventory::CarryCapacityMul() const
{
    if (!IsArtifact(m_Artifact))
        return 1.0f;
    return GetItem(m_Artifact).CarryCapacityMul;
}

f32 Inventory::TreasureSaleMul() const
{
    if (!IsArtifact(m_Artifact))
        return 1.0f;
    return GetItem(m_Artifact).TreasureSaleMul;
}

f32 Inventory::StaminaActionCostMul() const
{
    if (m_Artifact != ItemId::GreedAmulet)
        return 1.0f;
    return GetItem(m_Artifact).StaminaCostMul;
}

bool Inventory::HasCursedArtifact() const
{
    return IsCursed(m_Artifact);
}

bool Inventory::HasBoundArtifactEquipped() const
{
    return m_Artifact != ItemId::None && HasItemFlag(m_Artifact, ItemFlag::Bound);
}

bool Inventory::ArtifactLocked() const
{
    return HasBoundArtifactEquipped();
}

bool Inventory::HoldsWeapon(ItemId item) const
{
    return item != ItemId::None && (m_Weapon == item || m_Secondary == item);
}

bool Inventory::StoreUnequipped(ItemId item)
{
    if (item == ItemId::None)
        return true;
    if (!m_HasBackpack)
        return false;
    if (!CanAccept(item))
        return false;
    m_Backpack.push_back(item);
    return true;
}

bool Inventory::AddToBackpack(ItemId item)
{
    if (!CanAccept(item))
        return false;
    m_Backpack.push_back(item);
    return true;
}

bool Inventory::AddOtherCarried(ItemId item)
{
    if (item == ItemId::None)
        return false;
    m_OtherCarried.push_back(item);
    return true;
}

bool Inventory::AddCarried(ItemId item)
{
    if (m_HasBackpack)
        return AddToBackpack(item);
    return AddOtherCarried(item);
}

bool Inventory::RemoveFromCarry(ItemId item, std::vector<ItemId>*& source, isize& index)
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

bool Inventory::ResolveTwoHandedConflict(ItemId incoming, EquipSlot slot)
{
    if (slot == EquipSlot::Weapon && IsTwoHanded(incoming) && m_Offhand != ItemId::None)
        return StoreUnequipped(m_Offhand) ? (m_Offhand = ItemId::None, true) : false;
    if (slot == EquipSlot::Secondary && IsTwoHanded(incoming) && m_Weapon == ItemId::None &&
        m_Offhand != ItemId::None)
        return StoreUnequipped(m_Offhand) ? (m_Offhand = ItemId::None, true) : false;
    if (slot == EquipSlot::Offhand && IsTwoHanded(m_Weapon)) {
        if (!StoreUnequipped(m_Weapon))
            return false;
        m_Weapon = ItemId::None;
        if (m_Secondary != ItemId::None) {
            m_Weapon = m_Secondary;
            m_Secondary = ItemId::None;
        }
        return true;
    }
    return true;
}

bool Inventory::EquipFromBackpackImpl(ItemId item)
{
    const ItemDef& def_ = GetItem(item);
    if (def_.Kind != ItemKind::Weapon && def_.Kind != ItemKind::Offhand &&
        def_.Kind != ItemKind::Armor && def_.Kind != ItemKind::Cursed)
        return false;

    std::vector<ItemId>* source_ = nullptr;
    isize index_ = -1;
    if (!RemoveFromCarry(item, source_, index_) || source_ == nullptr)
        return false;

    source_->erase(source_->begin() + index_);

    if (def_.Kind == ItemKind::Weapon) {
        EquipSlot slot_ = EquipSlot::Weapon;
        if (m_Weapon == ItemId::None) {
            if (!ResolveTwoHandedConflict(item, slot_)) {
                source_->push_back(item);
                return false;
            }
            m_Weapon = item;
            return true;
        }
        if (m_Secondary == ItemId::None) {
            slot_ = EquipSlot::Secondary;
            if (!ResolveTwoHandedConflict(item, slot_)) {
                source_->push_back(item);
                return false;
            }
            m_Secondary = item;
            return true;
        }
        const ItemId previous_ = m_Weapon;
        if (!ResolveTwoHandedConflict(item, EquipSlot::Weapon) || !StoreUnequipped(previous_)) {
            source_->push_back(item);
            return false;
        }
        m_Weapon = item;
        return true;
    }

    const EquipSlot slot_ = SlotFor(def_.Kind);
    ItemId* slotRef_ = SlotRef(slot_);
    if (slotRef_ == nullptr) {
        source_->push_back(item);
        return false;
    }
    if (slot_ == EquipSlot::Artifact && ArtifactLocked()) {
        source_->push_back(item);
        return false;
    }
    if (!ResolveTwoHandedConflict(item, slot_)) {
        source_->push_back(item);
        return false;
    }
    if (*slotRef_ != ItemId::None) {
        if (slot_ == EquipSlot::Artifact && HasItemFlag(*slotRef_, ItemFlag::Bound)) {
            source_->push_back(item);
            return false;
        }
        if (!StoreUnequipped(*slotRef_)) {
            source_->push_back(item);
            return false;
        }
    }
    *slotRef_ = item;
    return true;
}

bool Inventory::EquipFromBackpack(ItemId item)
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
    const Inventory snapshot_ = *this;
    const ItemDef& def_ = GetItem(item);
    const bool kindOk_ =
        (slot == EquipSlot::Weapon || slot == EquipSlot::Secondary) ? def_.Kind == ItemKind::Weapon
        : slot == EquipSlot::Offhand                               ? def_.Kind == ItemKind::Offhand
        : slot == EquipSlot::Armor                                 ? def_.Kind == ItemKind::Armor
        : slot == EquipSlot::Artifact                              ? def_.Kind == ItemKind::Cursed
                                                                   : false;
    if (!kindOk_)
        return false;

    std::vector<ItemId>* source_ = nullptr;
    isize index_ = -1;
    if (!RemoveFromCarry(item, source_, index_) || source_ == nullptr)
        return false;
    source_->erase(source_->begin() + index_);

    ItemId* slotRef_ = SlotRef(slot);
    if (slotRef_ == nullptr) {
        *this = snapshot_;
        return false;
    }
    if (slot == EquipSlot::Artifact && ArtifactLocked()) {
        *this = snapshot_;
        return false;
    }
    if (!ResolveTwoHandedConflict(item, slot)) {
        *this = snapshot_;
        return false;
    }
    if (*slotRef_ != ItemId::None) {
        if (slot == EquipSlot::Artifact && HasItemFlag(*slotRef_, ItemFlag::Bound)) {
            *this = snapshot_;
            return false;
        }
        if (!StoreUnequipped(*slotRef_)) {
            *this = snapshot_;
            return false;
        }
    }
    *slotRef_ = item;
    return true;
}

bool Inventory::UnequipImpl(EquipSlot slot)
{
    ItemId* slot_ = SlotRef(slot);
    if (slot_ == nullptr || *slot_ == ItemId::None)
        return false;
    if (slot == EquipSlot::Artifact && HasItemFlag(*slot_, ItemFlag::Bound))
        return false;
    if (!StoreUnequipped(*slot_))
        return false;
    *slot_ = ItemId::None;
    if (slot == EquipSlot::Weapon && m_Secondary != ItemId::None) {
        m_Weapon = m_Secondary;
        m_Secondary = ItemId::None;
        if (IsTwoHanded(m_Weapon) && m_Offhand != ItemId::None) {
            if (!StoreUnequipped(m_Offhand))
                return false;
            m_Offhand = ItemId::None;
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
    const ItemId incoming_ = m_Secondary;
    if (IsTwoHanded(incoming_) && m_Offhand != ItemId::None) {
        if (!StoreUnequipped(m_Offhand))
            return false;
        m_Offhand = ItemId::None;
    }
    const ItemId previous_ = m_Weapon;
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
    if (m_Secondary == ItemId::None)
        return false;
    return SwapWeapons();
}

bool Inventory::TransferItem(ItemId item)
{
    if (item == ItemId::None)
        return false;
    if (m_Weapon == item)
        return Unequip(EquipSlot::Weapon);
    if (m_Secondary == item)
        return Unequip(EquipSlot::Secondary);
    if (m_Offhand == item)
        return Unequip(EquipSlot::Offhand);
    if (m_Armor == item)
        return Unequip(EquipSlot::Armor);
    if (m_Artifact == item)
        return Unequip(EquipSlot::Artifact);
    if (HasInBackpack(item) ||
        std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item) != m_OtherCarried.end()) {
        if (IsGear(item) || IsArtifact(item))
            return EquipFromBackpack(item);
        if (!m_HasBackpack)
            return false;
        auto loose_ = std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item);
        if (loose_ != m_OtherCarried.end()) {
            if (!CanAccept(item))
                return false;
            m_OtherCarried.erase(loose_);
            m_Backpack.push_back(item);
            return true;
        }
    }
    return false;
}

bool Inventory::ToggleGear(ItemId item)
{
    const ItemDef& def_ = GetItem(item);
    if (def_.Kind != ItemKind::Weapon && def_.Kind != ItemKind::Offhand &&
        def_.Kind != ItemKind::Armor && def_.Kind != ItemKind::Cursed)
        return false;
    if (def_.Kind == ItemKind::Weapon) {
        if (m_Weapon == item)
            return Unequip(EquipSlot::Weapon);
        if (m_Secondary == item)
            return Unequip(EquipSlot::Secondary);
        if (HasInBackpack(item) ||
            std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item) != m_OtherCarried.end())
            return EquipFromBackpack(item);
        return false;
    }
    const EquipSlot slot_ = SlotFor(def_.Kind);
    if (GetEquipped(slot_) == item)
        return Unequip(slot_);
    if (HasInBackpack(item) ||
        std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item) != m_OtherCarried.end())
        return EquipFromBackpack(item);
    return false;
}

ItemId Inventory::ConsumeFirst()
{
    auto takeConsumable_ = [](std::vector<ItemId>& items) -> ItemId {
        for (usize i_ = 0; i_ < items.size(); ++i_) {
            if (GetItem(items[i_]).Kind != ItemKind::Consumable)
                continue;
            const ItemId item_ = items[i_];
            items.erase(items.begin() + static_cast<isize>(i_));
            return item_;
        }
        return ItemId::None;
    };

    const ItemId fromPack_ = takeConsumable_(m_Backpack);
    if (fromPack_ != ItemId::None)
        return fromPack_;
    return takeConsumable_(m_OtherCarried);
}

u32 Inventory::Count(ItemId item) const
{
    u32 count_ = 0;
    for (ItemId held_ : m_Backpack) {
        if (held_ == item)
            ++count_;
    }
    for (ItemId held_ : m_OtherCarried) {
        if (held_ == item)
            ++count_;
    }
    return count_;
}

u32 Inventory::ItemCount() const
{
    u32 count_ = static_cast<u32>(m_Backpack.size() + m_OtherCarried.size());
    if (m_Weapon != ItemId::None)
        ++count_;
    if (m_Secondary != ItemId::None)
        ++count_;
    if (m_Offhand != ItemId::None)
        ++count_;
    if (m_Armor != ItemId::None)
        ++count_;
    if (m_Artifact != ItemId::None)
        ++count_;
    return count_;
}

bool Inventory::ContainsItem(ItemId item) const
{
    if (item == ItemId::None)
        return false;
    if (m_Weapon == item || m_Secondary == item || m_Offhand == item || m_Armor == item ||
        m_Artifact == item)
        return true;
    if (HasInBackpack(item))
        return true;
    return std::find(m_OtherCarried.begin(), m_OtherCarried.end(), item) != m_OtherCarried.end();
}

ItemId Inventory::DropItem(ItemId item)
{
    if (item == ItemId::None || HasItemFlag(item, ItemFlag::Bound))
        return ItemId::None;
    if (m_Artifact == item)
        return ItemId::None;

    auto dropFrom_ = [item](std::vector<ItemId>& items) -> bool {
        auto found_ = std::find(items.begin(), items.end(), item);
        if (found_ == items.end())
            return false;
        items.erase(found_);
        return true;
    };
    if (dropFrom_(m_Backpack) || dropFrom_(m_OtherCarried))
        return item;

    auto dropSlot_ = [item](ItemId& slot) -> ItemId {
        if (slot != item)
            return ItemId::None;
        slot = ItemId::None;
        return item;
    };
    if (m_Armor == item)
        return dropSlot_(m_Armor);
    if (m_Offhand == item)
        return dropSlot_(m_Offhand);
    if (m_Secondary == item)
        return dropSlot_(m_Secondary);
    if (m_Weapon == item) {
        const ItemId dropped_ = dropSlot_(m_Weapon);
        if (m_Secondary != ItemId::None) {
            m_Weapon = m_Secondary;
            m_Secondary = ItemId::None;
        }
        return dropped_;
    }
    return ItemId::None;
}

ItemId Inventory::DropLast()
{
    auto dropFrom_ = [](std::vector<ItemId>& items) -> ItemId {
        for (usize i_ = items.size(); i_ > 0; --i_) {
            const ItemId item_ = items[i_ - 1];
            if (HasItemFlag(item_, ItemFlag::Bound))
                continue;
            items.erase(items.begin() + static_cast<isize>(i_ - 1));
            return item_;
        }
        return ItemId::None;
    };

    const ItemId fromPack_ = dropFrom_(m_Backpack);
    if (fromPack_ != ItemId::None)
        return fromPack_;
    const ItemId fromLoose_ = dropFrom_(m_OtherCarried);
    if (fromLoose_ != ItemId::None)
        return fromLoose_;

    if (m_Artifact != ItemId::None && !HasItemFlag(m_Artifact, ItemFlag::Bound)) {
        const ItemId item_ = m_Artifact;
        m_Artifact = ItemId::None;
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
    if (m_Secondary != ItemId::None && !HasItemFlag(m_Secondary, ItemFlag::Bound)) {
        const ItemId item_ = m_Secondary;
        m_Secondary = ItemId::None;
        return item_;
    }
    if (m_Weapon != ItemId::None && !HasItemFlag(m_Weapon, ItemFlag::Bound)) {
        const ItemId item_ = m_Weapon;
        m_Weapon = ItemId::None;
        return item_;
    }
    return ItemId::None;
}

DroppedBackpack Inventory::DropBackpack()
{
    DroppedBackpack dropped_{};
    if (!m_HasBackpack)
        return dropped_;

    dropped_.Dropped = true;
    dropped_.Spec = m_BackpackSpec;
    std::vector<ItemId> kept_;
    for (ItemId item_ : m_Backpack) {
        if (HasItemFlag(item_, ItemFlag::Bound))
            kept_.push_back(item_);
        else
            dropped_.Contents.push_back(item_);
    }
    m_Backpack.clear();
    m_OtherCarried.insert(m_OtherCarried.end(), kept_.begin(), kept_.end());
    m_HasBackpack = false;
    return dropped_;
}

std::vector<ItemId> Inventory::DumpOtherCarried()
{
    std::vector<ItemId> dropped_;
    std::vector<ItemId> kept_;
    for (ItemId item_ : m_OtherCarried) {
        if (HasItemFlag(item_, ItemFlag::Bound))
            kept_.push_back(item_);
        else
            dropped_.push_back(item_);
    }
    m_OtherCarried = std::move(kept_);
    return dropped_;
}

bool Inventory::RecoverBackpack(const DroppedBackpack& pack)
{
    if (!pack.Dropped || m_HasBackpack)
        return false;
    if (pack.Contents.size() > pack.Spec.SlotLimit)
        return false;
    m_BackpackSpec = pack.Spec;
    m_Backpack = pack.Contents;
    m_HasBackpack = true;
    return true;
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
    std::vector<ItemId> kept_;
    for (ItemId item_ : pack.Contents) {
        if (AddCarried(item_))
            ++taken_;
        else
            kept_.push_back(item_);
    }
    pack.Contents = std::move(kept_);
    return taken_;
}

ItemId Inventory::StealOne(ThiefKind thief)
{
    if (!AllowsTheftBy(thief))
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
    case EquipSlot::Secondary:
        return &m_Secondary;
    case EquipSlot::Artifact:
        return &m_Artifact;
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
    if (!IsTreasure(item))
        return 0.0f;
    return BaseSaleValue(item) * inventory.TreasureSaleMul();
}

f32 ItemSaleValue(ItemId item, const Inventory& inventory)
{
    if (IsTreasure(item))
        return TreasureSaleValue(item, inventory);
    return BaseSaleValue(item);
}

} // namespace Deadweight
