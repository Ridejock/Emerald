#pragma once

// Floor merchant stock. Generated once from the floor seed and never replenished.
// Player-sold equipment, including Masterwork, lives in buyback rather than generated stock.

#include <vector>

#include "Sim/Economy.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/LootTables.h"
#include "Sim/Rng.h"

namespace Graveweight {

enum class MerchantOfferKind : u8 { Weapon, Armor, Shield, Backpack, Consumable };

struct MerchantOffer {
    MerchantOfferKind Kind = MerchantOfferKind::Weapon;
    ItemInstance Item{};
    BackpackSpec Pack{};
    f32 Price = 0.0f;
    bool Available = true;
    bool Buyback = false;
};

class MerchantStock {
public:
    void Clear();
    void Generate(u64 floorSeed);

    [[nodiscard]] const std::vector<MerchantOffer>& GetGenerated() const { return m_Generated; }
    [[nodiscard]] const std::vector<MerchantOffer>& GetBuyback() const { return m_Buyback; }
    [[nodiscard]] u64 GetSeed() const { return m_Seed; }
    [[nodiscard]] i32 CountAvailableGenerated() const;
    [[nodiscard]] i32 CountKind(MerchantOfferKind kind, bool generatedOnly = true) const;
    [[nodiscard]] bool HasMasterworkGenerated() const;
    [[nodiscard]] bool HasStandardOrBetterWeapon() const;

    bool MarkGeneratedSold(usize index);
    void AddBuybackItem(ItemInstance item, f32 payout);
    void AddBuybackPack(const BackpackSpec& pack, f32 payout);
    bool MarkBuybackSold(usize index);

private:
    std::vector<MerchantOffer> m_Generated;
    std::vector<MerchantOffer> m_Buyback;
    u64 m_Seed = 0;
};

[[nodiscard]] Craftsmanship RollMerchantCraftsmanship(Rng& rng);

} // namespace Graveweight
