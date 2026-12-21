#pragma once

// Carry + equip. The backpack spec is the seam for later pack types (materials, theft resist,
// damage protection, slot limits). Phase 0 uses one cloth sack and leaves those rules at defaults.
//
// Inventory feeds the shared weight formula:
//   We = EquippedWeight()
//   Wb = BackpackWeight()  // pack BaseWeight + contents; 0 when the pack is not worn
//   Wc = OtherCarriedWeight()

#include <vector>

#include "Sim/Items.h"

namespace Deadweight {

enum class EquipSlot : u8 { Weapon, Offhand, Armor, Secondary, Artifact };

enum class BackpackKind : u8 { Leather, Ironbound, Expedition, Enchanted, Pouch };
enum class ThiefKind : u8 { Rat, Goblin, Other };

struct BackpackSpec {
    BackpackKind Kind = BackpackKind::Leather;
    const char* Name = "LEATHER PACK";
    f32 Capacity = 30.0f;                  // pack carry capacity
    f32 BaseWeight = 4.0f;                 // empty pack weight
    f32 TheftResist = 0.0f;                // 0 = contents can be stolen; 1 = immune
    f32 DamageProtection = 0.0f;           // later: fraction of pack contents that survive a hit
    f32 m_ContentsWeightMultiplier = 1.0f; // Enchanted packs make contents weigh less
    bool m_RatProof = false;               // Ironbound: rats cannot steal through the pack
    bool m_Enchanted = false;              // Pack Enchantment upgrade on Expedition / Ironbound
    u8 Pad = 0;
    u32 SlotLimit = 30;
};

[[nodiscard]] bool PackAllowsTheft(const BackpackSpec& spec, ThiefKind thief);

struct DroppedBackpack {
    bool Dropped = false;
    BackpackSpec Spec{};
    std::vector<ItemId> Contents;
};

[[nodiscard]] BackpackSpec DefaultBackpack();
[[nodiscard]] BackpackSpec LeatherPack();
[[nodiscard]] BackpackSpec IronboundPack();
[[nodiscard]] BackpackSpec ExpeditionPack();
[[nodiscard]] BackpackSpec EnchantedPack();
[[nodiscard]] BackpackSpec PouchPack();
[[nodiscard]] BackpackSpec EnchantPack(BackpackSpec spec);
[[nodiscard]] bool PackCanEnchant(BackpackKind kind);

class Inventory {
public:
    void Clear();
    void SetBackpack(BackpackSpec spec) { m_BackpackSpec = spec; }
    void WearBackpack(BackpackSpec spec);
    void LeaveWithoutBackpack();

    [[nodiscard]] const BackpackSpec& GetBackpackSpec() const { return m_BackpackSpec; }
    [[nodiscard]] bool HasBackpack() const { return m_HasBackpack; }
    [[nodiscard]] bool CanAccessBackpackContents() const { return m_HasBackpack; }
    [[nodiscard]] ItemId GetEquipped(EquipSlot slot) const;
    [[nodiscard]] ItemId GetPrimaryWeapon() const { return m_Weapon; }
    [[nodiscard]] ItemId GetSecondaryWeapon() const { return m_Secondary; }
    [[nodiscard]] ItemId GetActiveWeapon() const { return m_Weapon; }
    [[nodiscard]] ItemId GetArtifact() const { return m_Artifact; }
    [[nodiscard]] const std::vector<ItemId>& GetBackpack() const { return m_Backpack; }
    [[nodiscard]] const std::vector<ItemId>& GetOtherCarried() const { return m_OtherCarried; }
    [[nodiscard]] bool HasInBackpack(ItemId item) const;
    [[nodiscard]] bool CanAccept(ItemId item) const;
    [[nodiscard]] f32 TotalWeight() const;
    [[nodiscard]] f32 EquippedWeight() const;
    [[nodiscard]] f32 ArmorWeight() const;
    [[nodiscard]] f32 BackpackContentsWeight() const;
    [[nodiscard]] f32 BackpackWeight() const;
    [[nodiscard]] f32 OtherCarriedWeight() const;
    [[nodiscard]] f32 ArmorRating() const;
    [[nodiscard]] f32 BlockBonus() const;
    [[nodiscard]] f32 DamageBonus() const;
    [[nodiscard]] f32 PoiseBonus() const;
    [[nodiscard]] ArmorTier GetArmorTier() const;
    [[nodiscard]] f32 ArmorAttackTimingMul() const;
    [[nodiscard]] f32 ArmorKnockbackResist() const;
    [[nodiscard]] f32 ArmorBlockChipResist() const;
    [[nodiscard]] f32 CursedStaminaRegenMul() const;
    [[nodiscard]] f32 CursedStaminaCostMul() const;
    [[nodiscard]] f32 CursedDamageMul() const;
    [[nodiscard]] f32 CarryCapacityMul() const;
    [[nodiscard]] f32 TreasureSaleMul() const;
    [[nodiscard]] f32 StaminaActionCostMul() const;
    [[nodiscard]] bool HasCursedArtifact() const;
    [[nodiscard]] bool HasBoundArtifactEquipped() const;
    [[nodiscard]] bool HasShield() const { return m_Offhand == ItemId::Shield; }
    // Later theft checks consult this; Phase 0 packs have TheftResist 0.
    [[nodiscard]] bool AllowsTheft() const { return PackAllowsTheft(m_BackpackSpec, ThiefKind::Other); }
    [[nodiscard]] bool AllowsTheftBy(ThiefKind thief) const
    {
        return m_HasBackpack && PackAllowsTheft(m_BackpackSpec, thief);
    }
    [[nodiscard]] u32 ItemCount() const;
    [[nodiscard]] bool ContainsItem(ItemId item) const;

    bool AddToBackpack(ItemId item);
    bool AddOtherCarried(ItemId item);
    // Pack contents when a pack is worn; otherwise loose carried weight (Wc).
    bool AddCarried(ItemId item);
    bool EquipFromBackpack(ItemId item);
    bool EquipToSlot(ItemId item, EquipSlot slot);
    bool Unequip(EquipSlot slot);
    bool ToggleGear(ItemId item);
    bool SwapWeapons();
    bool SelectWeaponSlot(bool secondary);
    bool TransferItem(ItemId item);
    // Removes the last backpack item, then loose carried items, then unequips armor, shield,
    // then sword. Bound items are skipped. Returns ItemId::None when nothing can be dropped.
    ItemId DropLast();
    ItemId DropItem(ItemId item);
    // Uses the first consumable in the backpack, then loose carried items.
    ItemId ConsumeFirst();
    [[nodiscard]] u32 Count(ItemId item) const;
    // Desperate Escape: drops the worn pack and its unbound contents. Wb becomes 0.
    // Bound pack items stay on the creature as other carried weight. Equipped gear stays on.
    DroppedBackpack DropBackpack();
    std::vector<ItemId> DumpOtherCarried();
    // Puts a dropped pack back on. Fails if a pack is already worn.
    bool RecoverBackpack(const DroppedBackpack& pack);
    // Wears a dropped pack. If one is already worn, the old pack is returned so the caller can
    // leave it on the ground. Fails when the dropped pack is not marked Dropped.
    bool SwapBackpack(const DroppedBackpack& incoming, DroppedBackpack& outgoing);
    // Moves as many ground-pack contents as will fit into this inventory.
    u32 TakePackContents(DroppedBackpack& pack);
    // Removes one backpack item if theft is allowed. Returns None when the pack refuses.
    ItemId StealOne(ThiefKind thief = ThiefKind::Other);

private:
    ItemId* SlotRef(EquipSlot slot);
    [[nodiscard]] const ItemId* SlotRef(EquipSlot slot) const;
    [[nodiscard]] static EquipSlot SlotFor(ItemKind kind);
    [[nodiscard]] static f32 SumItemWeight(const std::vector<ItemId>& items);
    [[nodiscard]] bool HoldsWeapon(ItemId item) const;
    [[nodiscard]] bool ArtifactLocked() const;
    bool StoreUnequipped(ItemId item);
    bool RemoveFromCarry(ItemId item, std::vector<ItemId>*& source, isize& index);
    bool ResolveTwoHandedConflict(ItemId incoming, EquipSlot slot);
    bool EquipFromBackpackImpl(ItemId item);
    bool UnequipImpl(EquipSlot slot);
    bool SwapWeaponsImpl();

    BackpackSpec m_BackpackSpec = DefaultBackpack();
    bool m_HasBackpack = true;
    ItemId m_Weapon = ItemId::None;
    ItemId m_Secondary = ItemId::None;
    ItemId m_Offhand = ItemId::None;
    ItemId m_Armor = ItemId::None;
    ItemId m_Artifact = ItemId::None;
    std::vector<ItemId> m_Backpack;
    std::vector<ItemId> m_OtherCarried;
};

[[nodiscard]] f32 TreasureSaleValue(ItemId item, const Inventory& inventory);
[[nodiscard]] f32 ItemSaleValue(ItemId item, const Inventory& inventory);

} // namespace Deadweight
