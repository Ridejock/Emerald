#include "Sim/Merchant.h"

namespace Graveweight {

namespace {

ItemId PickMerchantWeapon(Rng& rng)
{
    const ItemId ids_[] = {ItemId::Dagger, ItemId::Sword, ItemId::Axe, ItemId::Warhammer};
    return ids_[static_cast<usize>(rng.NextI32(0, 3))];
}

ItemId PickMerchantArmor(Rng& rng)
{
    const ItemId ids_[] = {ItemId::LightArmor, ItemId::MediumArmor, ItemId::HeavyArmor};
    return ids_[static_cast<usize>(rng.NextI32(0, 2))];
}

BackpackKind PickMerchantPack(Rng& rng)
{
    const BackpackKind kinds_[] = {BackpackKind::Pouch, BackpackKind::Leather, BackpackKind::Expedition,
                                   BackpackKind::Ironbound, BackpackKind::Enchanted};
    return kinds_[static_cast<usize>(rng.NextI32(0, 4))];
}

MerchantOffer MakeGearOffer(MerchantOfferKind kind, ItemInstance item)
{
    MerchantOffer offer_{};
    offer_.Kind = kind;
    offer_.Item = item;
    offer_.Price = MerchantPurchasePrice(item);
    offer_.Available = true;
    offer_.Buyback = false;
    return offer_;
}

} // namespace

Craftsmanship RollMerchantCraftsmanship(Rng& rng)
{
    return RollCraftsmanship(rng, kMerchantWornWeight, kMerchantStandardWeight, kMerchantFineWeight,
                             kMerchantMasterworkWeight);
}

void MerchantStock::Clear()
{
    m_Generated.clear();
    m_Buyback.clear();
    m_Seed = 0;
}

void MerchantStock::Generate(u64 floorSeed)
{
    Clear();
    m_Seed = floorSeed;
    Rng rng_(MixSeed(floorSeed, kMerchantStockSalt));

    ItemInstance weapons_[2] = {
        MakeGear(PickMerchantWeapon(rng_), RollMerchantCraftsmanship(rng_)),
        MakeGear(PickMerchantWeapon(rng_), RollMerchantCraftsmanship(rng_)),
    };
    if (weapons_[0].Quality == Craftsmanship::Worn && weapons_[1].Quality == Craftsmanship::Worn)
        weapons_[0].Quality = Craftsmanship::Standard;

    m_Generated.push_back(MakeGearOffer(MerchantOfferKind::Weapon, weapons_[0]));
    m_Generated.push_back(MakeGearOffer(MerchantOfferKind::Weapon, weapons_[1]));
    m_Generated.push_back(MakeGearOffer(
        MerchantOfferKind::Armor, MakeGear(PickMerchantArmor(rng_), RollMerchantCraftsmanship(rng_))));
    m_Generated.push_back(MakeGearOffer(
        MerchantOfferKind::Armor, MakeGear(PickMerchantArmor(rng_), RollMerchantCraftsmanship(rng_))));
    m_Generated.push_back(MakeGearOffer(
        MerchantOfferKind::Shield, MakeGear(ItemId::Shield, RollMerchantCraftsmanship(rng_))));

    MerchantOffer pack_{};
    pack_.Kind = MerchantOfferKind::Backpack;
    pack_.Pack = PackFromKind(PickMerchantPack(rng_));
    pack_.Price = MerchantPurchasePrice(pack_.Pack);
    pack_.Available = true;
    m_Generated.push_back(pack_);

    for (i32 i_ = 0; i_ < kMerchantDraughtListings; ++i_) {
        MerchantOffer draught_{};
        draught_.Kind = MerchantOfferKind::Consumable;
        draught_.Item = ItemInstance{ItemId::Draught};
        draught_.Price = MerchantPurchasePrice(draught_.Item);
        draught_.Available = true;
        m_Generated.push_back(draught_);
    }
}

i32 MerchantStock::CountAvailableGenerated() const
{
    i32 count_ = 0;
    for (const MerchantOffer& offer_ : m_Generated) {
        if (offer_.Available)
            ++count_;
    }
    return count_;
}

i32 MerchantStock::CountKind(MerchantOfferKind kind, bool generatedOnly) const
{
    i32 count_ = 0;
    for (const MerchantOffer& offer_ : m_Generated) {
        if (offer_.Kind == kind)
            ++count_;
    }
    if (!generatedOnly) {
        for (const MerchantOffer& offer_ : m_Buyback) {
            if (offer_.Kind == kind)
                ++count_;
        }
    }
    return count_;
}

bool MerchantStock::HasMasterworkGenerated() const
{
    for (const MerchantOffer& offer_ : m_Generated) {
        if (offer_.Kind != MerchantOfferKind::Backpack && offer_.Kind != MerchantOfferKind::Consumable &&
            offer_.Item.Quality == Craftsmanship::Masterwork)
            return true;
    }
    return false;
}

bool MerchantStock::HasStandardOrBetterWeapon() const
{
    for (const MerchantOffer& offer_ : m_Generated) {
        if (offer_.Kind == MerchantOfferKind::Weapon && offer_.Item.Quality != Craftsmanship::Worn)
            return true;
    }
    return false;
}

bool MerchantStock::MarkGeneratedSold(usize index)
{
    if (index >= m_Generated.size() || !m_Generated[index].Available)
        return false;
    m_Generated[index].Available = false;
    return true;
}

void MerchantStock::AddBuybackItem(ItemInstance item, f32 payout)
{
    MerchantOffer offer_{};
    if (IsWeapon(item.Id))
        offer_.Kind = MerchantOfferKind::Weapon;
    else if (IsArmor(item.Id))
        offer_.Kind = MerchantOfferKind::Armor;
    else if (item.Id == ItemId::Shield)
        offer_.Kind = MerchantOfferKind::Shield;
    else
        offer_.Kind = MerchantOfferKind::Consumable;
    offer_.Item = item;
    offer_.Price = payout;
    offer_.Available = true;
    offer_.Buyback = true;
    m_Buyback.push_back(offer_);
}

void MerchantStock::AddBuybackPack(const BackpackSpec& pack, f32 payout)
{
    MerchantOffer offer_{};
    offer_.Kind = MerchantOfferKind::Backpack;
    offer_.Pack = pack;
    offer_.Price = payout;
    offer_.Available = true;
    offer_.Buyback = true;
    m_Buyback.push_back(offer_);
}

bool MerchantStock::MarkBuybackSold(usize index)
{
    if (index >= m_Buyback.size() || !m_Buyback[index].Available)
        return false;
    m_Buyback[index].Available = false;
    return true;
}

} // namespace Graveweight
