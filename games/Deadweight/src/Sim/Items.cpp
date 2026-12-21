#include "Sim/Items.h"

namespace Deadweight {

namespace {

constexpr ItemDef kItems[] = {
    {ItemId::None, "NONE", ItemKind::None, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0},
    {ItemId::Sword, "SWORD", ItemKind::Weapon, 10.0f, 4.0f, 8.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0},
    {ItemId::Shield, "SHIELD", ItemKind::Offhand, 14.0f, 5.0f, 0.0f, 0.18f, 0.04f, 8.0f, 0.0f, 0.0f,
     0},
    {ItemId::HeavyArmor, "HEAVY ARMOR", ItemKind::Armor, 52.0f, 6.0f, 0.0f, 0.0f, 0.28f, 22.0f, 0.0f,
     0.0f, 0},
    {ItemId::GoldIdol, "GOLD IDOL", ItemKind::Treasure, 22.0f, 22.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0},
    {ItemId::CoinSack, "COIN SACK", ItemKind::Treasure, 28.0f, 28.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0},
    {ItemId::JeweledCrown, "JEWELED CROWN", ItemKind::Treasure, 24.0f, 24.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.0f, 0},
    {ItemId::RelicCoffer, "RELIC COFFER", ItemKind::Treasure, 30.0f, 30.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.0f, 0.0f, 0},
    {ItemId::Draught, "DRAUGHT", ItemKind::Consumable, 4.0f, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 28.0f,
     20.0f, 0},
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
    return kind_ == ItemKind::Weapon || kind_ == ItemKind::Offhand || kind_ == ItemKind::Armor;
}

bool HasItemFlag(ItemId id, ItemFlag flag)
{
    return (GetItem(id).Flags & static_cast<u8>(flag)) != 0;
}

} // namespace Deadweight
