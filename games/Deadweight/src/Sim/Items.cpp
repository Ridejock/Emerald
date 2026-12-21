#include "Sim/Items.h"

namespace Deadweight {

namespace {

constexpr u8 kCursed = static_cast<u8>(ItemFlag::Cursed);
constexpr u8 kCursedBound = static_cast<u8>(ItemFlag::Cursed) | static_cast<u8>(ItemFlag::Bound);

constexpr ItemDef kItems[] = {
    {ItemId::None, "NONE", ItemKind::None, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0,
     ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::Sword, "SWORD", ItemKind::Weapon, 8.0f, 4.0f, 8.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0,
     ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::Shield, "SHIELD", ItemKind::Offhand, 14.0f, 5.0f, 0.0f, 0.18f, 8.0f, 8.0f, 0.0f, 0.0f,
     0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::HeavyArmor, "HEAVY ARMOR", ItemKind::Armor, 40.0f, 6.0f, 0.0f, 0.0f, 55.0f, 50.0f, 0.0f,
     0.0f, 0, ArmorTier::Heavy, false, 0, 1.0f, 1.0f, 1.0f, 1.13f, 0.35f, 0.25f, 1.0f, 1.0f},
    {ItemId::GoldIdol, "GOLD IDOL", ItemKind::Treasure, 22.0f, 22.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::CoinSack, "COIN SACK", ItemKind::Treasure, 28.0f, 28.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::JeweledCrown, "JEWELED CROWN", ItemKind::Treasure, 24.0f, 24.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::RelicCoffer, "RELIC COFFER", ItemKind::Treasure, 30.0f, 30.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::Draught, "DRAUGHT", ItemKind::Consumable, 4.0f, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 28.0f,
     20.0f, 0, ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::Dagger, "DAGGER", ItemKind::Weapon, 3.0f, 3.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0,
     ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::Axe, "AXE", ItemKind::Weapon, 14.0f, 5.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0,
     ArmorTier::None, false, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::Warhammer, "WARHAMMER", ItemKind::Weapon, 20.0f, 6.0f, 12.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0, ArmorTier::None, true, 0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::LightArmor, "LIGHT ARMOR", ItemKind::Armor, 14.0f, 4.0f, 0.0f, 0.0f, 10.0f, 6.0f, 0.0f,
     0.0f, 0, ArmorTier::Light, false, 0, 1.0f, 1.0f, 1.0f, 1.00f, 0.00f, 0.00f, 1.0f, 1.0f},
    {ItemId::MediumArmor, "MEDIUM ARMOR", ItemKind::Armor, 26.0f, 5.0f, 0.0f, 0.0f, 25.0f, 18.0f,
     0.0f, 0.0f, 0, ArmorTier::Medium, false, 0, 1.0f, 1.0f, 1.0f, 1.05f, 0.15f, 0.10f, 1.0f, 1.0f},
    {ItemId::CursedIdol, "CURSED IDOL", ItemKind::Cursed, 20.0f, 36.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, kCursed, ArmorTier::None, false, 0, 0.70f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.25f, 1.0f},
    {ItemId::BloodCharm, "BLOOD CHARM", ItemKind::Cursed, 12.0f, 28.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, kCursed, ArmorTier::None, false, 0, 1.0f, 1.25f, 1.30f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f},
    {ItemId::GreedAmulet, "GREED AMULET", ItemKind::Cursed, 16.0f, 40.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.0f, kCursedBound, ArmorTier::None, false, 0, 0.85f, 1.10f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f,
     1.50f},
};

} // namespace

const ItemDef& GetItem(ItemId id)
{
    const usize index_ = static_cast<usize>(id);
    if (index_ >= sizeof(kItems) / sizeof(kItems[0]))
        return kItems[0];
    return kItems[index_];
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

f32 BaseSaleValue(ItemId id)
{
    return GetItem(id).GreedValue;
}

} // namespace Deadweight
