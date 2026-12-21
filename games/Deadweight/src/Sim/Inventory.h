#pragma once

// Carry + equip. The backpack spec is the seam for later pack types (materials, theft resist,
// damage protection, slot limits). Phase 0 uses one cloth sack and leaves those rules at defaults.

#include <vector>

#include "Sim/Items.h"

namespace Deadweight {

enum class EquipSlot : u8 { Weapon, Offhand, Armor };

enum class BackpackKind : u8 { ClothSack };

struct BackpackSpec {
    BackpackKind Kind = BackpackKind::ClothSack;
    const char* Name = "CLOTH SACK";
    f32 TheftResist = 0.0f;       // 0 = contents can be stolen; 1 = immune. Phase 0 unused.
    f32 DamageProtection = 0.0f;  // later: fraction of pack contents that survive a hit
    f32 ContentsWeightMul = 1.0f; // later: material changes how heavy the contents feel
    u32 SlotLimit = 16;
};

[[nodiscard]] BackpackSpec DefaultBackpack();

class Inventory {
public:
    void Clear();
    void SetBackpack(BackpackSpec spec) { m_BackpackSpec = spec; }

    [[nodiscard]] const BackpackSpec& GetBackpackSpec() const { return m_BackpackSpec; }
    [[nodiscard]] ItemId GetEquipped(EquipSlot slot) const;
    [[nodiscard]] const std::vector<ItemId>& GetBackpack() const { return m_Backpack; }
    [[nodiscard]] bool HasInBackpack(ItemId item) const;
    [[nodiscard]] bool CanAccept(ItemId item) const;
    [[nodiscard]] f32 TotalWeight() const;
    [[nodiscard]] f32 EquippedWeight() const;
    [[nodiscard]] f32 BackpackWeight() const;
    [[nodiscard]] f32 ArmorRating() const;
    [[nodiscard]] f32 BlockBonus() const;
    [[nodiscard]] f32 DamageBonus() const;
    [[nodiscard]] f32 PoiseBonus() const;
    [[nodiscard]] bool HasShield() const { return m_Offhand == ItemId::Shield; }
    // Later theft checks consult this; Phase 0 packs have TheftResist 0.
    [[nodiscard]] bool AllowsTheft() const { return m_BackpackSpec.TheftResist < 1.0f; }

    bool AddToBackpack(ItemId item);
    bool EquipFromBackpack(ItemId item);
    bool Unequip(EquipSlot slot);
    bool ToggleGear(ItemId item);
    // Removes the last backpack item, or if the pack is empty, unequips armor, then shield, then
    // sword. Bound items are skipped. Returns ItemId::None when nothing can be dropped.
    ItemId DropLast();
    // Uses the first consumable in the backpack. Returns None when none remain.
    ItemId ConsumeFirst();
    [[nodiscard]] u32 Count(ItemId item) const;
    // Drops every unbound backpack item (Desperate Escape). Equipped gear stays on.
    std::vector<ItemId> DropBackpack();
    // Removes one backpack item if theft is allowed. Returns None when the pack refuses.
    ItemId StealOne();

private:
    ItemId* SlotRef(EquipSlot slot);
    [[nodiscard]] const ItemId* SlotRef(EquipSlot slot) const;
    [[nodiscard]] static EquipSlot SlotFor(ItemKind kind);

    BackpackSpec m_BackpackSpec = DefaultBackpack();
    ItemId m_Weapon = ItemId::None;
    ItemId m_Offhand = ItemId::None;
    ItemId m_Armor = ItemId::None;
    std::vector<ItemId> m_Backpack;
};

} // namespace Deadweight
