#include "Sim/Economy.h"

#include <algorithm>

namespace Graveweight {

namespace {

// Provisional playtest prices. Heavy armor is priced so uncapped Steel smelting would
// beat the shop, which is why the 80% anti-arbitrage cap exists.
constexpr EconomyPrice kPrices[] = {
    {ItemId::Dagger, BackpackKind::Leather, false, 18.0f},
    {ItemId::Sword, BackpackKind::Leather, false, 36.0f},
    {ItemId::Axe, BackpackKind::Leather, false, 42.0f},
    {ItemId::Warhammer, BackpackKind::Leather, false, 50.0f},
    {ItemId::Shield, BackpackKind::Leather, false, 40.0f},
    {ItemId::LightArmor, BackpackKind::Leather, false, 32.0f},
    {ItemId::MediumArmor, BackpackKind::Leather, false, 55.0f},
    {ItemId::HeavyArmor, BackpackKind::Leather, false, 90.0f},
    {ItemId::Draught, BackpackKind::Leather, false, 16.0f},
    {ItemId::CursedIdol, BackpackKind::Leather, false, 36.0f},
    {ItemId::BloodCharm, BackpackKind::Leather, false, 28.0f},
    {ItemId::GreedAmulet, BackpackKind::Leather, false, 40.0f},
    {ItemId::None, BackpackKind::Pouch, true, 12.0f},
    {ItemId::None, BackpackKind::Leather, true, 24.0f},
    {ItemId::None, BackpackKind::Ironbound, true, 40.0f},
    {ItemId::None, BackpackKind::Expedition, true, 55.0f},
    {ItemId::None, BackpackKind::Enchanted, true, 80.0f},
};

constexpr QualityValueRow kQualityValue[] = {
    {Craftsmanship::Worn, 0.75f},
    {Craftsmanship::Standard, 1.00f},
    {Craftsmanship::Fine, 1.30f},
    {Craftsmanship::Masterwork, 1.70f},
};

constexpr MaterialRateRow kMaterialRates[] = {
    {Material::None, 0.0f},
    {Material::Iron, 2.0f},
    {Material::Steel, 2.5f},
    {Material::PreciousMetal, 4.0f},
};

} // namespace

const EconomyPrice* FindEconomyPrice(ItemId id)
{
    for (const EconomyPrice& row_ : kPrices) {
        if (!row_.IsPack && row_.Id == id)
            return &row_;
    }
    return nullptr;
}

const EconomyPrice* FindPackPrice(BackpackKind kind)
{
    for (const EconomyPrice& row_ : kPrices) {
        if (row_.IsPack && row_.Pack == kind)
            return &row_;
    }
    return nullptr;
}

f32 BaseEquipmentValue(ItemId id)
{
    const EconomyPrice* row_ = FindEconomyPrice(id);
    return row_ != nullptr ? row_->BaseValue : 0.0f;
}

f32 BasePackValue(BackpackKind kind)
{
    const EconomyPrice* row_ = FindPackPrice(kind);
    return row_ != nullptr ? row_->BaseValue : 0.0f;
}

f32 QualityValueMultiplier(Craftsmanship quality)
{
    const usize index_ = static_cast<usize>(quality);
    if (index_ >= sizeof(kQualityValue) / sizeof(kQualityValue[0]))
        return 1.0f;
    return kQualityValue[index_].ValueMul;
}

f32 MaterialRate(Material material)
{
    const usize index_ = static_cast<usize>(material);
    if (index_ >= sizeof(kMaterialRates) / sizeof(kMaterialRates[0]))
        return 0.0f;
    return kMaterialRates[index_].GoldPerWeight;
}

f32 MerchantPurchasePrice(ItemInstance item)
{
    const f32 base_ = BaseEquipmentValue(item.Id);
    if (base_ <= 0.0f)
        return 0.0f;
    if (!UsesCraftsmanship(item.Id))
        return base_;
    return base_ * QualityValueMultiplier(ClampCraftsmanship(item.Id, item.Quality));
}

f32 MerchantPurchasePrice(const BackpackSpec& pack)
{
    return BasePackValue(pack.Kind);
}

f32 MerchantResalePayout(ItemInstance item)
{
    if (IsTreasure(item.Id))
        return 0.0f;
    return MerchantPurchasePrice(item) * kMerchantResaleRate;
}

f32 MerchantResalePayout(const BackpackSpec& pack)
{
    return MerchantPurchasePrice(pack) * kMerchantResaleRate;
}

f32 TreasureMerchantPayout(ItemInstance item, const Inventory& inventory)
{
    return TreasureSaleValue(item, inventory);
}

f32 SmeltPayout(ItemInstance item)
{
    if (!CanSmelt(item))
        return 0.0f;
    const f32 raw_ = InstanceWeight(item) * MaterialRate(GetItem(item).Metal);
    const f32 cap_ = MerchantPurchasePrice(item) * kSmeltArbitrageCap;
    if (cap_ > 0.0f)
        return std::min(raw_, cap_);
    return raw_;
}

f32 SmeltPayout(const BackpackSpec& pack)
{
    if (!CanSmelt(pack))
        return 0.0f;
    const f32 raw_ = pack.BaseWeight * MaterialRate(pack.Metal);
    const f32 cap_ = MerchantPurchasePrice(pack) * kSmeltArbitrageCap;
    if (cap_ > 0.0f)
        return std::min(raw_, cap_);
    return raw_;
}

bool CanSmelt(ItemInstance item)
{
    return !item.Empty() && IsSmeltable(item.Id) && !InstanceIsBound(item);
}

bool CanSmelt(const BackpackSpec& pack)
{
    return pack.Metal != Material::None;
}

} // namespace Graveweight
