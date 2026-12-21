#pragma once

// Item catalog. Phase 0 uses a handful of ids; later artifacts (cursed, quest, boss drops) add
// rows here without changing movement, combat, or entity code.

#include <Emerald/Core/Defines.h>

namespace Deadweight {

enum class ItemId : u8 {
    None = 0,
    Sword,
    Shield,
    HeavyArmor,
    GoldIdol,
    CoinSack,
    JeweledCrown,
    RelicCoffer,
    Draught
};

enum class ItemKind : u8 { None, Weapon, Offhand, Armor, Treasure, Consumable };

// Flags are the seam for later cursed / quest / protected loot. Phase 0 leaves them clear.
enum class ItemFlag : u8 {
    None = 0,
    Cursed = 1 << 0,
    Bound = 1 << 1, // cannot be dropped or stolen
};

struct ItemDef {
    ItemId Id = ItemId::None;
    const char* Name = "";
    ItemKind Kind = ItemKind::None;
    f32 Weight = 0.0f;
    f32 GreedValue = 0.0f; // how tempting this is to a thief; Phase 0 uses weight
    f32 DamageBonus = 0.0f;
    f32 BlockBonus = 0.0f;
    f32 Armor = 0.0f; // defense rating; mitigation is defense / (defense + K)
    f32 PoiseBonus = 0.0f;
    f32 Heal = 0.0f;
    f32 StaminaRestore = 0.0f;
    u8 Flags = 0;
};

[[nodiscard]] const ItemDef& GetItem(ItemId id);
[[nodiscard]] bool IsTreasure(ItemId id);
[[nodiscard]] bool IsGear(ItemId id);
[[nodiscard]] bool HasItemFlag(ItemId id, ItemFlag flag);

// Chest contents: enough treasure to push a geared or ungeared player into Overloaded.
inline constexpr ItemId kChestLoot[] = {ItemId::GoldIdol, ItemId::CoinSack, ItemId::JeweledCrown,
                                        ItemId::RelicCoffer};

} // namespace Deadweight
