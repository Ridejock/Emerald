#include "Test.h"

#include <string>
#include <vector>

#include "RunUi.h"
#include "Sim/Arena.h"
#include "Sim/Dungeon.h"
#include "Sim/Economy.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Merchant.h"
#include "Sim/Run.h"
#include "Sim/Warden.h"
#include "Sim/Weight.h"

using namespace Graveweight;

namespace {

void DefeatWarden(Arena& arena)
{
    arena.DebugEngageBoss();
    Entity* warden_ = arena.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    arena.DebugResolveWardenDamage(warden_->m_Health + 10.0f);
    CHECK(arena.IsBossResolved());
    CHECK(arena.IsStaircaseUnlocked());
}

void OpenDescent(Arena& arena)
{
    arena.DebugSetPlayerPosition(arena.GetStaircasePosition());
    CHECK(arena.IsNearStaircase());
    PlayerCommand interact_{};
    interact_.Interact = true;
    arena.Step(kFixedStep, interact_);
    CHECK(arena.IsDescentOpen());
}

void DescendNow(Arena& arena)
{
    DefeatWarden(arena);
    OpenDescent(arena);
    CHECK(arena.ConfirmDescend());
    CHECK(!arena.IsDescentOpen());
}

i32 CountGround(const Arena& arena, ItemId id)
{
    i32 count_ = 0;
    for (const GroundItem& item_ : arena.GetGroundItems()) {
        if (item_.Alive && item_.Id == id)
            ++count_;
    }
    return count_;
}

i32 CountEquippedAndCarried(const Inventory& inventory, ItemInstance item)
{
    i32 count_ = 0;
    auto add_ = [&](ItemInstance held) {
        if (held.Id == item.Id && held.Quality == item.Quality)
            ++count_;
    };
    add_(inventory.GetPrimaryWeapon());
    add_(inventory.GetSecondaryWeapon());
    add_(inventory.GetEquipped(EquipSlot::Offhand));
    add_(inventory.GetEquipped(EquipSlot::Armor));
    add_(inventory.GetArtifact());
    for (ItemInstance held_ : inventory.GetBackpack())
        add_(held_);
    for (ItemInstance held_ : inventory.GetOtherCarried())
        add_(held_);
    return count_;
}

bool PackHas(const Arena& arena, ItemId id)
{
    for (const GroundPack& pack_ : arena.GetGroundPacks()) {
        if (!pack_.Alive)
            continue;
        for (ItemInstance item_ : pack_.Pack.Contents) {
            if (item_.Id == id)
                return true;
        }
    }
    return false;
}

bool SameStock(const MerchantStock& a, const MerchantStock& b)
{
    if (a.GetSeed() != b.GetSeed())
        return false;
    if (a.GetGenerated().size() != b.GetGenerated().size())
        return false;
    for (usize i_ = 0; i_ < a.GetGenerated().size(); ++i_) {
        const MerchantOffer& left_ = a.GetGenerated()[i_];
        const MerchantOffer& right_ = b.GetGenerated()[i_];
        if (left_.Kind != right_.Kind || left_.Item.Id != right_.Item.Id ||
            left_.Item.Quality != right_.Item.Quality || left_.Pack.Kind != right_.Pack.Kind)
            return false;
        if (!Emerald::NearlyEqual(left_.Price, right_.Price))
            return false;
    }
    return true;
}

bool LinesContain(const std::vector<std::string>& lines, const std::string& text)
{
    for (const std::string& line_ : lines) {
        if (line_ == text)
            return true;
    }
    return false;
}

} // namespace

TEST(DWP1008_BossDefeatUnlocksStaircaseAndBlocksUseBefore)
{
    Arena arena_;
    arena_.BeginRun(2026);
    CHECK(arena_.IsRunActive());
    CHECK(arena_.GetFloorIndex() == 1);
    CHECK(arena_.HasStaircase());
    CHECK(!arena_.IsStaircaseUnlocked());
    CHECK(arena_.GetDungeon().FindRoomAt(arena_.GetStaircasePosition()) ==
          arena_.GetDungeon().GetBossRoom());

    arena_.DebugSetPlayerPosition(arena_.GetStaircasePosition());
    PlayerCommand interact_{};
    interact_.Interact = true;
    arena_.Step(kFixedStep, interact_);
    CHECK(!arena_.IsDescentOpen());
    CHECK(!arena_.IsStaircaseUnlocked());
    CHECK(arena_.GetFloorIndex() == 1);
    CHECK(!arena_.ConfirmDescend());

    DefeatWarden(arena_);
    CHECK(arena_.IsStaircaseUnlocked());
    CHECK(!arena_.IsDescentOpen());
    CHECK(arena_.GetFloorIndex() == 1);
    OpenDescent(arena_);
    CHECK(arena_.IsDescentOpen());
}

TEST(DWP1008_BossDefeatDoesNotDescendAndExplorationContinues)
{
    Arena arena_;
    arena_.BeginRun(31415);
    const u64 seed_ = arena_.GetFloorSeed();
    const u64 hash_ = arena_.GetDungeon().LayoutHash();
    const Emerald::Vec2 start_ = arena_.GetPlayer().m_Body.Position;
    DefeatWarden(arena_);
    CHECK(!arena_.IsDescentOpen());
    CHECK(arena_.GetFloorSeed() == seed_);
    CHECK(arena_.GetDungeon().LayoutHash() == hash_);
    CHECK(arena_.GetFloorIndex() == 1);
    CHECK(arena_.IsRunActive());
    CHECK(CountGround(arena_, ItemId::WardenReliquary) >= 1);

    arena_.DebugSetPlayerPosition(arena_.GetMerchantPosition());
    CHECK(arena_.OpenService(ServiceKind::Merchant));
    CHECK(arena_.IsServiceOpen());
    CHECK(arena_.GetFloorSeed() == seed_);
    CHECK(arena_.GetFloorIndex() == 1);
    arena_.CloseService();

    arena_.DebugSetPlayerPosition(start_);
    PlayerCommand move_{};
    move_.Move = {1.0f, 0.0f};
    arena_.Step(kFixedStep, move_);
    CHECK(arena_.GetFloorIndex() == 1);
    CHECK(arena_.GetFloorSeed() == seed_);
    CHECK(arena_.IsRunActive());
    CHECK(!arena_.IsDescentOpen());
}

TEST(DWP1008_DescentRequiresConfirmationAndCancelLeavesFloorUnchanged)
{
    Arena arena_;
    arena_.BeginRun(77);
    DefeatWarden(arena_);
    arena_.DebugSetGold(340.0f);
    arena_.DebugSetPlayerHealth(41.0f);
    arena_.DebugSetPlayerStamina(18.0f);

    const u64 hash_ = arena_.GetDungeon().LayoutHash();
    const u64 seed_ = arena_.GetFloorSeed();
    const f32 gold_ = arena_.GetGold();
    const f32 health_ = arena_.GetPlayer().m_Health;
    const f32 stamina_ = arena_.GetPlayer().m_Stamina;
    const i32 relics_ = CountGround(arena_, ItemId::WardenReliquary);
    const usize packSize_ = arena_.GetInventory().GetBackpack().size();

    CHECK(!arena_.ConfirmDescend());
    CHECK(arena_.GetFloorIndex() == 1);

    OpenDescent(arena_);
    const Emerald::Vec2 stairPos_ = arena_.GetPlayer().m_Body.Position;
    PlayerCommand move_{};
    move_.Move = {1.0f, 0.0f};
    move_.LightAttack = true;
    arena_.Step(kFixedStep, move_);
    CHECK(arena_.IsDescentOpen());
    CHECK_NEAR(arena_.GetPlayer().m_Body.Position.x, stairPos_.x);
    CHECK_NEAR(arena_.GetPlayer().m_Body.Position.y, stairPos_.y);
    CHECK(arena_.GetFloorIndex() == 1);

    arena_.CancelDescent();
    CHECK(!arena_.IsDescentOpen());
    CHECK(arena_.GetDungeon().LayoutHash() == hash_);
    CHECK(arena_.GetFloorSeed() == seed_);
    CHECK_NEAR(arena_.GetGold(), gold_);
    CHECK_NEAR(arena_.GetPlayer().m_Health, health_);
    CHECK_NEAR(arena_.GetPlayer().m_Stamina, stamina_);
    CHECK(CountGround(arena_, ItemId::WardenReliquary) == relics_);
    CHECK(arena_.GetInventory().GetBackpack().size() == packSize_);
    CHECK(arena_.IsBossResolved());
    CHECK(arena_.IsStaircaseUnlocked());
    CHECK(arena_.IsRunActive());
}

TEST(DWP1008_DescentKeepsCraftsmanshipPackContentsAndDropsTheRest)
{
    Arena arena_;
    arena_.BeginRun(4242);

    PlayerCommand escape_{};
    escape_.DesperateEscape = true;
    arena_.Step(kFixedStep, escape_);
    CHECK(!arena_.GetInventory().HasBackpack());
    Emerald::Vec2 away_ = arena_.GetDungeon().GetStartSpawn();
    const Emerald::Vec2 offsets_[] = {{64.0f, 0.0f}, {-64.0f, 0.0f}, {0.0f, 64.0f}, {0.0f, -64.0f},
                                      {80.0f, 48.0f}, {-80.0f, -48.0f}};
    for (Emerald::Vec2 offset_ : offsets_) {
        const Emerald::Vec2 candidate_ =
            arena_.GetDungeon().ClampPoint(arena_.GetDungeon().GetStartSpawn() + offset_, 12.0f);
        if (arena_.GetDungeon().FindRoomAt(candidate_) != arena_.GetDungeon().GetStartRoom())
            continue;
        if (Emerald::Distance(candidate_, arena_.GetMerchantPosition()) <= 40.0f)
            continue;
        if (Emerald::Distance(candidate_, arena_.GetSmelterPosition()) <= 40.0f)
            continue;
        if (Emerald::Distance(candidate_, arena_.GetDungeon().GetStartSpawn()) <= 40.0f)
            continue;
        away_ = candidate_;
        break;
    }
    arena_.DebugSetPlayerPosition(away_);
    CHECK(arena_.NearbyService() == ServiceKind::None);

    DroppedBackpack iron_{};
    iron_.Dropped = true;
    iron_.Spec = IronboundPack();
    iron_.Contents = {ItemInstance{ItemId::SmallGem}};
    arena_.SpawnGroundPack(iron_, arena_.GetPlayer().m_Body.Position);
    PlayerCommand interact_{};
    interact_.Interact = true;
    arena_.Step(kFixedStep, interact_);
    CHECK(arena_.GetInventory().HasBackpack());
    CHECK(arena_.GetInventory().GetBackpackSpec().Kind == BackpackKind::Ironbound);

    arena_.SetInventoryOpen(true);
    CHECK(arena_.TryInventoryUnequip(EquipSlot::Weapon));
    arena_.DebugEquipPlayerItem(ItemInstance{ItemId::Sword, Craftsmanship::Masterwork});
    arena_.DebugEquipPlayerItem(ItemInstance{ItemId::Shield, Craftsmanship::Fine});
    arena_.DebugEquipPlayerItem(ItemInstance{ItemId::LightArmor, Craftsmanship::Worn});
    arena_.DebugEquipPlayerItem(ItemId::GreedAmulet);
    arena_.DebugGivePlayerItem(ItemId::RelicCoffer);
    CHECK(!arena_.GetInventory().GetOtherCarried().empty());
    arena_.SetInventoryOpen(false);

    const ItemInstance primary_ = arena_.GetInventory().GetPrimaryWeapon();
    const ItemInstance secondary_ = arena_.GetInventory().GetSecondaryWeapon();
    const ItemInstance offhand_ = arena_.GetInventory().GetEquipped(EquipSlot::Offhand);
    const ItemInstance armor_ = arena_.GetInventory().GetEquipped(EquipSlot::Armor);
    const ItemInstance artifact_ = arena_.GetInventory().GetArtifact();
    const std::vector<ItemInstance> pack_ = arena_.GetInventory().GetBackpack();
    const std::vector<ItemInstance> loose_ = arena_.GetInventory().GetOtherCarried();
    CHECK(primary_.Quality == Craftsmanship::Masterwork || secondary_.Quality == Craftsmanship::Masterwork);
    CHECK(offhand_.Quality == Craftsmanship::Fine);
    CHECK(armor_.Quality == Craftsmanship::Worn);
    CHECK(artifact_.Id == ItemId::GreedAmulet);
    CHECK(arena_.GetInventory().HasBoundArtifactEquipped());

    DroppedBackpack abandoned_{};
    abandoned_.Dropped = true;
    abandoned_.Spec = LeatherPack();
    abandoned_.Contents = {ItemInstance{ItemId::JeweledCrown}};
    arena_.SpawnGroundPack(abandoned_, arena_.GetDungeon().GetStartSpawn());
    DroppedBackpack second_{};
    second_.Dropped = true;
    second_.Spec = PouchPack();
    second_.Contents = {ItemInstance{ItemId::TombRing}};
    arena_.SpawnGroundPack(second_, arena_.GetDungeon().GetStartSpawn() + Emerald::Vec2(16.0f, 0.0f));
    CHECK(arena_.CountAbandonedBackpacks() >= 2);
    CHECK(PackHas(arena_, ItemId::JeweledCrown));

    DefeatWarden(arena_);
    CHECK(CountGround(arena_, ItemId::WardenReliquary) >= 1);
    const i32 abandonedCount_ = arena_.CountAbandonedBackpacks();

    OpenDescent(arena_);
    const DescentBrief brief_ = arena_.MakeDescentBrief();
    CHECK(brief_.NextFloor == 2);
    CHECK(brief_.HasEquippedBackpack);
    CHECK(brief_.BackpackName == "IRONBOUND PACK");
    CHECK(brief_.AbandonedBackpacks == abandonedCount_);
    const std::vector<std::string> lines_ = FormatDescentLines(brief_);
    CHECK(LinesContain(lines_, "Descend to Floor 2?"));
    CHECK(LinesContain(lines_, "IRONBOUND PACK"));
    CHECK(LinesContain(lines_, "Contents will accompany you."));
    CHECK(LinesContain(lines_, std::to_string(abandonedCount_) + " abandoned backpacks"));
    CHECK(LinesContain(lines_, "Remain on the current floor."));
    CHECK(LinesContain(lines_, kDescentWarning));
    CHECK(LinesContain(lines_, "Stay"));
    CHECK(LinesContain(lines_, "Descend"));

    arena_.CancelDescent();
    CHECK(arena_.CountAbandonedBackpacks() == abandonedCount_);
    CHECK(PackHas(arena_, ItemId::JeweledCrown));
    CHECK(PackHas(arena_, ItemId::TombRing));
    CHECK(arena_.GetInventory().GetBackpack() == pack_);

    OpenDescent(arena_);
    CHECK(arena_.ConfirmDescend());
    CHECK(arena_.GetFloorIndex() == 2);
    CHECK(arena_.GetInventory().GetPrimaryWeapon().Id == primary_.Id);
    CHECK(arena_.GetInventory().GetPrimaryWeapon().Quality == primary_.Quality);
    CHECK(arena_.GetInventory().GetSecondaryWeapon().Id == secondary_.Id);
    CHECK(arena_.GetInventory().GetSecondaryWeapon().Quality == secondary_.Quality);
    CHECK(arena_.GetInventory().GetEquipped(EquipSlot::Offhand).Quality == offhand_.Quality);
    CHECK(arena_.GetInventory().GetEquipped(EquipSlot::Armor).Quality == armor_.Quality);
    CHECK(arena_.GetInventory().GetBackpack() == pack_);
    CHECK(arena_.GetInventory().GetOtherCarried() == loose_);
    CHECK(arena_.GetInventory().GetBackpackSpec().Kind == BackpackKind::Ironbound);
    CHECK(arena_.CountAbandonedBackpacks() == 0);
    CHECK(!PackHas(arena_, ItemId::JeweledCrown));
    CHECK(CountGround(arena_, ItemId::WardenReliquary) == 0);
    CHECK(!arena_.GetInventory().ContainsItem(ItemId::WardenReliquary));
    CHECK(CountEquippedAndCarried(arena_.GetInventory(),
                                  ItemInstance{ItemId::Sword, Craftsmanship::Masterwork}) == 1);

    DescendNow(arena_);
    CHECK(arena_.GetFloorIndex() == 3);
    CHECK(CountEquippedAndCarried(arena_.GetInventory(),
                                  ItemInstance{ItemId::Sword, Craftsmanship::Masterwork}) == 1);
    CHECK(arena_.GetInventory().GetBackpack() == pack_);
    CHECK(CountGround(arena_, ItemId::WardenReliquary) == 0);
}

TEST(DWP1008_GoldBindingHealthStaminaAndEncumbrancePersist)
{
    Arena arena_;
    arena_.BeginRun(19);
    arena_.DebugEquipPlayerItem(ItemId::HeavyArmor);
    for (int i_ = 0; i_ < 4; ++i_)
        arena_.DebugGivePlayerItem(ItemId::RelicCoffer);
    arena_.DebugGivePlayerItem(ItemId::GreedAmulet);
    arena_.SetInventoryOpen(true);
    CHECK(arena_.TryInventoryEquip(ItemId::GreedAmulet));
    arena_.SetInventoryOpen(false);
    CHECK(arena_.GetInventory().HasBoundArtifactEquipped());

    arena_.DebugSetGold(340.0f);
    arena_.DebugSetPlayerHealth(37.0f);
    arena_.DebugSetPlayerStamina(12.5f);
    const f32 weight_ = arena_.GetPlayerWeight();
    const WeightTier tier_ = arena_.GetPlayerStats().Tier;
    const f32 capacity_ = arena_.GetPlayer().CarryCapacity();
    CHECK(tier_ == WeightTier::Heavy || tier_ == WeightTier::Overloaded);
    CHECK(tier_ == TierFromLoad(weight_, capacity_));

    DefeatWarden(arena_);
    OpenDescent(arena_);
    const DescentBrief brief_ = arena_.MakeDescentBrief();
    CHECK(LinesContain(FormatDescentLines(brief_), "340 g"));
    CHECK(LinesContain(FormatDescentLines(brief_), TierName(tier_)));
    CHECK(arena_.ConfirmDescend());

    CHECK_NEAR(arena_.GetGold(), 340.0f);
    CHECK_NEAR(arena_.GetPlayer().m_Health, 37.0f);
    CHECK_NEAR(arena_.GetPlayer().m_Stamina, 12.5f);
    CHECK(arena_.GetPlayer().m_Health < arena_.GetPlayer().m_MaxHealth);
    CHECK(arena_.GetPlayer().m_Stamina < arena_.GetPlayer().m_MaxStamina);
    CHECK_NEAR(arena_.GetPlayerWeight(), weight_);
    CHECK(arena_.GetPlayerStats().Tier == tier_);
    CHECK(arena_.GetPlayerStats().Tier ==
          TierFromLoad(arena_.GetPlayerWeight(), arena_.GetPlayer().CarryCapacity()));
    CHECK(arena_.GetInventory().GetArtifact().Id == ItemId::GreedAmulet);
    CHECK(arena_.GetInventory().HasBoundArtifactEquipped());
    CHECK(!arena_.GetInventory().GetArtifact().Unbound);

    arena_.DebugSetPlayerPosition(arena_.GetSmelterPosition());
    CHECK(arena_.OpenService(ServiceKind::Smelter));
    CHECK(arena_.TryCleanseArtifact() == TradeResult::Ok);
    arena_.CloseService();
    CHECK(arena_.GetInventory().GetArtifact().Unbound);
    CHECK(!arena_.GetInventory().HasBoundArtifactEquipped());
    const f32 goldAfter_ = arena_.GetGold();

    DescendNow(arena_);
    CHECK(arena_.GetFloorIndex() == 3);
    CHECK(arena_.GetInventory().GetArtifact().Id == ItemId::GreedAmulet);
    CHECK(arena_.GetInventory().GetArtifact().Unbound);
    CHECK(!arena_.GetInventory().HasBoundArtifactEquipped());
    CHECK_NEAR(arena_.GetGold(), goldAfter_);
    CHECK_NEAR(arena_.GetPlayer().m_Health, 37.0f);
    CHECK_NEAR(arena_.GetPlayer().m_Stamina, 12.5f);
}

TEST(DWP1008_FloorsAreDeterministicAndDoNotDuplicateOrScale)
{
    CHECK(FormatSurvivalTime(42.0f * 60.0f + 18.0f) == "42m 18s");
    CHECK(FormatSurvivalTime(0.0f) == "0m 0s");
    CHECK(DeriveFloorSeed(99, 1) != DeriveFloorSeed(99, 2));
    CHECK(DeriveFloorSeed(99, 1) == DeriveFloorSeed(99, 1));

    Arena first_;
    Arena second_;
    first_.BeginRun(99);
    second_.BeginRun(99);
    CHECK(first_.GetFloorSeed() == DeriveFloorSeed(99, 1));
    CHECK(first_.GetFloorSeed() == second_.GetFloorSeed());
    CHECK(first_.GetDungeon().LayoutHash() == second_.GetDungeon().LayoutHash());
    CHECK(first_.GetDungeon().LayoutHash() ==
          DungeonFloor::Generate(first_.GetFloorSeed()).LayoutHash());
    CHECK(SameStock(first_.GetMerchantStock(), second_.GetMerchantStock()));
    CHECK(first_.GetMerchantStock().GetSeed() == first_.GetFloorSeed());
    const u64 floorOne_ = first_.GetDungeon().LayoutHash();
    const u64 stockOne_ = first_.GetMerchantStock().GetSeed();

    DescendNow(first_);
    DescendNow(second_);
    CHECK(first_.GetFloorIndex() == 2);
    CHECK(first_.GetFloorSeed() == DeriveFloorSeed(99, 2));
    CHECK(first_.GetDungeon().LayoutHash() == second_.GetDungeon().LayoutHash());
    CHECK(first_.GetDungeon().LayoutHash() != floorOne_);
    CHECK(first_.GetMerchantStock().GetSeed() != stockOne_);
    CHECK(SameStock(first_.GetMerchantStock(), second_.GetMerchantStock()));
    CHECK(first_.GetMerchantStock().GetBuyback().empty());
    CHECK(first_.GetWarden() == nullptr);

    first_.DebugEngageBoss();
    second_.DebugEngageBoss();
    CHECK(first_.GetWarden() != nullptr);
    CHECK(second_.GetWarden() != nullptr);
    CHECK_NEAR(first_.GetWarden()->m_MaxHealth, kWardenMaxHealth);
    CHECK_NEAR(second_.GetWarden()->m_MaxHealth, first_.GetWarden()->m_MaxHealth);
    CHECK(first_.GetWarden()->m_Kind == EntityKind::Warden);

    DescendNow(first_);
    CHECK(first_.GetFloorIndex() == 3);
    first_.DebugEngageBoss();
    CHECK_NEAR(first_.GetWarden()->m_MaxHealth, kWardenMaxHealth);

    Arena legacy_;
    legacy_.LoadDungeon(99, {}, true);
    CHECK(!legacy_.IsRunActive());
    CHECK(!legacy_.HasStaircase());
    CHECK(legacy_.GetDungeonSeed() == 99);
}

TEST(DWP1008_DeathEndsTheRunOnceAndStopsSimulation)
{
    Arena arena_;
    arena_.BeginRun(5);
    arena_.DebugSetPlayerPosition(arena_.GetMerchantPosition());
    CHECK(arena_.OpenService(ServiceKind::Merchant));
    arena_.SetInventoryOpen(true);
    arena_.DebugSetPlayerHealth(0.0f);
    CHECK(arena_.IsRunDeceased());
    CHECK(arena_.GetRunEndings() == 1);
    CHECK(!arena_.IsServiceOpen());
    CHECK(!arena_.IsInventoryOpen());
    CHECK(!arena_.IsDescentOpen());
    CHECK(arena_.IsPlayerDead());

    const Emerald::Vec2 player_ = arena_.GetPlayer().m_Body.Position;
    Emerald::Vec2 enemy_{};
    if (!arena_.GetEnemies().empty())
        enemy_ = arena_.GetEnemies()[0].m_Body.Position;
    const f32 survival_ = arena_.GetRunStatistics().SurvivalSeconds;
    PlayerCommand move_{};
    move_.Move = {1.0f, 0.0f};
    move_.LightAttack = true;
    for (int i_ = 0; i_ < 90; ++i_)
        arena_.Step(kFixedStep, move_);
    CHECK_NEAR(arena_.GetPlayer().m_Body.Position.x, player_.x);
    CHECK_NEAR(arena_.GetPlayer().m_Body.Position.y, player_.y);
    if (!arena_.GetEnemies().empty()) {
        CHECK_NEAR(arena_.GetEnemies()[0].m_Body.Position.x, enemy_.x);
        CHECK_NEAR(arena_.GetEnemies()[0].m_Body.Position.y, enemy_.y);
    }
    CHECK_NEAR(arena_.GetRunStatistics().SurvivalSeconds, survival_);
    arena_.DebugSetPlayerHealth(0.0f);
    arena_.DebugHurtPlayer(500.0f, arena_.GetPlayer().m_Body.Position);
    CHECK(arena_.GetRunEndings() == 1);
    CHECK(arena_.IsRunDeceased());

    Arena stairs_;
    stairs_.BeginRun(6);
    DefeatWarden(stairs_);
    OpenDescent(stairs_);
    stairs_.DebugSetPlayerHealth(0.0f);
    CHECK(stairs_.IsRunDeceased());
    CHECK(!stairs_.IsDescentOpen());
    CHECK(stairs_.GetRunEndings() == 1);
}

TEST(DWP1008_RunStatisticsMatchGameplay)
{
    Arena arena_;
    arena_.BeginRun(7);
    const f32 startWeight_ = arena_.GetPlayerWeight();
    CHECK_NEAR(arena_.GetRunStatistics().PeakCarriedWeight, startWeight_);
    CHECK(arena_.GetRunStatistics().FloorReached == 1);

    PlayerCommand idle_{};
    for (int i_ = 0; i_ < 120; ++i_)
        arena_.Step(kFixedStep, idle_);
    CHECK_NEAR_EPS(arena_.GetRunStatistics().SurvivalSeconds, 1.0f, 0.002f);
    CHECK(FormatSurvivalTime(arena_.GetRunStatistics().SurvivalSeconds) == "0m 1s");

    CHECK(!arena_.GetEnemies().empty());
    arena_.DebugKillEnemy(0);
    CHECK(arena_.GetRunStatistics().EnemiesDefeated == 1);
    CHECK(arena_.GetRunStatistics().BossesDefeated == 0);

    DefeatWarden(arena_);
    CHECK(arena_.GetRunStatistics().BossesDefeated == 1);
    CHECK(arena_.GetRunStatistics().EnemiesDefeated == 1);

    arena_.DebugSetPlayerPosition(arena_.GetMerchantPosition());
    CHECK(arena_.OpenService(ServiceKind::Merchant));
    arena_.DebugGivePlayerItem(ItemId::CoinSack);
    const ItemInstance sack_{ItemId::CoinSack};
    const f32 payout_ = TreasureMerchantPayout(sack_, arena_.GetInventory());
    CHECK(arena_.TryMerchantSell(sack_) == TradeResult::Ok);
    arena_.CloseService();
    CHECK_NEAR(arena_.GetRunStatistics().GoldEarned, payout_);
    CHECK_NEAR(arena_.GetRunStatistics().GoldRemaining, arena_.GetGold());
    CHECK_NEAR(arena_.GetGold(), payout_);

    const ItemInstance master_{ItemId::Axe, Craftsmanship::Masterwork};
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    arena_.SpawnGroundItem(master_, arena_.GetPlayer().m_Body.Position);
    PlayerCommand interact_{};
    interact_.Interact = true;
    arena_.Step(kFixedStep, interact_);
    CHECK(arena_.GetRunStatistics().MasterworkItemsDiscovered == 1);
    CHECK(arena_.GetRunStatistics().PeakCarriedWeight + 0.001f >= arena_.GetPlayerWeight());
    CHECK(arena_.GetRunStatistics().PeakCarriedWeight > startWeight_);

    const std::vector<std::string> summary_ = FormatRunSummaryLines(arena_.GetRunStatistics());
    CHECK(LinesContain(summary_, kRunTitle));
    CHECK(LinesContain(summary_, kRunEpitaph));
    CHECK(LinesContain(summary_, "Floor reached"));
    CHECK(LinesContain(summary_, "Begin New Run"));
    CHECK(LinesContain(summary_, "0m 1s"));

    DescendNow(arena_);
    CHECK(arena_.GetRunStatistics().FloorReached == 2);
    DefeatWarden(arena_);
    CHECK(arena_.GetRunStatistics().BossesDefeated == 2);
    arena_.DebugSetPlayerHealth(0.0f);
    CHECK(arena_.GetRunStatistics().FloorReached == 2);
    CHECK(arena_.GetRunStatistics().BossesDefeated == 2);
    CHECK_NEAR(arena_.GetRunStatistics().GoldRemaining, arena_.GetGold());
}

TEST(DWP1008_NewRunClearsStateAndDebugResetStaysSeparate)
{
    Arena arena_;
    arena_.BeginRun(12345);
    arena_.DebugKillEnemy(0);
    arena_.DebugSetGold(80.0f);
    arena_.DebugEquipPlayerItem(ItemInstance{ItemId::Axe, Craftsmanship::Masterwork});
    CHECK(arena_.GetRunStatistics().EnemiesDefeated == 1);
    CHECK(arena_.GetRunStatistics().MasterworkItemsDiscovered == 1);

    PlayerCommand reset_{};
    reset_.Reset = true;
    arena_.Step(kFixedStep, reset_);
    CHECK(arena_.IsRunActive());
    CHECK(arena_.GetRunSeed() == 12345);
    CHECK(arena_.GetFloorIndex() == 1);
    CHECK(arena_.GetFloorSeed() == DeriveFloorSeed(12345, 1));
    CHECK(arena_.GetRunStatistics().EnemiesDefeated == 1);
    CHECK(arena_.GetRunStatistics().MasterworkItemsDiscovered == 1);
    CHECK_NEAR(arena_.GetGold(), 0.0f);
    CHECK(!arena_.IsStaircaseUnlocked());
    CHECK(arena_.GetWarden() == nullptr);
    CHECK(arena_.GetInventory().GetPrimaryWeapon().Quality == Craftsmanship::Standard);
    CHECK(!arena_.IsRunDeceased());

    DefeatWarden(arena_);
    CHECK(CountGround(arena_, ItemId::WardenReliquary) >= 1);
    arena_.DebugSetPlayerHealth(0.0f);
    CHECK(arena_.IsRunDeceased());

    arena_.BeginRun(55);
    CHECK(arena_.IsRunActive());
    CHECK(!arena_.IsRunDeceased());
    CHECK(arena_.GetRunSeed() == 55);
    CHECK(arena_.GetFloorIndex() == 1);
    CHECK(arena_.GetFloorSeed() == DeriveFloorSeed(55, 1));
    CHECK(arena_.GetRunEndings() == 0);
    CHECK(arena_.GetRunStatistics().EnemiesDefeated == 0);
    CHECK(arena_.GetRunStatistics().BossesDefeated == 0);
    CHECK(arena_.GetRunStatistics().MasterworkItemsDiscovered == 0);
    CHECK_NEAR(arena_.GetRunStatistics().GoldEarned, 0.0f);
    CHECK_NEAR(arena_.GetRunStatistics().SurvivalSeconds, 0.0f);
    CHECK_NEAR(arena_.GetGold(), 0.0f);
    CHECK_NEAR(arena_.GetPlayer().m_Health, arena_.GetPlayer().m_MaxHealth);
    CHECK_NEAR(arena_.GetPlayer().m_Stamina, arena_.GetPlayer().m_MaxStamina);
    CHECK(arena_.GetInventory().GetArtifact().Empty());
    CHECK(arena_.GetInventory().GetPrimaryWeapon().Id == ItemId::Sword);
    CHECK(arena_.GetInventory().GetPrimaryWeapon().Quality == Craftsmanship::Standard);
    CHECK(CountGround(arena_, ItemId::WardenReliquary) == 0);
    CHECK(arena_.CountAbandonedBackpacks() == 0);
    CHECK(!arena_.IsStaircaseUnlocked());
    CHECK(arena_.HasStaircase());

    Arena fresh_;
    fresh_.BeginRun();
    CHECK(fresh_.IsRunActive());
    CHECK(fresh_.GetRunSeed() != 0);
    CHECK(fresh_.GetFloorIndex() == 1);
}

TEST(DWP1008_DescentAndSummaryNavigationFromKeyboardAndController)
{
    RunUiDeviceEdges keyboard_{};
    keyboard_.KeyRight = true;
    const RunUiInput keyRight_ = ReadRunUiInput(keyboard_);
    CHECK(keyRight_.Right);
    CHECK(!keyRight_.Confirm);

    RunUiDeviceEdges pad_{};
    pad_.PadRight = true;
    const RunUiInput padRight_ = ReadRunUiInput(pad_);
    CHECK(padRight_.Right);
    pad_ = {};
    pad_.PadConfirm = true;
    CHECK(ReadRunUiInput(pad_).Confirm);
    pad_ = {};
    pad_.PadCancel = true;
    CHECK(ReadRunUiInput(pad_).Cancel);
    keyboard_ = {};
    keyboard_.KeyConfirm = true;
    CHECK(ReadRunUiInput(keyboard_).Confirm);
    keyboard_ = {};
    keyboard_.KeyCancel = true;
    CHECK(ReadRunUiInput(keyboard_).Cancel);

    RunUiState descent_{};
    ResetRunUi(descent_);
    RunUiInput cancel_{};
    cancel_.Cancel = true;
    CHECK(ApplyRunUiInput(descent_, cancel_, RunUiMode::Descent) == RunUiAction::None);
    CHECK(!descent_.IgnoreCancel);

    RunUiInput right_ = keyRight_;
    CHECK(ApplyRunUiInput(descent_, right_, RunUiMode::Descent) == RunUiAction::None);
    CHECK(descent_.Index == 1);
    RunUiInput confirm_{};
    confirm_.Confirm = true;
    CHECK(ApplyRunUiInput(descent_, confirm_, RunUiMode::Descent) == RunUiAction::Descend);

    ResetRunUi(descent_);
    CHECK(ApplyRunUiInput(descent_, cancel_, RunUiMode::Descent) == RunUiAction::None);
    CHECK(ApplyRunUiInput(descent_, padRight_, RunUiMode::Descent) == RunUiAction::None);
    CHECK(descent_.Index == 1);
    RunUiInput left_{};
    left_.Left = true;
    CHECK(ApplyRunUiInput(descent_, left_, RunUiMode::Descent) == RunUiAction::None);
    CHECK(descent_.Index == 0);
    CHECK(ApplyRunUiInput(descent_, confirm_, RunUiMode::Descent) == RunUiAction::Stay);
    CHECK(ApplyRunUiInput(descent_, cancel_, RunUiMode::Descent) == RunUiAction::Stay);

    RunUiState summary_{};
    ResetRunUi(summary_);
    CHECK(ApplyRunUiInput(summary_, cancel_, RunUiMode::Summary) == RunUiAction::None);
    CHECK(ApplyRunUiInput(summary_, cancel_, RunUiMode::Summary) == RunUiAction::None);
    CHECK(summary_.Index == 0);
    CHECK(ApplyRunUiInput(summary_, confirm_, RunUiMode::Summary) == RunUiAction::BeginNewRun);

    RunUiState summaryPad_{};
    ResetRunUi(summaryPad_);
    RunUiInput padConfirm_{};
    padConfirm_.Confirm = true;
    CHECK(ApplyRunUiInput(summaryPad_, padConfirm_, RunUiMode::Summary) == RunUiAction::BeginNewRun);
}
