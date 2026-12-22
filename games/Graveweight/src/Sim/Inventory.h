#pragma once

// Carry + equip. The backpack spec is the seam for later pack types (materials, theft resist,
// damage protection, slot limits). Phase 0 uses one cloth sack and leaves those rules at defaults.
//
// Inventory feeds the shared weight formula:
//   We = EquippedWeight()
//   Wb = BackpackWeight()  // pack BaseWeight + contents; 0 when the pack is not worn
//   Wc = OtherCarriedWeight()
//
// Stored items are ItemInstance so craftsmanship survives every transfer. ItemId overloads
// create Standard instances and keep older flows unchanged.

#include <vector>

#include "Sim/Items.h"

namespace Graveweight {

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
    Material Metal = Material::None;
};

[[nodiscard]] bool PackAllowsTheft(const BackpackSpec& spec, ThiefKind thief);

struct DroppedBackpack {
    bool Dropped = false;
    BackpackSpec Spec{};
    std::vector<ItemInstance> Contents;
};

[[nodiscard]] BackpackSpec DefaultBackpack();
[[nodiscard]] BackpackSpec LeatherPack();
[[nodiscard]] BackpackSpec IronboundPack();
[[nodiscard]] BackpackSpec ExpeditionPack();
[[nodiscard]] BackpackSpec EnchantedPack();
[[nodiscard]] BackpackSpec PouchPack();
[[nodiscard]] BackpackSpec PackFromKind(BackpackKind kind);
[[nodiscard]] BackpackSpec EnchantPack(BackpackSpec spec);
[[nodiscard]] bool PackCanEnchant(BackpackKind kind);
[[nodiscard]] const char* BackpackKindName(BackpackKind kind);

class Inventory {
public:
    void Clear();
    void SetBackpack(BackpackSpec spec) { m_BackpackSpec = spec; }
    void WearBackpack(BackpackSpec spec);
    void LeaveWithoutBackpack();

    [[nodiscard]] const BackpackSpec& GetBackpackSpec() const { return m_BackpackSpec; }
    [[nodiscard]] bool HasBackpack() const { return m_HasBackpack; }
    [[nodiscard]] bool CanAccessBackpackContents() const { return m_HasBackpack; }
    [[nodiscard]] ItemInstance GetEquipped(EquipSlot slot) const;
    [[nodiscard]] ItemInstance GetPrimaryWeapon() const { return m_Weapon; }
    [[nodiscard]] ItemInstance GetSecondaryWeapon() const { return m_Secondary; }
    [[nodiscard]] ItemInstance GetActiveWeapon() const { return m_Weapon; }
    [[nodiscard]] ItemInstance GetArtifact() const { return m_Artifact; }
    [[nodiscard]] const std::vector<ItemInstance>& GetBackpack() const { return m_Backpack; }
    [[nodiscard]] const std::vector<ItemInstance>& GetOtherCarried() const { return m_OtherCarried; }
    [[nodiscard]] bool HasInBackpack(ItemId item) const;
    [[nodiscard]] bool HasInBackpack(ItemInstance item) const;
    [[nodiscard]] bool CanAccept(ItemId item) const;
    [[nodiscard]] bool CanAccept(ItemInstance item) const;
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
    [[nodiscard]] bool ArtifactIsBound(ItemInstance item) const;
    bool CleanseEquippedArtifact();
    [[nodiscard]] bool HasShield() const { return m_Offhand.Id == ItemId::Shield; }
    // Later theft checks consult this; Phase 0 packs have TheftResist 0.
    [[nodiscard]] bool AllowsTheft() const { return PackAllowsTheft(m_BackpackSpec, ThiefKind::Other); }
    [[nodiscard]] bool AllowsTheftBy(ThiefKind thief) const
    {
        return m_HasBackpack && PackAllowsTheft(m_BackpackSpec, thief);
    }
    [[nodiscard]] u32 ItemCount() const;
    [[nodiscard]] bool ContainsItem(ItemId item) const;
    [[nodiscard]] bool ContainsItem(ItemInstance item) const;

    bool AddToBackpack(ItemId item);
    bool AddToBackpack(ItemInstance item);
    bool AddOtherCarried(ItemId item);
    bool AddOtherCarried(ItemInstance item);
    // Pack contents when a pack is worn; otherwise loose carried weight (Wc).
    bool AddCarried(ItemId item);
    bool AddCarried(ItemInstance item);
    bool EquipFromBackpack(ItemId item);
    bool EquipFromBackpack(ItemInstance item);
    bool EquipToSlot(ItemId item, EquipSlot slot);
    bool EquipToSlot(ItemInstance item, EquipSlot slot);
    // Replaces the slot and discards whatever was there. Shed plates and boss weapons use this
    // so the previous piece does not become carried weight or a drop.
    bool OverwriteEquipped(EquipSlot slot, ItemInstance item);
    bool Unequip(EquipSlot slot);
    bool ToggleGear(ItemId item);
    bool ToggleGear(ItemInstance item);
    bool SwapWeapons();
    bool SelectWeaponSlot(bool secondary);
    bool TransferItem(ItemId item);
    bool TransferItem(ItemInstance item);
    // Removes the last backpack item, then loose carried items, then unequips armor, shield,
    // then sword. Bound items are skipped. Returns ItemId::None when nothing can be dropped.
    ItemInstance DropLast();
    ItemInstance DropItem(ItemId item);
    ItemInstance DropItem(ItemInstance item);
    // Removes a carried or equipped item for sale / smelting. Bound artifacts stay put.
    ItemInstance ExtractItem(ItemInstance item);
    // Uses the first consumable in the backpack, then loose carried items.
    ItemInstance ConsumeFirst();
    [[nodiscard]] u32 Count(ItemId item) const;
    // Desperate Escape: drops the worn pack and its unbound contents. Wb becomes 0.
    // Bound pack items stay on the creature as other carried weight. Equipped gear stays on.
    DroppedBackpack DropBackpack();
    std::vector<ItemInstance> DumpOtherCarried();
    std::vector<ItemInstance> DumpEquipped();
    // Puts a dropped pack back on. Fails if a pack is already worn.
    bool RecoverBackpack(const DroppedBackpack& pack);
    // Wears a dropped pack. If one is already worn, the old pack is returned so the caller can
    // leave it on the ground. Fails when the dropped pack is not marked Dropped.
    bool SwapBackpack(const DroppedBackpack& incoming, DroppedBackpack& outgoing);
    // Spills contents that exceed the worn pack's slot or weight capacity. Never destroys items.
    std::vector<ItemInstance> SpillOverflow();
    // Moves as many ground-pack contents as will fit into this inventory.
    u32 TakePackContents(DroppedBackpack& pack);
    // Removes one backpack item if theft is allowed. Returns None when the pack refuses.
    ItemInstance StealOne(ThiefKind thief = ThiefKind::Other);

private:
    ItemInstance* SlotRef(EquipSlot slot);
    [[nodiscard]] const ItemInstance* SlotRef(EquipSlot slot) const;
    [[nodiscard]] static EquipSlot SlotFor(ItemKind kind);
    [[nodiscard]] static f32 SumItemWeight(const std::vector<ItemInstance>& items);
    [[nodiscard]] bool HoldsWeapon(ItemId item) const;
    [[nodiscard]] bool ArtifactLocked() const;
    bool StoreUnequipped(ItemInstance item);
    bool RemoveFromCarry(ItemInstance item, std::vector<ItemInstance>*& source, isize& index);
    bool RemoveFromCarry(ItemId item, std::vector<ItemInstance>*& source, isize& index);
    bool ResolveTwoHandedConflict(ItemInstance incoming, EquipSlot slot);
    bool EquipFromBackpackImpl(ItemInstance item);
    bool UnequipImpl(EquipSlot slot);
    bool SwapWeaponsImpl();
    [[nodiscard]] static ItemInstance Normalize(ItemInstance item);

    BackpackSpec m_BackpackSpec = DefaultBackpack();
    bool m_HasBackpack = true;
    ItemInstance m_Weapon{};
    ItemInstance m_Secondary{};
    ItemInstance m_Offhand{};
    ItemInstance m_Armor{};
    ItemInstance m_Artifact{};
    std::vector<ItemInstance> m_Backpack;
    std::vector<ItemInstance> m_OtherCarried;
};

[[nodiscard]] f32 TreasureSaleValue(ItemId item, const Inventory& inventory);
[[nodiscard]] f32 TreasureSaleValue(ItemInstance item, const Inventory& inventory);
[[nodiscard]] f32 ItemSaleValue(ItemId item, const Inventory& inventory);
[[nodiscard]] f32 ItemSaleValue(ItemInstance item, const Inventory& inventory);

} // namespace Graveweight
