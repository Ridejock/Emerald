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
    Draught,
    Dagger,
    Axe,
    Warhammer,
    LightArmor,
    MediumArmor,
    CursedIdol,
    BloodCharm,
    GreedAmulet
};

enum class ItemKind : u8 { None, Weapon, Offhand, Armor, Treasure, Consumable, Cursed };

enum class ArmorTier : u8 { None, Light, Medium, Heavy };

// Flags are the seam for later cursed / quest / protected loot.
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
    ArmorTier Tier = ArmorTier::None;
    bool TwoHanded = false;
    u8 Pad = 0;
    f32 StaminaRegenMul = 1.0f;
    f32 StaminaCostMul = 1.0f;
    f32 DamageMul = 1.0f;
    f32 AttackTimingMul = 1.0f;
    f32 KnockbackResist = 0.0f;
    f32 BlockChipResist = 0.0f;
    f32 CarryCapacityMul = 1.0f;
    f32 TreasureSaleMul = 1.0f;
};

[[nodiscard]] const ItemDef& GetItem(ItemId id);
[[nodiscard]] bool IsTreasure(ItemId id);
[[nodiscard]] bool IsGear(ItemId id);
[[nodiscard]] bool IsWeapon(ItemId id);
[[nodiscard]] bool IsArmor(ItemId id);
[[nodiscard]] bool IsCursed(ItemId id);
[[nodiscard]] bool IsArtifact(ItemId id);
[[nodiscard]] bool IsTwoHanded(ItemId id);
[[nodiscard]] bool HasItemFlag(ItemId id, ItemFlag flag);
[[nodiscard]] ArmorTier ArmorTierOf(ItemId id);
[[nodiscard]] const char* ArmorTierName(ArmorTier tier);
[[nodiscard]] f32 BaseSaleValue(ItemId id);

// Chest contents: enough treasure to push a geared or ungeared player into Overloaded.
inline constexpr ItemId kChestLoot[] = {ItemId::GoldIdol, ItemId::CoinSack, ItemId::JeweledCrown,
                                        ItemId::RelicCoffer};

} // namespace Deadweight
