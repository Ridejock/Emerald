#include "Test.h"

#include <cmath>
#include <vector>

#include <Emerald/Math/Math.h>
#include <Emerald/Physics/Collision.h>

#include "Sim/Arena.h"
#include "Sim/Attacks.h"
#include "Sim/Combat.h"
#include "Sim/Items.h"
#include "Sim/Warden.h"

using namespace Graveweight;

namespace {

void StepIdle(Arena& arena, int ticks)
{
    PlayerCommand command_{};
    for (int i_ = 0; i_ < ticks; ++i_)
        arena.Step(kFixedStep, command_);
}

void StepMove(Arena& arena, Emerald::Vec2 wish)
{
    PlayerCommand command_{};
    command_.Move = wish;
    arena.Step(kFixedStep, command_);
}

f32 Ratio(const Entity& warden)
{
    return warden.m_Health / warden.m_MaxHealth;
}

// Largest health whose ratio is still <= limit. One ulp higher is above the limit.
f32 InclusiveHealth(f32 maxHealth, f32 limit)
{
    f32 health_ = maxHealth * limit;
    while (health_ / maxHealth > limit)
        health_ = std::nextafter(health_, 0.0f);
    while (true) {
        const f32 up_ = std::nextafter(health_, maxHealth * 2.0f);
        if (up_ / maxHealth > limit)
            break;
        health_ = up_;
    }
    return health_;
}

bool PlacePlayerInBand(Arena& arena, f32 minDistance, f32 maxDistance)
{
    Entity* warden_ = arena.DebugWarden();
    if (warden_ == nullptr)
        return false;
    const Emerald::Vec2 origin_ = warden_->m_Body.Position;
    const Emerald::Vec2 dirs_[] = {{1.0f, 0.0f},  {-1.0f, 0.0f}, {0.0f, 1.0f},  {0.0f, -1.0f},
                                   {0.7f, 0.7f},  {-0.7f, 0.7f}, {0.7f, -0.7f}, {-0.7f, -0.7f}};
    for (f32 distance_ = minDistance + 4.0f; distance_ <= maxDistance - 2.0f; distance_ += 6.0f) {
        for (Emerald::Vec2 dir_ : dirs_) {
            const Emerald::Vec2 candidate_ = origin_ + Emerald::Normalize(dir_) * distance_;
            if (!arena.GetDungeon().CircleFits(candidate_, kPlayerRadius))
                continue;
            if (!arena.IsFullyInsideBoss(candidate_, kPlayerRadius))
                continue;
            arena.DebugSetPlayerPosition(candidate_);
            const f32 landed_ =
                Emerald::Distance(arena.GetPlayer().m_Body.Position, origin_);
            if (landed_ > minDistance && landed_ <= maxDistance &&
                arena.IsFullyInsideBoss(arena.GetPlayer().m_Body.Position, kPlayerRadius))
                return true;
        }
    }
    return false;
}

usize WardenIndex(const Arena& arena)
{
    for (usize i_ = 0; i_ < arena.GetEnemies().size(); ++i_) {
        if (arena.GetEnemies()[i_].m_Kind == EntityKind::Warden)
            return i_;
    }
    return arena.GetEnemies().size();
}

struct PackSnap {
    Emerald::Vec2 Position{};
    BackpackKind Kind = BackpackKind::Leather;
    std::vector<ItemInstance> Contents;
};

std::vector<PackSnap> SnapPacks(const Arena& arena)
{
    std::vector<PackSnap> snaps_;
    for (const GroundPack& pack_ : arena.GetGroundPacks()) {
        if (!pack_.Alive)
            continue;
        PackSnap snap_{};
        snap_.Position = pack_.Position;
        snap_.Kind = pack_.Pack.Spec.Kind;
        snap_.Contents = pack_.Pack.Contents;
        snaps_.push_back(snap_);
    }
    return snaps_;
}

void CheckPacksUnchanged(const std::vector<PackSnap>& before, const Arena& arena)
{
    const std::vector<PackSnap> after_ = SnapPacks(arena);
    CHECK(after_.size() == before.size());
    std::vector<u8> used_(after_.size(), 0);
    for (const PackSnap& want_ : before) {
        bool found_ = false;
        for (usize i_ = 0; i_ < after_.size(); ++i_) {
            if (used_[i_] != 0)
                continue;
            if (after_[i_].Kind != want_.Kind || after_[i_].Contents != want_.Contents)
                continue;
            if (Emerald::Distance(after_[i_].Position, want_.Position) > 0.01f)
                continue;
            used_[i_] = 1;
            found_ = true;
            break;
        }
        CHECK(found_);
    }
}

i32 CountGround(const Arena& arena, ItemId id, Craftsmanship quality)
{
    i32 count_ = 0;
    for (const GroundItem& item_ : arena.GetGroundItems()) {
        if (item_.Alive && item_.Item.Id == id && item_.Item.Quality == quality)
            ++count_;
    }
    return count_;
}

void CheckRewardsOnce(const Arena& arena)
{
    CHECK(CountGround(arena, ItemId::Warhammer, Craftsmanship::Masterwork) == 1);
    CHECK(CountGround(arena, ItemId::WardenReliquary, Craftsmanship::Standard) == 1);
    const ItemInstance hammer_{ItemId::Warhammer, Craftsmanship::Masterwork};
    const ItemInstance relic_{ItemId::WardenReliquary};
    CHECK_NEAR(InstanceWeight(hammer_), GetItem(ItemId::Warhammer).Weight * 1.15f);
    CHECK_NEAR(InstanceDamageBonus(hammer_), GetItem(ItemId::Warhammer).DamageBonus * 1.30f);
    CHECK(GetItem(ItemId::Warhammer).DamageMul == 1.0f);
    CHECK(GetItem(ItemId::Warhammer).AttackTimingMul == 1.0f);
    CHECK_NEAR(InstanceWeight(relic_), 35.0f);
    CHECK_NEAR(InstanceSaleValue(relic_), 250.0f);
    CHECK(IsTreasure(ItemId::WardenReliquary));
    CHECK(!arena.GetInventory().ContainsItem(hammer_));
    CHECK(!arena.GetInventory().ContainsItem(relic_));
    for (const GroundItem& item_ : arena.GetGroundItems()) {
        if (!item_.Alive)
            continue;
        if (item_.Item == hammer_ || item_.Item == relic_)
            CHECK(arena.FindRoomAt(item_.Position) == arena.GetDungeon().GetBossRoom());
    }
}

Hitbox TelegraphHitbox(const WardenTelegraph& telegraph)
{
    Hitbox hitbox_{};
    hitbox_.Origin = telegraph.Origin;
    hitbox_.Facing = telegraph.Facing;
    hitbox_.Shape = telegraph.Shape;
    hitbox_.Reach = telegraph.Reach;
    hitbox_.ArcDot = telegraph.ArcDot;
    hitbox_.CapsuleWidth = telegraph.CapsuleWidth;
    hitbox_.ImpactRadius = telegraph.ImpactRadius;
    hitbox_.ImpactOffset = telegraph.ImpactOffset;
    return hitbox_;
}

void CheckTelegraphMatchesAttack(const Arena& arena)
{
    const Entity* warden_ = arena.GetWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    const WardenTelegraph telegraph_ = arena.GetWardenTelegraph();
    CHECK(telegraph_.Visible);
    const AttackDef& attack_ = warden_->m_Combat.CurrentAttack;
    CHECK(telegraph_.Attack == attack_.Id);
    CHECK(telegraph_.Shape == attack_.Shape);
    const f32 expectedDuration_ =
        telegraph_.Phase == ActionPhase::Startup ? attack_.Windup : attack_.Active;
    CHECK_NEAR(telegraph_.PhaseDuration, expectedDuration_);
    const Hitbox preview_ = TelegraphHitbox(telegraph_);
    const Hitbox live_ = MakeHitbox(warden_->m_Body.Position, warden_->m_Body.Facing, attack_);
    const Emerald::Vec2 samples_[] = {{0.0f, 0.0f},   {20.0f, 0.0f},  {70.0f, 0.0f}, {40.0f, 30.0f},
                                      {-30.0f, 10.0f}, {90.0f, -20.0f}, {16.0f, 16.0f}};
    for (Emerald::Vec2 sample_ : samples_) {
        const Emerald::Vec2 point_ = warden_->m_Body.Position + sample_;
        CHECK(HitboxHits(preview_, point_, kPlayerRadius) == HitboxHits(live_, point_, kPlayerRadius));
    }
}

struct BossSnapshot {
    f32 Health = 0.0f;
    f32 Stamina = 0.0f;
    ArmorTier Armor = ArmorTier::None;
    bool Sealed = false;
    bool Resolved = false;
    int Plates = 0;
    std::vector<BossEvent> Events;
    std::vector<Emerald::Vec2> RewardPositions;
    std::vector<ItemInstance> Rewards;
};

BossSnapshot CaptureBoss(const Arena& arena)
{
    BossSnapshot snap_{};
    if (const Entity* warden_ = arena.GetWarden()) {
        snap_.Health = warden_->m_Health;
        snap_.Stamina = warden_->m_Stamina;
        snap_.Armor = warden_->m_Inventory.GetArmorTier();
    }
    snap_.Sealed = arena.IsBossSealed();
    snap_.Resolved = arena.IsBossResolved();
    snap_.Plates = static_cast<int>(arena.GetShedPlates().size());
    snap_.Events = arena.GetBossEvents();
    for (const GroundItem& item_ : arena.GetGroundItems()) {
        if (!item_.Alive)
            continue;
        if (item_.Item.Id == ItemId::WardenReliquary ||
            (item_.Item.Id == ItemId::Warhammer && item_.Item.Quality == Craftsmanship::Masterwork)) {
            snap_.RewardPositions.push_back(item_.Position);
            snap_.Rewards.push_back(item_.Item);
        }
    }
    return snap_;
}

} // namespace

TEST(DWP1007_ThresholdsAreInclusiveAndDoubleCrossShedsInOrder)
{
    {
        Arena above_;
        above_.LoadDungeon(2026, {}, true);
        above_.DebugEngageBoss();
        Entity* warden_ = above_.DebugWarden();
        CHECK(warden_ != nullptr);
        if (warden_ == nullptr)
            return;
        const f32 max_ = warden_->m_MaxHealth;
        const f32 at66_ = InclusiveHealth(max_, kWardenStageTwoRatio);
        const f32 over66_ = std::nextafter(at66_, max_ * 2.0f);
        CHECK(at66_ / max_ <= kWardenStageTwoRatio);
        CHECK(over66_ / max_ > kWardenStageTwoRatio);
        above_.DebugResolveWardenDamage(max_ - over66_);
        CHECK(Ratio(*warden_) > kWardenStageTwoRatio);
        CHECK(above_.WardenShedsQueued() == 0);
        CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy);

        Arena at_;
        at_.LoadDungeon(2026, {}, true);
        at_.DebugEngageBoss();
        warden_ = at_.DebugWarden();
        CHECK(warden_ != nullptr);
        if (warden_ == nullptr)
            return;
        at_.DebugResolveWardenDamage(warden_->m_MaxHealth - at66_);
        CHECK(Ratio(*warden_) <= kWardenStageTwoRatio);
        CHECK(Ratio(*warden_) > kWardenStageThreeRatio);
        CHECK(at_.WardenShedsQueued() == 1);
        CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy);
        const BossHudState earlyHud_ = at_.GetBossHud();
        CHECK(earlyHud_.Visible);
        CHECK(earlyHud_.Armor == ArmorTier::Heavy);
        CHECK(earlyHud_.Health / earlyHud_.MaxHealth <= kWardenStageTwoRatio);

        for (int i_ = 0; i_ < 160 && warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy; ++i_)
            StepIdle(at_, 1);
        CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Medium);
        CHECK(at_.GetAppliedSheds().size() == 1);
        CHECK(at_.GetAppliedSheds().front() == ArmorTier::Medium);
        CHECK(at_.WardenShedsQueued() == 0);
        CHECK(at_.GetBossHud().Armor == ArmorTier::Medium);

        const f32 at33_ = InclusiveHealth(warden_->m_MaxHealth, kWardenStageThreeRatio);
        const f32 over33_ = std::nextafter(at33_, warden_->m_MaxHealth * 2.0f);
        const f32 health_ = warden_->m_Health;
        at_.DebugResolveWardenDamage(health_ - over33_);
        CHECK(Ratio(*warden_) > kWardenStageThreeRatio);
        CHECK(at_.WardenShedsQueued() == 0);
        at_.DebugResolveWardenDamage(warden_->m_Health - at33_);
        CHECK(Ratio(*warden_) <= kWardenStageThreeRatio);
        CHECK(at_.WardenShedsQueued() == 1);
        CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Medium);
    }

    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugEngageBoss();
    Entity* warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    const u32 serial_ = warden_->m_Combat.AttackSerial;
    const i32 itemsBefore_ = static_cast<i32>(arena_.GetGroundItems().size());
    const f32 at33_ = InclusiveHealth(warden_->m_MaxHealth, kWardenStageThreeRatio);
    arena_.DebugResolveWardenDamage(warden_->m_Health - at33_);
    CHECK(Ratio(*warden_) <= kWardenStageThreeRatio);
    CHECK(arena_.WardenShedsQueued() == 2);
    CHECK(warden_->m_Alive);

    bool sawAttack_ = false;
    for (int i_ = 0; i_ < 360 && arena_.GetAppliedSheds().size() < 2; ++i_) {
        StepIdle(arena_, 1);
        const ActionPhase phase_ = warden_->m_Combat.Phase;
        if (phase_ == ActionPhase::Startup || phase_ == ActionPhase::Active ||
            phase_ == ActionPhase::Recovery)
            sawAttack_ = true;
    }
    CHECK(!sawAttack_);
    CHECK(warden_->m_Combat.AttackSerial == serial_);
    CHECK(arena_.GetAppliedSheds().size() == 2);
    CHECK(arena_.GetAppliedSheds()[0] == ArmorTier::Medium);
    CHECK(arena_.GetAppliedSheds()[1] == ArmorTier::Light);
    CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Light);
    CHECK(arena_.GetShedPlates().size() == 2);
    CHECK(static_cast<i32>(arena_.GetGroundItems().size()) == itemsBefore_);
    CHECK(!arena_.IsBossResolved());
}

TEST(DWP1007_LethalDamageCancelsShedAndDoesNotRepeatRewards)
{
    Arena wound_;
    wound_.LoadDungeon(2026, {}, true);
    wound_.DebugEngageBoss();
    CHECK(PlacePlayerInBand(wound_, kWardenCleaveRange, kWardenSlamRange));
    Entity* warden_ = wound_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    warden_->m_Body.Facing = Emerald::Normalize(wound_.GetPlayer().m_Body.Position -
                                                warden_->m_Body.Position);
    warden_->m_Combat.StaminaRegenDelay = 2.0f;
    for (int i_ = 0; i_ < 160 && warden_->m_Combat.Phase != ActionPhase::Startup; ++i_)
        StepIdle(wound_, 1);
    CHECK(warden_->m_Combat.Phase == ActionPhase::Startup);
    const f32 at50_ = warden_->m_MaxHealth * 0.50f;
    wound_.DebugResolveWardenDamage(warden_->m_Health - at50_);
    CHECK(wound_.WardenShedsQueued() == 1);
    CHECK(!wound_.IsWardenShedding());
    CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy);

    const f32 playerHp_ = wound_.GetPlayer().m_Health;
    wound_.DebugResolveWardenDamage(warden_->m_Health);
    CHECK(!warden_->m_Alive);
    CHECK(wound_.IsBossResolved());
    CHECK(!wound_.IsBossSealed());
    CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy);
    CHECK(wound_.GetAppliedSheds().empty());
    CHECK(wound_.GetShedPlates().empty());
    CheckRewardsOnce(wound_);
    StepIdle(wound_, 240);
    CHECK_NEAR(wound_.GetPlayer().m_Health, playerHp_);
    CheckRewardsOnce(wound_);
    wound_.DebugKillAllEnemies();
    CheckRewardsOnce(wound_);

    Arena active_;
    active_.LoadDungeon(2026, {}, true);
    active_.DebugEngageBoss();
    CHECK(PlacePlayerInBand(active_, kWardenCleaveRange, kWardenSlamRange));
    Entity* live_ = active_.DebugWarden();
    CHECK(live_ != nullptr);
    if (live_ == nullptr)
        return;
    live_->m_Body.Facing = SafeFacing(active_.GetPlayer().m_Body.Position - live_->m_Body.Position);
    live_->m_Combat.CurrentAttack = ScaledWardenMove(*live_, WardenMove::Overhead);
    live_->m_Combat.Phase = ActionPhase::Active;
    live_->m_Combat.PhaseTime = live_->m_Combat.CurrentAttack.Active;
    live_->m_Combat.HitTargets.clear();
    const f32 beforeHit_ = active_.GetPlayer().m_Health;
    StepIdle(active_, 1);
    CHECK(active_.GetPlayer().m_Health < beforeHit_);

    Arena canceled_;
    canceled_.LoadDungeon(2026, {}, true);
    canceled_.DebugEngageBoss();
    CHECK(PlacePlayerInBand(canceled_, kWardenCleaveRange, kWardenSlamRange));
    Entity* doomed_ = canceled_.DebugWarden();
    CHECK(doomed_ != nullptr);
    if (doomed_ == nullptr)
        return;
    doomed_->m_Body.Facing =
        SafeFacing(canceled_.GetPlayer().m_Body.Position - doomed_->m_Body.Position);
    doomed_->m_Combat.CurrentAttack = ScaledWardenMove(*doomed_, WardenMove::Overhead);
    doomed_->m_Combat.Phase = ActionPhase::Active;
    doomed_->m_Combat.PhaseTime = doomed_->m_Combat.CurrentAttack.Active;
    doomed_->m_Combat.HitTargets.clear();
    const f32 safeHp_ = canceled_.GetPlayer().m_Health;
    canceled_.DebugResolveWardenDamage(doomed_->m_Health);
    StepIdle(canceled_, 180);
    CHECK_NEAR(canceled_.GetPlayer().m_Health, safeHp_);
    CheckRewardsOnce(canceled_);

    Arena mid_;
    mid_.LoadDungeon(2026, {}, true);
    mid_.DebugEngageBoss();
    Entity* shedding_ = mid_.DebugWarden();
    CHECK(shedding_ != nullptr);
    if (shedding_ == nullptr)
        return;
    const f32 half_ = shedding_->m_MaxHealth * 0.50f;
    mid_.DebugResolveWardenDamage(shedding_->m_Health - half_);
    StepIdle(mid_, 12);
    CHECK(mid_.IsWardenShedding());
    CHECK(shedding_->m_Inventory.GetArmorTier() == ArmorTier::Heavy);
    mid_.DebugResolveWardenDamage(shedding_->m_Health);
    CHECK(shedding_->m_Inventory.GetArmorTier() == ArmorTier::Heavy);
    CHECK(mid_.GetAppliedSheds().empty());
    StepIdle(mid_, 200);
    CHECK(shedding_->m_Inventory.GetArmorTier() == ArmorTier::Heavy);
    CheckRewardsOnce(mid_);
}

TEST(DWP1007_ShedLoadImprovesSpeedAndRegenWithoutResettingStamina)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugEngageBoss();
    Entity* warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;

    const f32 frame_ = warden_->m_Weight.FrameWeight;
    const f32 timing_ = warden_->m_AttackTimingMultiplier;
    const f32 hammer_ = InstanceWeight(warden_->m_Inventory.GetEquipped(EquipSlot::Weapon));
    CHECK_NEAR(frame_, 20.0f);
    CHECK_NEAR(timing_, 1.0f);
    CHECK_NEAR(hammer_, GetItem(ItemId::Warhammer).Weight);
    CHECK(warden_->m_Inventory.GetEquipped(EquipSlot::Weapon).Quality == Craftsmanship::Standard);

    auto snap_ = [](const Entity& warden) {
        return warden.Stats();
    };
    const WeightStats heavy_ = snap_(*warden_);
    CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy);
    CHECK(heavy_.Tier == WeightTier::Overloaded);
    CHECK_NEAR(warden_->CurrentWeight(), 80.0f);
    CHECK_NEAR(warden_->m_Inventory.ArmorRating(), GetItem(ItemId::HeavyArmor).Armor);
    CHECK_NEAR(warden_->m_MaxPoise, warden_->m_BasePoise + GetItem(ItemId::HeavyArmor).PoiseBonus);
    CHECK_NEAR(warden_->EffectiveAttackTimingScale(), GetItem(ItemId::HeavyArmor).AttackTimingMul);
    CHECK_NEAR(heavy_.MoveSpeed, StatsForLoad(warden_->CurrentWeight(), warden_->CarryCapacity()).MoveSpeed);
    CHECK_NEAR(heavy_.StaminaRegenMul,
               StatsForLoad(warden_->CurrentWeight(), warden_->CarryCapacity()).StaminaRegenMul);
    CHECK_NEAR(WardenMoveStaminaCost(*warden_, WardenMove::Overhead), 45.0f * heavy_.StaminaCostMul);
    CHECK_NEAR(WardenMoveStaminaCost(*warden_, WardenMove::Cleave), 25.0f * heavy_.StaminaCostMul);
    CHECK_NEAR(WardenMoveStaminaCost(*warden_, WardenMove::Lunge), 35.0f * heavy_.StaminaCostMul);
    const AttackDef heavySlam_ = ScaledWardenMove(*warden_, WardenMove::Overhead);
    CHECK_NEAR(heavySlam_.Windup, 1.00f * heavy_.AttackWindupMul);
    CHECK_NEAR(heavySlam_.Active, 0.18f);
    CHECK_NEAR(heavySlam_.Recovery, 1.20f * heavy_.AttackRecoveryMul);

    warden_->m_Stamina = 17.0f;
    warden_->m_Combat.StaminaRegenDelay = 5.0f;
    warden_->m_Combat.Exhausted = false;
    const f32 at50_ = warden_->m_MaxHealth * 0.50f;
    arena_.DebugResolveWardenDamage(warden_->m_Health - at50_);
    const f32 staminaBefore_ = warden_->m_Stamina;
    const f32 delayBefore_ = warden_->m_Combat.StaminaRegenDelay;
    for (int i_ = 0; i_ < 200 && warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy; ++i_)
        StepIdle(arena_, 1);
    CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Medium);
    CHECK_NEAR(warden_->m_Stamina, staminaBefore_);
    CHECK(warden_->m_Combat.StaminaRegenDelay > 1.0f);
    CHECK(warden_->m_Combat.StaminaRegenDelay < delayBefore_);
    CHECK(!warden_->m_Combat.Exhausted);
    CHECK_NEAR(warden_->m_Weight.FrameWeight, frame_);
    CHECK_NEAR(warden_->m_AttackTimingMultiplier, timing_);
    CHECK_NEAR(InstanceWeight(warden_->m_Inventory.GetEquipped(EquipSlot::Weapon)), hammer_);

    const WeightStats medium_ = snap_(*warden_);
    CHECK(medium_.Tier == WeightTier::Heavy);
    CHECK(medium_.Tier != WeightTier::Medium);
    CHECK(warden_->CurrentWeight() < 80.0f);
    CHECK(medium_.MoveSpeed > heavy_.MoveSpeed);
    CHECK(medium_.StaminaRegenMul > heavy_.StaminaRegenMul);
    CHECK_NEAR(warden_->m_Inventory.ArmorRating(), GetItem(ItemId::MediumArmor).Armor);
    CHECK_NEAR(warden_->m_MaxPoise, warden_->m_BasePoise + GetItem(ItemId::MediumArmor).PoiseBonus);
    CHECK_NEAR(warden_->EffectiveAttackTimingScale(), GetItem(ItemId::MediumArmor).AttackTimingMul);
    CHECK_NEAR(warden_->m_Inventory.ArmorKnockbackResist(), GetItem(ItemId::MediumArmor).KnockbackResist);
    CHECK_NEAR(warden_->m_Inventory.ArmorBlockChipResist(), GetItem(ItemId::MediumArmor).BlockChipResist);
    const AttackDef mediumSlam_ = ScaledWardenMove(*warden_, WardenMove::Overhead);
    CHECK(mediumSlam_.Windup < heavySlam_.Windup);
    CHECK_NEAR(mediumSlam_.Active, heavySlam_.Active);

    warden_->m_Stamina = 0.0f;
    warden_->m_Combat.Exhausted = true;
    warden_->m_Combat.StaminaRegenDelay = 4.0f;
    const f32 at20_ = warden_->m_MaxHealth * 0.20f;
    arena_.DebugResolveWardenDamage(warden_->m_Health - at20_);
    for (int i_ = 0; i_ < 200 && warden_->m_Inventory.GetArmorTier() != ArmorTier::Light; ++i_)
        StepIdle(arena_, 1);
    CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Light);
    CHECK_NEAR(warden_->m_Stamina, 0.0f);
    CHECK(warden_->m_Combat.Exhausted);
    CHECK(warden_->m_Combat.StaminaRegenDelay > 1.0f);
    CHECK_NEAR(warden_->m_Weight.FrameWeight, frame_);
    CHECK_NEAR(warden_->m_AttackTimingMultiplier, timing_);

    const WeightStats light_ = snap_(*warden_);
    CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Light);
    CHECK(light_.Tier == WeightTier::Heavy);
    CHECK(light_.Tier != WeightTier::Light);
    CHECK(warden_->CurrentWeight() < 66.0f);
    CHECK(light_.MoveSpeed > medium_.MoveSpeed);
    CHECK(light_.StaminaRegenMul > medium_.StaminaRegenMul);
    CHECK_NEAR(warden_->m_Inventory.ArmorRating(), GetItem(ItemId::LightArmor).Armor);
    CHECK_NEAR(warden_->m_MaxPoise, warden_->m_BasePoise + GetItem(ItemId::LightArmor).PoiseBonus);
    CHECK_NEAR(warden_->EffectiveAttackTimingScale(), 1.0f);
    CHECK_NEAR(light_.StaminaCostMul, medium_.StaminaCostMul);
    const AttackDef lightSlam_ = ScaledWardenMove(*warden_, WardenMove::Overhead);
    CHECK_NEAR(lightSlam_.Windup, 1.00f);
    CHECK_NEAR(lightSlam_.Recovery, 1.20f);
    CHECK_NEAR(lightSlam_.Active, 0.18f);
    CHECK(lightSlam_.Windup < mediumSlam_.Windup);
}

TEST(DWP1007_RecoveryWaitsPastHalfWhenTheAttackCostsMore)
{
    Arena slam_;
    slam_.LoadDungeon(2026, {}, true);
    slam_.DebugEngageBoss();
    CHECK(PlacePlayerInBand(slam_, kWardenCleaveRange, kWardenSlamRange));
    Entity* warden_ = slam_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    warden_->m_Body.Facing = Emerald::Normalize(slam_.GetPlayer().m_Body.Position -
                                                warden_->m_Body.Position);
    slam_.DebugSetWardenStamina(10.0f);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    for (int i_ = 0; i_ < 90 && !warden_->m_Ai.Board.SeesTarget; ++i_)
        StepIdle(slam_, 1);
    warden_ = slam_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    const Emerald::Vec2 parked_ = warden_->m_Body.Position;
    slam_.DebugSetWardenStamina(10.0f);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    StepIdle(slam_, 8);
    CHECK(slam_.IsWardenRecovering());
    CHECK(warden_->m_Combat.Phase == ActionPhase::Idle);
    CHECK(warden_->m_Combat.AttackSerial == 0);
    CHECK_NEAR(warden_->m_Stamina, 10.0f);
    CHECK(Emerald::Distance(warden_->m_Body.Position, parked_) < 6.0f);
    CHECK(slam_.GetWardenIntendedMove() == WardenMove::Overhead);

    const f32 slamCost_ = WardenMoveStaminaCost(*warden_, WardenMove::Overhead);
    CHECK(slamCost_ > warden_->m_MaxStamina * kWardenResumeStaminaFraction);
    slam_.DebugSetWardenStamina(warden_->m_MaxStamina * kWardenResumeStaminaFraction);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    StepIdle(slam_, 6);
    CHECK(slam_.IsWardenRecovering());
    CHECK(warden_->m_Combat.AttackSerial == 0);
    CHECK(warden_->m_Combat.Phase == ActionPhase::Idle);

    slam_.DebugSetWardenStamina(slamCost_);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    const f32 before_ = warden_->m_Stamina;
    StepIdle(slam_, 1);
    CHECK(warden_->m_Combat.Phase == ActionPhase::Startup);
    CHECK(warden_->m_Combat.CurrentAttack.Id == AttackId::WardenOverhead);
    CHECK(warden_->m_Combat.AttackSerial == 1);
    CHECK_NEAR(before_ - warden_->m_Stamina, slamCost_);
    CHECK(!slam_.IsWardenRecovering());
    CheckTelegraphMatchesAttack(slam_);
    const Emerald::Vec2 locked_ = warden_->m_Body.Facing;
    slam_.DebugSetPlayerPosition(warden_->m_Body.Position + Emerald::Vec2{0.0f, 80.0f});
    StepIdle(slam_, 10);
    CHECK(Emerald::Distance(warden_->m_Body.Facing, locked_) < 0.001f);
    CHECK(warden_->m_Combat.AttackSerial == 1);
    CHECK_NEAR(warden_->m_Stamina, before_ - slamCost_);

    Arena cleave_;
    cleave_.LoadDungeon(2026, {}, true);
    cleave_.DebugEngageBoss();
    CHECK(PlacePlayerInBand(cleave_, 0.0f, kWardenCleaveRange));
    warden_ = cleave_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    warden_->m_Body.Facing = Emerald::Normalize(cleave_.GetPlayer().m_Body.Position -
                                                warden_->m_Body.Position);
    cleave_.DebugSetWardenStamina(0.0f);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    for (int i_ = 0; i_ < 90 && !warden_->m_Ai.Board.SeesTarget; ++i_)
        StepIdle(cleave_, 1);
    warden_ = cleave_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    const f32 cleaveCost_ = WardenMoveStaminaCost(*warden_, WardenMove::Cleave);
    CHECK(cleaveCost_ < warden_->m_MaxStamina * kWardenResumeStaminaFraction);
    cleave_.DebugSetWardenStamina(0.0f);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    StepIdle(cleave_, 4);
    CHECK(cleave_.IsWardenRecovering());
    CHECK(warden_->m_Combat.AttackSerial == 0);
    cleave_.DebugSetWardenStamina(cleaveCost_ + 4.0f);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    CHECK(warden_->m_Stamina < warden_->m_MaxStamina * kWardenResumeStaminaFraction);
    StepIdle(cleave_, 6);
    CHECK(cleave_.IsWardenRecovering());
    CHECK(cleave_.GetWardenIntendedMove() == WardenMove::Cleave);
    CHECK(warden_->m_Combat.AttackSerial == 0);

    cleave_.DebugSetWardenStamina(warden_->m_MaxStamina * kWardenResumeStaminaFraction);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    const f32 cleaveBefore_ = warden_->m_Stamina;
    StepIdle(cleave_, 1);
    CHECK(warden_->m_Combat.Phase == ActionPhase::Startup);
    CHECK(warden_->m_Combat.CurrentAttack.Id == AttackId::WardenCleave);
    CHECK_NEAR(cleaveBefore_ - warden_->m_Stamina, cleaveCost_);
    CheckTelegraphMatchesAttack(cleave_);

    Arena lunge_;
    lunge_.LoadDungeon(2026, {}, true);
    lunge_.DebugEngageBoss();
    CHECK(PlacePlayerInBand(lunge_, kWardenSlamRange, kWardenLungeRange));
    warden_ = lunge_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    warden_->m_Body.Facing = Emerald::Normalize(lunge_.GetPlayer().m_Body.Position -
                                                warden_->m_Body.Position);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    for (int i_ = 0; i_ < 240; ++i_) {
        if (warden_->m_Combat.CurrentAttack.Id == AttackId::WardenLunge &&
            warden_->m_Combat.Phase == ActionPhase::Startup)
            break;
        StepIdle(lunge_, 1);
        warden_ = lunge_.DebugWarden();
        if (warden_ == nullptr)
            break;
    }
    CHECK(warden_->m_Combat.CurrentAttack.Id == AttackId::WardenLunge);
    CHECK(warden_->m_Combat.Phase == ActionPhase::Startup);
    const Emerald::Vec2 lungeFacing_ = warden_->m_Body.Facing;
    const Emerald::Vec2 lungeStart_ = warden_->m_Body.Position;
    lunge_.DebugSetPlayerPosition(lungeStart_ + Emerald::Vec2{-200.0f, 160.0f});
    StepIdle(lunge_, 20);
    CHECK(Emerald::Distance(warden_->m_Body.Facing, lungeFacing_) < 0.001f);
    CHECK(Emerald::Distance(warden_->m_Body.Position, lungeStart_) > 8.0f);
    CHECK(lunge_.GetDungeon().CircleFits(warden_->m_Body.Position, warden_->m_Body.Radius) ||
          lunge_.IsFullyInsideBoss(warden_->m_Body.Position, warden_->m_Body.Radius));
}

TEST(DWP1007_FullCrossingSealsTheGateAndLeavesPacksUntouched)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 boss_ = floor_.GetBossRoom();
    CHECK(!floor_.GetRooms()[static_cast<usize>(boss_)].Neighbors.empty());
    const i32 neighbor_ = floor_.GetRooms()[static_cast<usize>(boss_)].Neighbors.front();

    Emerald::Vec2 doorCenter_{};
    bool foundDoor_ = false;
    for (i32 y_ = 0; y_ < floor_.GetHeight() && !foundDoor_; ++y_) {
        for (i32 x_ = 0; x_ < floor_.GetWidth(); ++x_) {
            if (!arena_.IsBossEntranceTile(x_, y_))
                continue;
            const Emerald::Vec2 center_ = floor_.TileCenter(x_, y_);
            if (!floor_.CircleFits(center_, kPlayerRadius))
                continue;
            doorCenter_ = center_;
            foundDoor_ = true;
            break;
        }
    }
    CHECK(foundDoor_);
    if (!foundDoor_)
        return;

    Inventory inside_;
    inside_.WearBackpack(LeatherPack());
    CHECK(inside_.AddToBackpack(ItemId::CoinSack));
    CHECK(inside_.AddToBackpack(ItemId::Draught));
    arena_.SpawnGroundPack(inside_.DropBackpack(), floor_.GetBossSpawn());
    Inventory outside_;
    outside_.WearBackpack(IronboundPack());
    CHECK(outside_.AddToBackpack(ItemId::JeweledCrown));
    arena_.SpawnGroundPack(outside_.DropBackpack(), floor_.GetRooms()[static_cast<usize>(neighbor_)].Spawn);
    StepIdle(arena_, 4);
    const std::vector<PackSnap> packs_ = SnapPacks(arena_);
    CHECK(packs_.size() >= 2);

    arena_.DebugSetPlayerPosition(doorCenter_);
    StepIdle(arena_, 6);
    CHECK(!arena_.IsBossEngaged());
    CHECK(!arena_.IsBossSealed());
    CHECK(!arena_.IsFullyInsideBoss(arena_.GetPlayer().m_Body.Position, kPlayerRadius));
    CheckPacksUnchanged(packs_, arena_);

    const Emerald::Aabb& firstDoor_ = arena_.GetBossEntrance().front();
    const Emerald::Vec2 into_ =
        SafeFacing(floor_.GetBossSpawn() - firstDoor_.GetCenter());
    const Emerald::Vec2 touching_ =
        firstDoor_.GetCenter() + into_ * (floor_.GetTileSize() * 0.5f + kPlayerRadius);
    arena_.DebugSetPlayerPosition(touching_);
    if (!arena_.IsFullyInsideBoss(arena_.GetPlayer().m_Body.Position, kPlayerRadius)) {
        StepIdle(arena_, 4);
        CHECK(!arena_.IsBossSealed());
    }

    arena_.DebugSetPlayerPosition(doorCenter_);
    bool sealed_ = false;
    for (int i_ = 0; i_ < 900 && !sealed_; ++i_) {
        const Emerald::Vec2 delta_ = floor_.GetBossSpawn() - arena_.GetPlayer().m_Body.Position;
        if (Emerald::LengthSquared(delta_) < 1.0f)
            break;
        StepMove(arena_, Emerald::Normalize(delta_));
        sealed_ = arena_.IsBossSealed();
    }
    CHECK(sealed_);
    CHECK(arena_.IsBossEngaged());
    CHECK(arena_.ShouldWarnBossSeal() == false);
    const Emerald::Vec2 insidePos_ = arena_.GetPlayer().m_Body.Position;
    CHECK(arena_.IsFullyInsideBoss(insidePos_, kPlayerRadius));
    for (const Emerald::Aabb& gate_ : arena_.GetBossGates())
        CHECK(!Emerald::Overlaps(Emerald::Circle{insidePos_, kPlayerRadius}, gate_));
    CheckPacksUnchanged(packs_, arena_);

    const Emerald::Vec2 outsidePos_ =
        doorCenter_ + SafeFacing(floor_.GetRooms()[static_cast<usize>(neighbor_)].Spawn - doorCenter_) *
                          (kPlayerRadius + floor_.GetTileSize());
    arena_.DebugSetPlayerPosition(outsidePos_);
    for (int i_ = 0; i_ < 40 && arena_.IsFullyInsideBoss(arena_.GetPlayer().m_Body.Position, kPlayerRadius);
         ++i_) {
        const Emerald::Vec2 away_ =
            SafeFacing(floor_.GetRooms()[static_cast<usize>(neighbor_)].Spawn -
                                arena_.GetPlayer().m_Body.Position);
        StepMove(arena_, away_);
    }
    CHECK(!arena_.IsFullyInsideBoss(arena_.GetPlayer().m_Body.Position, kPlayerRadius));
    const Emerald::Vec2 blockedOutside_ = arena_.GetPlayer().m_Body.Position;
    for (int i_ = 0; i_ < 180; ++i_) {
        const Emerald::Vec2 inward_ =
            SafeFacing(floor_.GetBossSpawn() - arena_.GetPlayer().m_Body.Position);
        StepMove(arena_, inward_);
        CHECK(!arena_.IsFullyInsideBoss(arena_.GetPlayer().m_Body.Position, kPlayerRadius));
    }

    arena_.DebugSetPlayerPosition(insidePos_);
    for (int i_ = 0; i_ < 180; ++i_) {
        const Emerald::Vec2 outward_ =
            SafeFacing(blockedOutside_ - arena_.GetPlayer().m_Body.Position);
        StepMove(arena_, outward_);
        CHECK(arena_.IsFullyInsideBoss(arena_.GetPlayer().m_Body.Position, kPlayerRadius));
    }

    arena_.DebugSetPlayerPosition(blockedOutside_);
    const usize wardenIndex_ = WardenIndex(arena_);
    CHECK(wardenIndex_ < arena_.GetEnemies().size());
    const f32 wardenHp_ = arena_.GetEnemies()[wardenIndex_].m_Health;
    CHECK(!arena_.DebugForcePlayerHit(wardenIndex_));
    CHECK_NEAR(arena_.GetEnemies()[wardenIndex_].m_Health, wardenHp_);

    Entity* warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    warden_->m_Body.Facing =
        SafeFacing(arena_.GetPlayer().m_Body.Position - warden_->m_Body.Position);
    warden_->m_Combat.CurrentAttack = ScaledWardenMove(*warden_, WardenMove::Cleave);
    warden_->m_Combat.CurrentAttack.Reach = 400.0f;
    warden_->m_Combat.Phase = ActionPhase::Active;
    warden_->m_Combat.PhaseTime = 1.0f;
    warden_->m_Combat.HitTargets.clear();
    const f32 playerHp_ = arena_.GetPlayer().m_Health;
    StepIdle(arena_, 3);
    CHECK_NEAR(arena_.GetPlayer().m_Health, playerHp_);

    arena_.DebugKillEnemy(wardenIndex_);
    CHECK(arena_.IsBossResolved());
    CHECK(!arena_.IsBossSealed());
    StepIdle(arena_, 12);
    CheckPacksUnchanged(packs_, arena_);
    CheckRewardsOnce(arena_);
}

TEST(DWP1007_HudDebrisAndRewardsReplay)
{
    auto run_ = []() {
        Arena arena_;
        arena_.LoadDungeon(2026, {}, true);
        arena_.DebugEngageBoss();
        Entity* warden_ = arena_.DebugWarden();
        const f32 chunk_ = warden_->m_MaxHealth * 0.40f;
        arena_.DebugResolveWardenDamage(chunk_);
        const BossHudState lagged_ = arena_.GetBossHud();
        CHECK(lagged_.Visible);
        CHECK(lagged_.Armor == ArmorTier::Heavy);
        CHECK(lagged_.Health / lagged_.MaxHealth <= kWardenStageTwoRatio);
        CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy);
        for (int i_ = 0; i_ < 160 && warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy; ++i_)
            StepIdle(arena_, 1);
        CHECK(arena_.GetBossHud().Armor == ArmorTier::Medium);
        CHECK(arena_.GetShedPlates().size() == 1);
        const i32 groundBefore_ = static_cast<i32>(arena_.GetGroundItems().size());
        StepIdle(arena_, 20);
        CHECK(static_cast<i32>(arena_.GetGroundItems().size()) == groundBefore_);
        arena_.DebugSetPlayerPosition(arena_.GetShedPlates().front().Position);
        PlayerCommand take_{};
        take_.Interact = true;
        arena_.Step(kFixedStep, take_);
        CHECK(!arena_.GetInventory().ContainsItem(ItemId::HeavyArmor));
        CHECK(!arena_.GetInventory().ContainsItem(ItemId::MediumArmor));
        CHECK(static_cast<i32>(arena_.GetGroundItems().size()) == groundBefore_);

        arena_.DebugResolveWardenDamage(warden_->m_Health);
        CheckRewardsOnce(arena_);
        CHECK(!arena_.IsBossSealed());
        StepIdle(arena_, 20);
        CheckRewardsOnce(arena_);
        return CaptureBoss(arena_);
    };

    const BossSnapshot first_ = run_();
    const BossSnapshot second_ = run_();
    CHECK(first_.Resolved);
    CHECK(!first_.Sealed);
    CHECK(first_.Armor == second_.Armor);
    CHECK_NEAR(first_.Health, second_.Health);
    CHECK(first_.Plates == second_.Plates);
    CHECK(first_.Events.size() == second_.Events.size());
    CHECK(first_.Rewards.size() == second_.Rewards.size());
    CHECK(first_.Rewards.size() == 2);
    for (usize i_ = 0; i_ < first_.Events.size(); ++i_) {
        CHECK(first_.Events[i_].Kind == second_.Events[i_].Kind);
        CHECK(first_.Events[i_].Item == second_.Events[i_].Item);
        CHECK(first_.Events[i_].Quality == second_.Events[i_].Quality);
        CHECK(first_.Events[i_].Armor == second_.Events[i_].Armor);
        CHECK(Emerald::Distance(first_.Events[i_].Position, second_.Events[i_].Position) < 0.01f);
    }
    for (usize i_ = 0; i_ < first_.Rewards.size(); ++i_) {
        CHECK(first_.Rewards[i_] == second_.Rewards[i_]);
        CHECK(Emerald::Distance(first_.RewardPositions[i_], second_.RewardPositions[i_]) < 0.01f);
    }
}
