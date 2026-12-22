#pragma once

// Provisional Phase 1.6 economy table. Merchant purchase prices, craftsmanship value
// multipliers, smelting rates, and curse-cleansing cost live here so later balance
// passes edit one place. GreedValue on ItemDef stays the thief-temptation number.

#include "Sim/Inventory.h"
#include "Sim/Items.h"

namespace Graveweight {

inline constexpr f32 kMerchantResaleRate = 0.40f;
inline constexpr f32 kSmeltArbitrageCap = 0.80f;
inline constexpr f32 kCurseCleanseCost = 175.0f;
inline constexpr i32 kMerchantEquipmentListings = 6;
inline constexpr i32 kMerchantDraughtListings = 3;
inline constexpr i32 kMerchantWornWeight = 15;
inline constexpr i32 kMerchantStandardWeight = 65;
inline constexpr i32 kMerchantFineWeight = 20;
inline constexpr i32 kMerchantMasterworkWeight = 0;
inline constexpr u64 kMerchantStockSalt = 0x5E11E16001006ull;

struct EconomyPrice {
    ItemId Id = ItemId::None;
    BackpackKind Pack = BackpackKind::Leather;
    bool IsPack = false;
    f32 BaseValue = 0.0f;
};

struct QualityValueRow {
    Craftsmanship Quality = Craftsmanship::Standard;
    f32 ValueMul = 1.0f;
};

struct MaterialRateRow {
    Material Metal = Material::None;
    f32 GoldPerWeight = 0.0f;
};

[[nodiscard]] const EconomyPrice* FindEconomyPrice(ItemId id);
[[nodiscard]] const EconomyPrice* FindPackPrice(BackpackKind kind);
[[nodiscard]] f32 BaseEquipmentValue(ItemId id);
[[nodiscard]] f32 BasePackValue(BackpackKind kind);
[[nodiscard]] f32 QualityValueMultiplier(Craftsmanship quality);
[[nodiscard]] f32 MaterialRate(Material material);
[[nodiscard]] f32 MerchantPurchasePrice(ItemInstance item);
[[nodiscard]] f32 MerchantPurchasePrice(const BackpackSpec& pack);
[[nodiscard]] f32 MerchantResalePayout(ItemInstance item);
[[nodiscard]] f32 MerchantResalePayout(const BackpackSpec& pack);
[[nodiscard]] f32 TreasureMerchantPayout(ItemInstance item, const Inventory& inventory);
[[nodiscard]] f32 SmeltPayout(ItemInstance item);
[[nodiscard]] f32 SmeltPayout(const BackpackSpec& pack);
[[nodiscard]] bool CanSmelt(ItemInstance item);
[[nodiscard]] bool CanSmelt(const BackpackSpec& pack);

} // namespace Graveweight
