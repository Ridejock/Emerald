#include "Sim/Items.h"

#include <algorithm>

namespace Graveweight {

namespace {

constexpr u8 kCursed = static_cast<u8>(ItemFlag::Cursed);
constexpr u8 kCursedBound = static_cast<u8>(ItemFlag::Cursed) | static_cast<u8>(ItemFlag::Bound);

constexpr ItemDef kItems[] = {
    {ItemId::None, "NONE", ItemKind::None, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0,
     ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, Material::None},
    {ItemId::Sword, "SWORD", ItemKind::Weapon, 8.0f, 4.0f, 8.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0,
     ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, Material::Steel},
    {ItemId::Shield, "SHIELD", ItemKind::Offhand, 14.0f, 5.0f, 0.0f, 0.18f, 8.0f, 8.0f, 0.0f, 0.0f,
     0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, Material::Steel},
    {ItemId::HeavyArmor, "HEAVY ARMOR", ItemKind::Armor, 40.0f, 6.0f, 0.0f, 0.0f, 55.0f, 50.0f, 0.0f,
     0.0f, 0, ArmorTier::Heavy, false, 0, 1.0f, 1.0f, 1.0f, 1.13f, 0.35f, 0.25f, 1.0f, 1.0f,
     Material::Steel},
    {ItemId::GoldIdol, "GOLD IDOL", ItemKind::Treasure, 30.0f, 120.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::None},
    {ItemId::CoinSack, "COIN SACK", ItemKind::Treasure, 12.0f, 60.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::None},
    {ItemId::JeweledCrown, "JEWELED CROWN", ItemKind::Treasure, 15.0f, 90.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::None},
    {ItemId::RelicCoffer, "RELIC COFFER", ItemKind::Treasure, 35.0f, 175.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::None},
    {ItemId::Draught, "DRAUGHT", ItemKind::Consumable, 4.0f, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 28.0f,
     20.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::None},
    {ItemId::Dagger, "DAGGER", ItemKind::Weapon, 3.0f, 3.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0,
     ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, Material::Iron},
    {ItemId::Axe, "AXE", ItemKind::Weapon, 14.0f, 5.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0,
     ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, Material::Iron},
    {ItemId::Warhammer, "WARHAMMER", ItemKind::Weapon, 20.0f, 6.0f, 12.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0, ArmorTier::None, true, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::Iron},
    {ItemId::LightArmor, "LIGHT ARMOR", ItemKind::Armor, 14.0f, 4.0f, 0.0f, 0.0f, 10.0f, 6.0f, 0.0f,
     0.0f, 0, ArmorTier::Light, false, 0, 1.0f, 1.0f, 1.0f, 1.00f, 0.00f, 0.00f, 1.0f, 1.0f,
     Material::Iron},
    {ItemId::MediumArmor, "MEDIUM ARMOR", ItemKind::Armor, 26.0f, 5.0f, 0.0f, 0.0f, 25.0f, 18.0f,
     0.0f, 0.0f, 0, ArmorTier::Medium, false, 0, 1.0f, 1.0f, 1.0f, 1.05f, 0.15f, 0.10f, 1.0f, 1.0f,
     Material::Iron},
    {ItemId::CursedIdol, "CURSED IDOL", ItemKind::Cursed, 20.0f, 36.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, kCursed, ArmorTier::None, false, 0, 0.70f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.25f, 1.0f,
     Material::None},
    {ItemId::BloodCharm, "BLOOD CHARM", ItemKind::Cursed, 12.0f, 28.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, kCursed, ArmorTier::None, false, 0, 1.0f, 1.25f, 1.30f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::None},
    {ItemId::GreedAmulet, "GREED AMULET", ItemKind::Cursed, 16.0f, 40.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.0f, kCursedBound, ArmorTier::None, false, 0, 0.85f, 1.10f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f,
     1.50f, Material::PreciousMetal},
    {ItemId::SmallGem, "SMALL GEM", ItemKind::Treasure, 2.0f, 24.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::None},
    {ItemId::TombRing, "TOMB RING", ItemKind::Treasure, 3.0f, 30.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::None},
    {ItemId::GildedSignet, "GILDED SIGNET", ItemKind::Treasure, 5.0f, 40.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::None},
    {ItemId::GoldenGoblet, "GOLDEN GOBLET", ItemKind::Treasure, 8.0f, 48.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
     Material::None},
    {ItemId::WardenReliquary, "WARDEN'S RELIQUARY", ItemKind::Treasure, 35.0f, 250.0f, 0.0f, 0.0f,
     0.0f, 0.0f, 0.0f, 0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f,
     1.0f, Material::None},
};

// Provisional playtest table. Keep every craftsmanship multiplier in this one place.
constexpr CraftsmanshipMods kCraftsmanship[] = {
    {0.85f, 1.00f}, // Worn
    {1.00f, 1.00f}, // Standard
    {1.15f, 1.05f}, // Fine
    {1.30f, 1.15f}, // Masterwork
};

} // namespace

const ItemDef& GetItem(ItemId id)
{
    const usize index_ = static_cast<usize>(id);
    if (index_ >= sizeof(kItems) / sizeof(kItems[0]))
        return kItems[0];
    return kItems[index_];
}

const ItemDef& GetItem(ItemInstance item)
{
    return GetItem(item.Id);
}

bool IsTreasure(ItemId id)
{
    return GetItem(id).Kind == ItemKind::Treasure;
}

bool IsGear(ItemId id)
{
    const ItemKind kind_ = GetItem(id).Kind;
    return kind_ == ItemKind::Weapon || kind_ == ItemKind::Offhand || kind_ == ItemKind::Armor ||
           kind_ == ItemKind::Cursed;
}

bool IsWeapon(ItemId id)
{
    return GetItem(id).Kind == ItemKind::Weapon;
}

bool IsArmor(ItemId id)
{
    return GetItem(id).Kind == ItemKind::Armor;
}

bool IsCursed(ItemId id)
{
    return HasItemFlag(id, ItemFlag::Cursed) || GetItem(id).Kind == ItemKind::Cursed;
}

bool IsArtifact(ItemId id)
{
    return GetItem(id).Kind == ItemKind::Cursed;
}

bool IsTwoHanded(ItemId id)
{
    return GetItem(id).TwoHanded;
}

bool HasItemFlag(ItemId id, ItemFlag flag)
{
    return (GetItem(id).Flags & static_cast<u8>(flag)) != 0;
}

bool UsesCraftsmanship(ItemId id)
{
    const ItemKind kind_ = GetItem(id).Kind;
    return kind_ == ItemKind::Weapon || kind_ == ItemKind::Offhand || kind_ == ItemKind::Armor;
}

ArmorTier ArmorTierOf(ItemId id)
{
    return GetItem(id).Tier;
}

const char* ArmorTierName(ArmorTier tier)
{
    switch (tier) {
    case ArmorTier::Light:
        return "LIGHT";
    case ArmorTier::Medium:
        return "MEDIUM";
    case ArmorTier::Heavy:
        return "HEAVY";
    case ArmorTier::None:
        return "NONE";
    }
    return "NONE";
}

const char* CraftsmanshipName(Craftsmanship quality)
{
    switch (quality) {
    case Craftsmanship::Worn:
        return "WORN";
    case Craftsmanship::Standard:
        return "STANDARD";
    case Craftsmanship::Fine:
        return "FINE";
    case Craftsmanship::Masterwork:
        return "MASTERWORK";
    }
    return "STANDARD";
}

CraftsmanshipMods GetCraftsmanshipMods(Craftsmanship quality)
{
    const usize index_ = static_cast<usize>(quality);
    if (index_ >= sizeof(kCraftsmanship) / sizeof(kCraftsmanship[0]))
        return kCraftsmanship[static_cast<usize>(Craftsmanship::Standard)];
    return kCraftsmanship[index_];
}

Craftsmanship ClampCraftsmanship(ItemId id, Craftsmanship quality)
{
    if (!UsesCraftsmanship(id))
        return Craftsmanship::Standard;
    return quality;
}

f32 InstanceWeight(ItemInstance item)
{
    const ItemDef& def_ = GetItem(item);
    if (!UsesCraftsmanship(item.Id))
        return def_.Weight;
    return def_.Weight * GetCraftsmanshipMods(item.Quality).WeightMul;
}

f32 InstanceDamageBonus(ItemInstance item)
{
    const ItemDef& def_ = GetItem(item);
    if (def_.Kind != ItemKind::Weapon)
        return def_.DamageBonus;
    return def_.DamageBonus * GetCraftsmanshipMods(ClampCraftsmanship(item.Id, item.Quality)).PrimaryStatMul;
}

f32 InstanceArmor(ItemInstance item)
{
    const ItemDef& def_ = GetItem(item);
    if (def_.Kind != ItemKind::Armor)
        return def_.Armor;
    return def_.Armor * GetCraftsmanshipMods(ClampCraftsmanship(item.Id, item.Quality)).PrimaryStatMul;
}

f32 InstanceBlockBonus(ItemInstance item)
{
    const ItemDef& def_ = GetItem(item);
    if (def_.Kind != ItemKind::Offhand)
        return def_.BlockBonus;
    const f32 crafted_ =
        def_.BlockBonus * GetCraftsmanshipMods(ClampCraftsmanship(item.Id, item.Quality)).PrimaryStatMul;
    return std::clamp(crafted_, 0.0f, kMaxCraftedBlockBonus);
}

f32 InstanceSaleValue(ItemInstance item)
{
    return GetItem(item).GreedValue;
}

f32 WeightToValueRatio(ItemInstance item)
{
    const f32 weight_ = InstanceWeight(item);
    if (weight_ <= 0.0f)
        return 0.0f;
    return InstanceSaleValue(item) / weight_;
}

f32 BaseSaleValue(ItemId id)
{
    return GetItem(id).GreedValue;
}

const char* ArtifactBenefitText(ItemId id)
{
    switch (id) {
    case ItemId::CursedIdol:
        return "+25% CARRY CAPACITY";
    case ItemId::BloodCharm:
        return "+30% DAMAGE";
    case ItemId::GreedAmulet:
        return "+50% TREASURE SALE";
    default:
        return "";
    }
}

const char* ArtifactDrawbackText(ItemId id)
{
    switch (id) {
    case ItemId::CursedIdol:
        return "-30% STAMINA REGEN";
    case ItemId::BloodCharm:
        return "+25% ATTACK STAMINA COST";
    case ItemId::GreedAmulet:
        return "-15% STAMINA REGEN  +10% STAMINA COST";
    default:
        return "";
    }
}

const char* MaterialName(Material material)
{
    switch (material) {
    case Material::Iron:
        return "IRON";
    case Material::Steel:
        return "STEEL";
    case Material::PreciousMetal:
        return "PRECIOUS";
    case Material::None:
        return "NONE";
    }
    return "NONE";
}

bool InstanceIsBound(ItemInstance item)
{
    return HasItemFlag(item.Id, ItemFlag::Bound) && !item.Unbound;
}

bool IsSmeltable(ItemId id)
{
    return GetItem(id).Metal != Material::None;
}

} // namespace Graveweight
