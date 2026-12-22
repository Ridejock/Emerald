#pragma once

// Item catalog. Phase 0 uses a handful of ids; later artifacts (cursed, quest, boss drops) add
// rows here without changing movement, combat, or entity code.
//
// Craftsmanship is a per-instance property of equipment. Standard is the default so existing
// ItemId-based flows stay clean. Cursed artifacts stay outside the quality table.

#include <Emerald/Core/Defines.h>

namespace Graveweight {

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
    GreedAmulet,
    SmallGem,
    TombRing,
    GildedSignet,
    GoldenGoblet,
    WardenReliquary
};

enum class ItemKind : u8 { None, Weapon, Offhand, Armor, Treasure, Consumable, Cursed };

enum class ArmorTier : u8 { None, Light, Medium, Heavy };

enum class Craftsmanship : u8 { Worn = 0, Standard, Fine, Masterwork };

enum class Material : u8 { None = 0, Iron, Steel, PreciousMetal };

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
    f32 GreedValue = 0.0f; // gold value / thief temptation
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
    Material Metal = Material::None;
};

// Per-instance loot. ItemId conversions keep Standard as the default for older flows.
struct ItemInstance {
    ItemId Id = ItemId::None;
    Craftsmanship Quality = Craftsmanship::Standard;
    bool Unbound = false; // Smelter cleanse; re-equipping restores the binding

    ItemInstance() = default;
    ItemInstance(ItemId id) : Id(id) {}
    ItemInstance(ItemId id, Craftsmanship quality) : Id(id), Quality(quality) {}

    [[nodiscard]] bool Empty() const { return Id == ItemId::None; }
    operator ItemId() const { return Id; }
};

inline bool operator==(ItemInstance a, ItemInstance b)
{
    return a.Id == b.Id && a.Quality == b.Quality;
}
inline bool operator!=(ItemInstance a, ItemInstance b)
{
    return !(a == b);
}
inline bool operator==(ItemInstance a, ItemId b)
{
    return a.Id == b;
}
inline bool operator==(ItemId a, ItemInstance b)
{
    return a == b.Id;
}
inline bool operator!=(ItemInstance a, ItemId b)
{
    return a.Id != b;
}
inline bool operator!=(ItemId a, ItemInstance b)
{
    return a != b.Id;
}

struct CraftsmanshipMods {
    f32 PrimaryStatMul = 1.0f;
    f32 WeightMul = 1.0f;
};

inline constexpr f32 kMaxCraftedBlockBonus = 0.40f;

[[nodiscard]] const ItemDef& GetItem(ItemId id);
[[nodiscard]] const ItemDef& GetItem(ItemInstance item);
[[nodiscard]] bool IsTreasure(ItemId id);
[[nodiscard]] bool IsGear(ItemId id);
[[nodiscard]] bool IsWeapon(ItemId id);
[[nodiscard]] bool IsArmor(ItemId id);
[[nodiscard]] bool IsCursed(ItemId id);
[[nodiscard]] bool IsArtifact(ItemId id);
[[nodiscard]] bool IsTwoHanded(ItemId id);
[[nodiscard]] bool HasItemFlag(ItemId id, ItemFlag flag);
[[nodiscard]] bool UsesCraftsmanship(ItemId id);
[[nodiscard]] ArmorTier ArmorTierOf(ItemId id);
[[nodiscard]] const char* ArmorTierName(ArmorTier tier);
[[nodiscard]] const char* CraftsmanshipName(Craftsmanship quality);
[[nodiscard]] CraftsmanshipMods GetCraftsmanshipMods(Craftsmanship quality);
[[nodiscard]] Craftsmanship ClampCraftsmanship(ItemId id, Craftsmanship quality);
[[nodiscard]] f32 InstanceWeight(ItemInstance item);
[[nodiscard]] f32 InstanceDamageBonus(ItemInstance item);
[[nodiscard]] f32 InstanceArmor(ItemInstance item);
[[nodiscard]] f32 InstanceBlockBonus(ItemInstance item);
[[nodiscard]] f32 InstanceSaleValue(ItemInstance item);
[[nodiscard]] f32 WeightToValueRatio(ItemInstance item);
[[nodiscard]] f32 BaseSaleValue(ItemId id);
[[nodiscard]] const char* ArtifactBenefitText(ItemId id);
[[nodiscard]] const char* ArtifactDrawbackText(ItemId id);
[[nodiscard]] const char* MaterialName(Material material);
[[nodiscard]] bool InstanceIsBound(ItemInstance item);
[[nodiscard]] bool IsSmeltable(ItemId id);

// Sandbox chest / Overloaded scenario: bulky payouts that still force a carry debate.
inline constexpr ItemId kChestLoot[] = {ItemId::GoldIdol, ItemId::CoinSack, ItemId::JeweledCrown,
                                        ItemId::RelicCoffer};

} // namespace Graveweight
