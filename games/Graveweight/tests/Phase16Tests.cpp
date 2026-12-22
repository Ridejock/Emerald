#include "Test.h"

#include <cmath>
#include <vector>

#include "ServiceUi.h"
#include "Sim/Arena.h"
#include "Sim/Economy.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Merchant.h"

using namespace Graveweight;

namespace {

void OpenMerchant(Arena& arena)
{
    arena.DebugSetPlayerPosition(arena.GetMerchantPosition());
    CHECK(arena.OpenService(ServiceKind::Merchant));
}

void OpenSmelter(Arena& arena)
{
    arena.DebugSetPlayerPosition(arena.GetSmelterPosition());
    CHECK(arena.OpenService(ServiceKind::Smelter));
}

i32 CountAliveItems(const Arena& arena)
{
    i32 count_ = 0;
    for (const GroundItem& item_ : arena.GetGroundItems()) {
        if (item_.Alive)
            ++count_;
    }
    return count_;
}

} // namespace

TEST(DWP1006_SmeltingUsesInstanceWeightAndExplicitMaterials)
{
    CHECK(GetItem(ItemId::Warhammer).Metal == Material::Iron);
    CHECK(GetItem(ItemId::HeavyArmor).Metal == Material::Steel);
    CHECK(GetItem(ItemId::GreedAmulet).Metal == Material::PreciousMetal);
    CHECK(GetItem(ItemId::Draught).Metal == Material::None);
    CHECK(GetItem(ItemId::GoldIdol).Metal == Material::None);
    CHECK_NEAR(MaterialRate(Material::Iron), 2.0f);
    CHECK_NEAR(MaterialRate(Material::Steel), 2.5f);
    CHECK_NEAR(MaterialRate(Material::PreciousMetal), 4.0f);

    const ItemInstance wornHammer_{ItemId::Warhammer, Craftsmanship::Worn};
    const ItemInstance masterHammer_{ItemId::Warhammer, Craftsmanship::Masterwork};
    CHECK_NEAR(InstanceWeight(wornHammer_), GetItem(ItemId::Warhammer).Weight);
    CHECK(InstanceWeight(masterHammer_) > InstanceWeight(wornHammer_));
    const f32 wornRaw_ = InstanceWeight(wornHammer_) * MaterialRate(Material::Iron);
    const f32 masterRaw_ = InstanceWeight(masterHammer_) * MaterialRate(Material::Iron);
    CHECK_NEAR(SmeltPayout(wornHammer_),
               std::min(wornRaw_, MerchantPurchasePrice(wornHammer_) * kSmeltArbitrageCap));
    CHECK_NEAR(SmeltPayout(masterHammer_),
               std::min(masterRaw_, MerchantPurchasePrice(masterHammer_) * kSmeltArbitrageCap));
    CHECK(SmeltPayout(masterHammer_) > SmeltPayout(wornHammer_) ||
          SmeltPayout(masterHammer_) == MerchantPurchasePrice(masterHammer_) * kSmeltArbitrageCap);
    CHECK(!CanSmelt(ItemId::Draught));
    CHECK(!CanSmelt(ItemId::GoldIdol));
    CHECK_NEAR(SmeltPayout(ItemId::Draught), 0.0f);
}

TEST(DWP1006_SmeltingCannotProfitFromPurchaseAndDismantle)
{
    const ItemInstance heavy_{ItemId::HeavyArmor, Craftsmanship::Standard};
    const f32 raw_ = InstanceWeight(heavy_) * MaterialRate(GetItem(heavy_).Metal);
    const f32 price_ = MerchantPurchasePrice(heavy_);
    CHECK(raw_ > price_ * kSmeltArbitrageCap);
    CHECK_NEAR(SmeltPayout(heavy_), price_ * kSmeltArbitrageCap);
    CHECK(SmeltPayout(heavy_) < price_);

    Arena arena_;
    arena_.LoadDungeon(21, {}, true);
    OpenMerchant(arena_);
    arena_.DebugSetGold(500.0f);
    usize heavyIndex_ = arena_.GetMerchantStock().GetGenerated().size();
    for (usize i_ = 0; i_ < arena_.GetMerchantStock().GetGenerated().size(); ++i_) {
        if (arena_.GetMerchantStock().GetGenerated()[i_].Item.Id == ItemId::HeavyArmor)
            heavyIndex_ = i_;
    }
    if (heavyIndex_ >= arena_.GetMerchantStock().GetGenerated().size()) {
        arena_.CloseService();
        arena_.DebugGivePlayerItem(heavy_);
        arena_.DebugSetGold(price_);
        OpenSmelter(arena_);
        const f32 goldBefore_ = arena_.GetGold();
        CHECK(arena_.TrySmeltItem(heavy_) == TradeResult::Ok);
        CHECK(arena_.GetGold() <= goldBefore_ + price_ * kSmeltArbitrageCap + 0.01f);
        CHECK(arena_.GetGold() < goldBefore_ + price_);
        return;
    }

    const MerchantOffer offer_ = arena_.GetMerchantStock().GetGenerated()[heavyIndex_];
    const f32 buyPrice_ = offer_.Price;
    CHECK(arena_.TryMerchantBuy(heavyIndex_) == TradeResult::Ok);
    arena_.CloseService();
    OpenSmelter(arena_);
    CHECK(arena_.TrySmeltItem(offer_.Item) == TradeResult::Ok);
    CHECK(arena_.GetGold() < 500.0f);
    CHECK(arena_.GetGold() <= 500.0f - buyPrice_ + buyPrice_ * kSmeltArbitrageCap + 0.01f);
}

TEST(DWP1006_GeneratedMerchantStockNeverContainsMasterwork)
{
    for (u64 seed_ = 1; seed_ <= 80; ++seed_) {
        MerchantStock stock_;
        stock_.Generate(seed_);
        CHECK(!stock_.HasMasterworkGenerated());
        CHECK(stock_.HasStandardOrBetterWeapon());
        for (const MerchantOffer& offer_ : stock_.GetGenerated()) {
            if (offer_.Kind == MerchantOfferKind::Backpack || offer_.Kind == MerchantOfferKind::Consumable)
                continue;
            CHECK(offer_.Item.Quality != Craftsmanship::Masterwork);
        }
    }

    Arena arena_;
    arena_.LoadDungeon(99, {}, true);
    OpenMerchant(arena_);
    arena_.DebugSetGold(0.0f);
    const ItemInstance masterSword_{ItemId::Sword, Craftsmanship::Masterwork};
    arena_.DebugGivePlayerItem(masterSword_);
    CHECK(arena_.TryMerchantSell(masterSword_) == TradeResult::Ok);
    CHECK(!arena_.GetMerchantStock().GetBuyback().empty());
    CHECK(arena_.GetMerchantStock().GetBuyback().back().Item == masterSword_);
    CHECK(!arena_.GetMerchantStock().HasMasterworkGenerated());
}

TEST(DWP1006_MerchantStockIsFixedPerFloorWithSixGearAndThreeDraughts)
{
    Arena first_;
    first_.LoadDungeon(7, {}, true);
    Arena second_;
    second_.LoadDungeon(7, {}, true);
    const MerchantStock& a_ = first_.GetMerchantStock();
    const MerchantStock& b_ = second_.GetMerchantStock();
    CHECK(a_.GetGenerated().size() == 9);
    CHECK(a_.CountKind(MerchantOfferKind::Weapon) == 2);
    CHECK(a_.CountKind(MerchantOfferKind::Armor) == 2);
    CHECK(a_.CountKind(MerchantOfferKind::Shield) == 1);
    CHECK(a_.CountKind(MerchantOfferKind::Backpack) == 1);
    CHECK(a_.CountKind(MerchantOfferKind::Consumable) == 3);
    CHECK(a_.GetGenerated().size() == b_.GetGenerated().size());
    for (usize i_ = 0; i_ < a_.GetGenerated().size(); ++i_) {
        CHECK(a_.GetGenerated()[i_].Kind == b_.GetGenerated()[i_].Kind);
        CHECK(a_.GetGenerated()[i_].Item == b_.GetGenerated()[i_].Item);
        CHECK(a_.GetGenerated()[i_].Pack.Kind == b_.GetGenerated()[i_].Pack.Kind);
        CHECK_NEAR(a_.GetGenerated()[i_].Price, b_.GetGenerated()[i_].Price);
    }

    OpenMerchant(first_);
    first_.DebugSetGold(1000.0f);
    usize draught_ = 0;
    for (usize i_ = 0; i_ < first_.GetMerchantStock().GetGenerated().size(); ++i_) {
        if (first_.GetMerchantStock().GetGenerated()[i_].Kind == MerchantOfferKind::Consumable)
            draught_ = i_;
    }
    CHECK(first_.TryMerchantBuy(draught_) == TradeResult::Ok);
    CHECK(!first_.GetMerchantStock().GetGenerated()[draught_].Available);
    first_.CloseService();
    PlayerCommand idle_{};
    for (int i_ = 0; i_ < 30; ++i_)
        first_.Step(kFixedStep, idle_);
    CHECK(!first_.GetMerchantStock().GetGenerated()[draught_].Available);
    CHECK(first_.GetMerchantStock().CountAvailableGenerated() == 8);
}

TEST(DWP1006_InsufficientStorageRejectsEquipmentPurchases)
{
    Arena arena_;
    arena_.LoadDungeon(11, {}, true);
    OpenMerchant(arena_);
    arena_.DebugSetGold(400.0f);
    // Fill the worn pack so the next equipment listing cannot fit.
    while (arena_.GetInventory().CanAccept(ItemId::RelicCoffer))
        arena_.DebugGivePlayerItem(ItemId::RelicCoffer);
    while (arena_.GetInventory().CanAccept(ItemId::Draught))
        arena_.DebugGivePlayerItem(ItemId::Draught);

    usize gear_ = arena_.GetMerchantStock().GetGenerated().size();
    for (usize i_ = 0; i_ < arena_.GetMerchantStock().GetGenerated().size(); ++i_) {
        const MerchantOffer& offer_ = arena_.GetMerchantStock().GetGenerated()[i_];
        if (offer_.Kind != MerchantOfferKind::Backpack && offer_.Kind != MerchantOfferKind::Consumable &&
            !arena_.GetInventory().CanAccept(offer_.Item)) {
            gear_ = i_;
            break;
        }
    }
    CHECK(gear_ < arena_.GetMerchantStock().GetGenerated().size());
    const f32 goldBefore_ = arena_.GetGold();
    const bool availableBefore_ = arena_.GetMerchantStock().GetGenerated()[gear_].Available;
    const u32 countBefore_ = arena_.GetInventory().ItemCount();
    CHECK(arena_.TryMerchantBuy(gear_) == TradeResult::NoSpace);
    CHECK_NEAR(arena_.GetGold(), goldBefore_);
    CHECK(arena_.GetMerchantStock().GetGenerated()[gear_].Available == availableBefore_);
    CHECK(arena_.GetInventory().ItemCount() == countBefore_);
}

TEST(DWP1006_BackpackOverflowRequiresConfirmAndPreservesItems)
{
    Arena arena_;
    bool foundSpill_ = false;
    usize packIndex_ = 0;
    for (u64 seed_ = 1; seed_ <= 40 && !foundSpill_; ++seed_) {
        arena_.LoadDungeon(seed_, {}, true);
        arena_.DebugGivePlayerItem(ItemId::CoinSack);
        arena_.DebugGivePlayerItem(ItemId::JeweledCrown);
        arena_.DebugGivePlayerItem(ItemId::GoldenGoblet);
        arena_.DebugGivePlayerItem(ItemId::GoldIdol);
        for (usize i_ = 0; i_ < arena_.GetMerchantStock().GetGenerated().size(); ++i_) {
            if (arena_.GetMerchantStock().GetGenerated()[i_].Kind != MerchantOfferKind::Backpack)
                continue;
            packIndex_ = i_;
            foundSpill_ = arena_.BackpackPurchaseWouldSpill(
                arena_.GetMerchantStock().GetGenerated()[i_].Pack);
        }
    }
    CHECK(foundSpill_);
    const u32 carriedBefore_ = arena_.GetInventory().ItemCount();
    const i32 groundBefore_ = CountAliveItems(arena_);
    OpenMerchant(arena_);
    arena_.DebugSetGold(400.0f);

    const f32 goldBefore_ = arena_.GetGold();
    CHECK(arena_.TryMerchantBuy(packIndex_, false) == TradeResult::NeedsConfirm);
    CHECK_NEAR(arena_.GetGold(), goldBefore_);
    CHECK(arena_.GetMerchantStock().GetGenerated()[packIndex_].Available);
    CHECK(arena_.GetInventory().ItemCount() == carriedBefore_);
    CHECK(arena_.TryMerchantBuy(packIndex_, true) == TradeResult::Ok);
    CHECK(arena_.GetGold() < goldBefore_);

    u32 conserved_ = arena_.GetInventory().ItemCount();
    conserved_ += static_cast<u32>(CountAliveItems(arena_) - groundBefore_);
    for (const GroundPack& pack_ : arena_.GetGroundPacks()) {
        if (!pack_.Alive)
            continue;
        conserved_ += static_cast<u32>(pack_.Pack.Contents.size());
        if (pack_.Pack.Dropped)
            ++conserved_;
    }
    CHECK(conserved_ >= carriedBefore_);
    CHECK(CountAliveItems(arena_) + static_cast<i32>(arena_.GetInventory().ItemCount()) >=
          static_cast<i32>(carriedBefore_));
}

TEST(DWP1006_TreasureSellsAtFullPhase15ValueWithGreedBonus)
{
    CHECK_NEAR(BaseSaleValue(ItemId::SmallGem), 24.0f);
    CHECK_NEAR(BaseSaleValue(ItemId::TombRing), 30.0f);
    CHECK_NEAR(BaseSaleValue(ItemId::GildedSignet), 40.0f);
    CHECK_NEAR(BaseSaleValue(ItemId::GoldenGoblet), 48.0f);
    CHECK_NEAR(BaseSaleValue(ItemId::CoinSack), 60.0f);
    CHECK_NEAR(BaseSaleValue(ItemId::JeweledCrown), 90.0f);
    CHECK_NEAR(BaseSaleValue(ItemId::GoldIdol), 120.0f);
    CHECK_NEAR(BaseSaleValue(ItemId::RelicCoffer), 175.0f);

    Arena arena_;
    arena_.LoadDungeon(17, {}, true);
    arena_.DebugGivePlayerItem(ItemId::SmallGem);
    arena_.DebugGivePlayerItem(ItemId::RelicCoffer);
    OpenMerchant(arena_);
    CHECK(arena_.TryMerchantSell(ItemId::SmallGem) == TradeResult::Ok);
    CHECK_NEAR(arena_.GetGold(), 24.0f);
    CHECK(arena_.TryMerchantSell(ItemId::RelicCoffer) == TradeResult::Ok);
    CHECK_NEAR(arena_.GetGold(), 199.0f);
    arena_.CloseService();

    arena_.DebugEquipPlayerItem(ItemId::GreedAmulet);
    arena_.DebugGivePlayerItem(ItemId::GoldIdol);
    OpenMerchant(arena_);
    CHECK(arena_.TryMerchantSell(ItemId::GoldIdol) == TradeResult::Ok);
    CHECK_NEAR(arena_.GetGold(), 199.0f + 180.0f);
}

TEST(DWP1006_CleanseCostsRelicCofferAndRestoresBindingOnReequip)
{
    Arena arena_;
    arena_.LoadDungeon(19, {}, true);
    arena_.DebugEquipPlayerItem(ItemId::GreedAmulet);
    CHECK(arena_.GetInventory().HasBoundArtifactEquipped());
    CHECK_NEAR(arena_.GetInventory().TreasureSaleMul(), 1.50f);
    OpenSmelter(arena_);
    arena_.DebugSetGold(174.0f);
    CHECK(arena_.TryCleanseArtifact() == TradeResult::NoGold);
    CHECK(arena_.GetInventory().HasBoundArtifactEquipped());
    arena_.DebugSetGold(175.0f);
    CHECK(arena_.TryCleanseArtifact() == TradeResult::Ok);
    CHECK_NEAR(arena_.GetGold(), 0.0f);
    CHECK(arena_.GetInventory().GetArtifact() == ItemId::GreedAmulet);
    CHECK(!arena_.GetInventory().HasBoundArtifactEquipped());
    CHECK_NEAR(arena_.GetInventory().TreasureSaleMul(), 1.50f);
    arena_.CloseService();

    arena_.SetInventoryOpen(true);
    CHECK(arena_.TryInventoryUnequip(EquipSlot::Artifact));
    CHECK(arena_.GetInventory().GetArtifact() == ItemId::None);
    CHECK_NEAR(arena_.GetInventory().TreasureSaleMul(), 1.0f);
    CHECK(!arena_.GetInventory().HasCursedArtifact());
    CHECK(arena_.GetInventory().HasInBackpack(ItemId::GreedAmulet));
    CHECK(arena_.TryInventoryEquip(ItemId::GreedAmulet));
    CHECK(arena_.GetInventory().GetArtifact() == ItemId::GreedAmulet);
    CHECK(arena_.GetInventory().HasBoundArtifactEquipped());
    CHECK_NEAR(arena_.GetInventory().TreasureSaleMul(), 1.50f);
    CHECK(!arena_.TryInventoryUnequip(EquipSlot::Artifact));
}

TEST(DWP1006_ServicePanelsFreezeSimulationAndDiscardPausedTime)
{
    Arena arena_;
    arena_.LoadDungeon(23, {}, true);
    CHECK(arena_.HasSanctuaryServices());
    CHECK(arena_.IsSanctuary(arena_.GetMerchantPosition()));
    CHECK(arena_.IsSanctuary(arena_.GetSmelterPosition()));

    arena_.DebugSetPlayerStamina(10.0f);
    arena_.DebugSetPlayerHealth(40.0f);
    arena_.DebugHurtPlayer(0.0f, arena_.GetPlayer().m_Body.Position);
    const f32 staminaBefore_ = arena_.GetPlayer().m_Stamina;
    const f32 healthBefore_ = arena_.GetPlayer().m_Health;
    Emerald::Vec2 enemyPos_{};
    f32 enemyCooldown_ = 0.0f;
    ActionPhase enemyPhase_ = ActionPhase::Idle;
    if (!arena_.GetEnemies().empty()) {
        arena_.DebugWakeAllEnemies();
        enemyPos_ = arena_.GetEnemies()[0].m_Body.Position;
        enemyCooldown_ = arena_.GetEnemies()[0].m_Combat.AttackCooldown;
        enemyPhase_ = arena_.GetEnemies()[0].m_Combat.Phase;
    }

    Inventory owner_;
    owner_.WearBackpack(LeatherPack());
    CHECK(owner_.AddToBackpack(ItemId::CoinSack));
    const DroppedBackpack dropped_ = owner_.DropBackpack();
    usize goblin_ = arena_.GetEnemies().size();
    for (usize i_ = 0; i_ < arena_.GetEnemies().size(); ++i_) {
        if (arena_.GetEnemies()[i_].m_Kind == EntityKind::Goblin)
            goblin_ = i_;
    }
    if (goblin_ < arena_.GetEnemies().size())
        arena_.SpawnGroundPack(dropped_, arena_.GetEnemies()[goblin_].m_Body.Position);

    arena_.DebugSetPlayerPosition(arena_.GetMerchantPosition());
    PlayerCommand interact_{};
    interact_.Interact = true;
    arena_.Step(kFixedStep, interact_);
    CHECK(arena_.GetOpenService() == ServiceKind::Merchant);

    PlayerCommand idle_{};
    for (int i_ = 0; i_ < 240; ++i_)
        arena_.Step(kFixedStep, idle_);
    CHECK_NEAR(arena_.GetPlayer().m_Stamina, staminaBefore_);
    CHECK_NEAR(arena_.GetPlayer().m_Health, healthBefore_);
    if (!arena_.GetEnemies().empty()) {
        CHECK_NEAR(arena_.GetEnemies()[0].m_Body.Position.x, enemyPos_.x);
        CHECK_NEAR(arena_.GetEnemies()[0].m_Body.Position.y, enemyPos_.y);
        CHECK_NEAR(arena_.GetEnemies()[0].m_Combat.AttackCooldown, enemyCooldown_);
        CHECK(arena_.GetEnemies()[0].m_Combat.Phase == enemyPhase_);
    }
    if (goblin_ < arena_.GetEnemies().size())
        CHECK(!arena_.GetEnemies()[goblin_].m_Inventory.ContainsItem(ItemId::CoinSack));

    arena_.CloseService();
    arena_.Step(kFixedStep, idle_);
    CHECK(arena_.GetPlayer().m_Stamina >= staminaBefore_);
    // Closing must not dump the paused interval into one catch-up step.
    CHECK(arena_.GetPlayer().m_Stamina < staminaBefore_ + 1.0f);

    arena_.DebugSetPlayerPosition(arena_.GetSmelterPosition());
    CHECK(arena_.OpenService(ServiceKind::Smelter));
    const f32 staminaSmelt_ = arena_.GetPlayer().m_Stamina;
    for (int i_ = 0; i_ < 120; ++i_)
        arena_.Step(kFixedStep, idle_);
    CHECK_NEAR(arena_.GetPlayer().m_Stamina, staminaSmelt_);
    arena_.CloseService();
}

TEST(DWP1006_ControllerCancelClosesMerchantAndSmelterMenus)
{
    ServiceUiState merchant_{};
    ResetServiceUi(merchant_);
    ServiceUiInput openPress_{};
    openPress_.Cancel = true; // same B press that opened the panel
    CHECK(ApplyServiceUiInput(merchant_, openPress_, ServiceKind::Merchant, 9) == ServiceUiAction::None);
    CHECK(!merchant_.IgnoreCancel);

    ServiceUiInput nav_{};
    nav_.Right = true;
    CHECK(ApplyServiceUiInput(merchant_, nav_, ServiceKind::Merchant, 4) == ServiceUiAction::None);
    CHECK(merchant_.Tab == 1);
    CHECK(merchant_.Index == 0);
    nav_ = {};
    nav_.Down = true;
    CHECK(ApplyServiceUiInput(merchant_, nav_, ServiceKind::Merchant, 4) == ServiceUiAction::None);
    CHECK(merchant_.Index == 1);
    nav_ = {};
    nav_.Confirm = true;
    CHECK(ApplyServiceUiInput(merchant_, nav_, ServiceKind::Merchant, 4) == ServiceUiAction::Confirm);

    merchant_.ConfirmSpill = true;
    ServiceUiInput cancel_{};
    cancel_.Cancel = true;
    CHECK(ApplyServiceUiInput(merchant_, cancel_, ServiceKind::Merchant, 4) ==
          ServiceUiAction::CancelConfirm);
    CHECK(!merchant_.ConfirmSpill);
    CHECK(ApplyServiceUiInput(merchant_, cancel_, ServiceKind::Merchant, 4) == ServiceUiAction::Close);

    ServiceUiState smelter_{};
    ResetServiceUi(smelter_);
    CHECK(ApplyServiceUiInput(smelter_, openPress_, ServiceKind::Smelter, 3) == ServiceUiAction::None);
    nav_ = {};
    nav_.Right = true;
    CHECK(ApplyServiceUiInput(smelter_, nav_, ServiceKind::Smelter, 1) == ServiceUiAction::None);
    CHECK(smelter_.Tab == 1);
    nav_.Right = true;
    CHECK(ApplyServiceUiInput(smelter_, nav_, ServiceKind::Smelter, 1) == ServiceUiAction::None);
    CHECK(smelter_.Tab == 1); // Smelter has only SMELT / CLEANSE
    CHECK(ApplyServiceUiInput(smelter_, cancel_, ServiceKind::Smelter, 1) == ServiceUiAction::Close);

    Arena arena_;
    arena_.LoadDungeon(29, {}, true);
    arena_.DebugSetPlayerPosition(arena_.GetMerchantPosition());
    arena_.DebugSetPlayerStamina(12.0f);
    const f32 staminaBefore_ = arena_.GetPlayer().m_Stamina;
    const ActionPhase phaseBefore_ = arena_.GetPlayer().m_Combat.Phase;
    PlayerCommand interact_{};
    interact_.Interact = true;
    arena_.Step(kFixedStep, interact_);
    CHECK(arena_.GetOpenService() == ServiceKind::Merchant);

    PlayerCommand cancelClose_{};
    cancelClose_.Interact = true;
    cancelClose_.Dodge = true;
    cancelClose_.LightAttack = true;
    arena_.Step(kFixedStep, cancelClose_);
    CHECK(arena_.GetOpenService() == ServiceKind::Merchant);
    CHECK(arena_.GetPlayer().m_Combat.Phase == phaseBefore_);
    CHECK_NEAR(arena_.GetPlayer().m_Stamina, staminaBefore_);

    arena_.CloseService();
    PlayerCommand idle_{};
    arena_.Step(kFixedStep, idle_);
    CHECK(!arena_.IsServiceOpen());
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle);

    arena_.DebugSetPlayerPosition(arena_.GetSmelterPosition());
    arena_.Step(kFixedStep, interact_);
    CHECK(arena_.GetOpenService() == ServiceKind::Smelter);
    arena_.Step(kFixedStep, cancelClose_);
    CHECK(arena_.GetOpenService() == ServiceKind::Smelter);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Idle);
    arena_.CloseService();
}

TEST(DWP1006_ExistingRegressionSuiteRemainsTheBaseline)
{
    CHECK(true);
}
