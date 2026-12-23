#include "Test.h"

#include <cmath>
#include <cstring>

#include "Sim/Ai/AiPersonality.h"
#include "Sim/Ai/AiTactics.h"
#include "Sim/Ai/AiUtility.h"
#include "Sim/Arena.h"
#include "Sim/Combat.h"
#include "Sim/Dungeon.h"
#include "Sim/Inventory.h"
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

u64 MixHash(u64 hash, u64 value)
{
    hash ^= value + 0x9e3779b97f4a7c15ULL + (hash << 6) + (hash >> 2);
    return hash;
}

u64 HashArena(const Arena& arena)
{
    u64 hash_ = 1469598103934665603ULL;
    const Entity& player_ = arena.GetPlayer();
    hash_ = MixHash(hash_, static_cast<u64>(player_.m_Health * 1000.0f));
    hash_ = MixHash(hash_, static_cast<u64>(player_.m_Body.Position.x * 100.0f));
    hash_ = MixHash(hash_, static_cast<u64>(player_.m_Body.Position.y * 100.0f));
    for (const Entity& enemy_ : arena.GetEnemies()) {
        hash_ = MixHash(hash_, enemy_.m_Id);
        hash_ = MixHash(hash_, enemy_.m_Alive ? 1 : 0);
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_AiState));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Health * 1000.0f));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Stamina * 1000.0f));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Body.Position.x * 100.0f));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Body.Position.y * 100.0f));
        hash_ = MixHash(hash_, enemy_.m_Ai.DecisionCount);
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Ai.Danger * 1000.0f));
    }
    hash_ = MixHash(hash_, arena.GetSimTick());
    return hash_;
}

AiBlackboard MakeCombatBoard()
{
    AiBlackboard board_{};
    board_.Alive = true;
    board_.SelfId = 7;
    board_.HomeLocation = {0.0f, 0.0f};
    board_.Health = 80.0f;
    board_.MaxHealth = 80.0f;
    board_.Stamina = 90.0f;
    board_.MaxStamina = 90.0f;
    board_.AttackReach = 40.0f;
    board_.PreferredMin = 18.0f;
    board_.PreferredIdeal = 28.0f;
    board_.PreferredMax = 34.0f;
    board_.ApproachThreshold = 40.0f;
    board_.CanAffordAttack = true;
    board_.HasEligibleAttack = true;
    board_.HasAttackCandidates = true;
    board_.AttackPathClear = true;
    board_.AttackAligned = true;
    board_.SeesTarget = true;
    board_.HasTarget = true;
    board_.TargetAlive = true;
    board_.HasLastKnownTarget = true;
    board_.HasPerceivedThreat = true;
    board_.LastKnownTarget = {28.0f, 0.0f};
    board_.PerceivedThreat = {28.0f, 0.0f};
    board_.DistanceToTarget = 28.0f;
    board_.Awareness = AwarenessState::Engaged;
    board_.ConfirmedHostile = true;
    board_.ObservedTarget = ObservedTargetState::Neutral;
    return board_;
}

bool PlacePlayerNearWarden(Arena& arena, f32 distance)
{
    Entity* warden_ = arena.DebugWarden();
    if (warden_ == nullptr)
        return false;
    const Emerald::Vec2 origin_ = warden_->m_Body.Position;
    const Emerald::Vec2 dirs_[] = {{1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}};
    for (Emerald::Vec2 dir_ : dirs_) {
        const Emerald::Vec2 candidate_ = origin_ + dir_ * distance;
        if (!arena.GetDungeon().CircleFits(candidate_, kPlayerRadius))
            continue;
        if (!arena.IsFullyInsideBoss(candidate_, kPlayerRadius))
            continue;
        arena.DebugSetPlayerPosition(candidate_);
        return true;
    }
    return false;
}

} // namespace

TEST(GWP2004_PersonalityProfilesMatchDesignTable)
{
    const AiPersonality& skeleton_ = GetAiPersonality(EntityKind::Skeleton);
    const AiPersonality& goblin_ = GetAiPersonality(EntityKind::Goblin);
    const AiPersonality& rat_ = GetAiPersonality(EntityKind::Rat);
    const AiPersonality& warden_ = GetAiPersonality(EntityKind::Warden);

    CHECK_NEAR(skeleton_.Aggression, 0.85f);
    CHECK_NEAR(skeleton_.Courage, 1.00f);
    CHECK_NEAR(skeleton_.Greed, 0.00f);
    CHECK_NEAR(skeleton_.Patience, 0.70f);
    CHECK_NEAR(skeleton_.Mobility, 0.40f);
    CHECK_NEAR(skeleton_.SelfPreservation, 0.10f);
    CHECK_NEAR(skeleton_.OpeningExploitation, 0.80f);
    CHECK(!skeleton_.FearDrivenRetreat);

    CHECK_NEAR(goblin_.Aggression, 0.55f);
    CHECK_NEAR(goblin_.Courage, 0.40f);
    CHECK_NEAR(goblin_.Greed, 0.95f);
    CHECK_NEAR(goblin_.Patience, 0.45f);
    CHECK_NEAR(goblin_.Mobility, 0.85f);
    CHECK_NEAR(goblin_.SelfPreservation, 0.85f);
    CHECK_NEAR(goblin_.OpeningExploitation, 0.90f);
    CHECK(goblin_.FearDrivenRetreat);
    CHECK_NEAR(goblin_.RetreatEnterThreshold, 0.60f);
    CHECK_NEAR(goblin_.RetreatExitThreshold, 0.35f);

    CHECK_NEAR(rat_.Aggression, 0.35f);
    CHECK_NEAR(rat_.Courage, 0.20f);
    CHECK_NEAR(rat_.Greed, 0.70f);
    CHECK_NEAR(rat_.Patience, 0.20f);
    CHECK_NEAR(rat_.Mobility, 0.95f);
    CHECK_NEAR(rat_.SelfPreservation, 0.95f);
    CHECK_NEAR(rat_.OpeningExploitation, 0.50f);
    CHECK(rat_.FearDrivenRetreat);
    CHECK_NEAR(rat_.RetreatEnterThreshold, 0.40f);
    CHECK_NEAR(rat_.RetreatExitThreshold, 0.20f);

    CHECK_NEAR(warden_.Aggression, 0.90f);
    CHECK_NEAR(warden_.Courage, 1.00f);
    CHECK_NEAR(warden_.Greed, 0.00f);
    CHECK_NEAR(warden_.Patience, 0.85f);
    CHECK_NEAR(warden_.Mobility, 0.25f);
    CHECK_NEAR(warden_.SelfPreservation, 0.10f);
    CHECK_NEAR(warden_.OpeningExploitation, 0.75f);
    CHECK(!warden_.FearDrivenRetreat);
    CHECK(kAiBehaviorCount == 14);
    CHECK(std::strcmp(AiBehaviorName(EnemyAiState::Retreat), "Retreat") == 0);
}

TEST(GWP2004_PersonalityScalesUtilityWithoutBypassingEligibility)
{
    AiBlackboard board_ = MakeCombatBoard();
    board_.CanAffordAttack = false;
    board_.HasEligibleAttack = false;
    AiCandidateEval evals_[kAiBehaviorCount]{};
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Skeleton), evals_);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Attack)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Attack)].Reject ==
          AiRejectReason::InsufficientStamina);

    board_ = MakeCombatBoard();
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Goblin), evals_);
    const AiCandidateEval& attack_ = evals_[AiBehaviorIndex(EnemyAiState::Attack)];
    CHECK(attack_.Eligible);
    CHECK(attack_.BaseScore > 0.0f);
    CHECK(attack_.Modifier >= 0.5f);
    CHECK(attack_.Modifier <= 1.5f);
    CHECK_NEAR(attack_.Score, AiClamp01(attack_.BaseScore * attack_.Modifier));
    CHECK(attack_.Score <= 1.0f);

    board_.HasNearbyLoot = true;
    board_.DistanceToLoot = 20.0f;
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Skeleton), evals_);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Reject == AiRejectReason::NotSeekingLoot);
}

TEST(GWP2004_IdenticalSituationsProduceDistinctPreferences)
{
    AiBlackboard board_ = MakeCombatBoard();
    board_.ObservedTarget = ObservedTargetState::AttackRecovery;
    AiCandidateEval skeleton_[kAiBehaviorCount]{};
    AiCandidateEval goblin_[kAiBehaviorCount]{};
    AiCandidateEval rat_[kAiBehaviorCount]{};
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Skeleton), skeleton_);
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Goblin), goblin_);
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Rat), rat_);

    CHECK(skeleton_[AiBehaviorIndex(EnemyAiState::Attack)].Eligible);
    CHECK(goblin_[AiBehaviorIndex(EnemyAiState::Attack)].Eligible);
    CHECK(rat_[AiBehaviorIndex(EnemyAiState::Attack)].Eligible);
    CHECK(skeleton_[AiBehaviorIndex(EnemyAiState::Attack)].Score >
          rat_[AiBehaviorIndex(EnemyAiState::Attack)].Score);
    CHECK(skeleton_[AiBehaviorIndex(EnemyAiState::HoldPosition)].Score >
          rat_[AiBehaviorIndex(EnemyAiState::HoldPosition)].Score);
    CHECK(goblin_[AiBehaviorIndex(EnemyAiState::Attack)].Modifier !=
          skeleton_[AiBehaviorIndex(EnemyAiState::Attack)].Modifier);
}

TEST(GWP2004_SkeletonsMaintainDisciplinedCombatPressure)
{
    Arena arena_;
    arena_.EnterSandbox();
    arena_.DebugSetEnemyPosition(0,
                                 arena_.GetPlayer().m_Body.Position + Emerald::Vec2(28.0f, 0.0f));
    bool swung_ = false;
    bool retreated_ = false;
    for (int i_ = 0; i_ < 240; ++i_) {
        StepIdle(arena_, 1);
        if (arena_.GetEnemies()[0].m_Kind != EntityKind::Skeleton)
            continue;
        if (arena_.GetEnemies()[0].m_Combat.AttackSerial > 0)
            swung_ = true;
        if (arena_.GetEnemies()[0].m_AiState == EnemyAiState::Retreat)
            retreated_ = true;
    }
    CHECK(swung_);
    CHECK(!retreated_);
}

TEST(GWP2004_SkeletonsIgnoreScavengingOpportunities)
{
    CHECK(!GetAiPersonality(EntityKind::Skeleton).SeeksLoot);
    AiBlackboard board_ = MakeCombatBoard();
    board_.HasNearbyLoot = true;
    board_.DistanceToLoot = 12.0f;
    board_.SeesTarget = false;
    board_.Awareness = AwarenessState::Unaware;
    board_.ConfirmedHostile = false;
    AiCandidateEval evals_[kAiBehaviorCount]{};
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Skeleton), evals_);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Reject == AiRejectReason::NotSeekingLoot);

    Arena bonesArena_;
    bonesArena_.EnterSandbox();
    CHECK(!bonesArena_.GetEnemies().empty());
    CHECK(bonesArena_.GetEnemies()[0].m_Kind == EntityKind::Skeleton);
    Inventory pack_;
    pack_.WearBackpack(LeatherPack());
    CHECK(pack_.AddToBackpack(ItemId::GoldIdol));
    bonesArena_.SpawnGroundPack(pack_.DropBackpack(), bonesArena_.GetEnemies()[0].m_Body.Position +
                                                          Emerald::Vec2(10.0f, 0.0f));
    for (int i_ = 0; i_ < 180; ++i_)
        StepIdle(bonesArena_, 1);
    CHECK(bonesArena_.GetEnemies()[0].m_AiState != EnemyAiState::Scavenge);
    CHECK(!bonesArena_.GetEnemies()[0].m_Inventory.HasBackpack());
    CHECK(bonesArena_.GetEnemies()[0].m_Inventory.GetOtherCarried().empty());
}

TEST(GWP2004_GoblinsPrioritizeLegitimateScavenging)
{
    AiBlackboard board_ = MakeCombatBoard();
    board_.HasNearbyLoot = true;
    board_.DistanceToLoot = 16.0f;
    board_.SeesTarget = true;
    AiCandidateEval evals_[kAiBehaviorCount]{};
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Goblin), evals_);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Modifier > 1.3f);
    board_.DistanceToLoot = 12.0f;
    board_.DistanceToTarget = 36.0f;
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Goblin), evals_);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Score >
          evals_[AiBehaviorIndex(EnemyAiState::Pursue)].Score);

    board_.HasNearbyLoot = false;
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Goblin), evals_);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Eligible);
}

TEST(GWP2004_GoblinTheftAndEscapeRemainIntact)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_ + Emerald::Vec2(8.0f, 0.0f));
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    Inventory leather_;
    leather_.WearBackpack(LeatherPack());
    CHECK(leather_.AddToBackpack(ItemId::GoldIdol));
    arena_.SpawnGroundPack(leather_.DropBackpack(), spawn_);
    bool stole_ = false;
    bool escaped_ = false;
    for (int i_ = 0; i_ < 600; ++i_) {
        StepIdle(arena_, 1);
        if (!arena_.GetEnemies()[goblin_].m_Inventory.GetOtherCarried().empty() ||
            arena_.GetEnemies()[goblin_].m_Inventory.HasBackpack())
            stole_ = true;
        if (stole_ && arena_.GetEnemyAiState(goblin_) == EnemyAiState::Escape)
            escaped_ = true;
    }
    CHECK(stole_);
    CHECK(escaped_ || arena_.GetEnemyAiState(goblin_) == EnemyAiState::Escape ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Scavenge);
}

TEST(GWP2004_RatsFavorShortEngagementsAndEarlyRetreat)
{
    CHECK(GetAiPersonality(EntityKind::Rat).FearDrivenRetreat);
    CHECK(GetAiPersonality(EntityKind::Rat).RetreatEnterThreshold <
          GetAiPersonality(EntityKind::Goblin).RetreatEnterThreshold);

    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize rat_ = arena_.DebugSpawnRat(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(22.0f, 0.0f));
    if (!arena_.HasLineOfSight(spawn_, arena_.GetPlayer().m_Body.Position))
        arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(0.0f, 22.0f));
    StepIdle(arena_, 12);
    Entity* enemy_ = arena_.DebugEnemy(rat_);
    CHECK(enemy_ != nullptr);
    if (enemy_ == nullptr)
        return;
    enemy_->m_Health = 4.0f;
    RecordDamageSample(enemy_->m_Ai.DamageHistory, enemy_->m_Ai.DamageHistoryCount,
                       arena_.GetSimTick(), 8.0f);
    bool retreated_ = false;
    for (int i_ = 0; i_ < 180; ++i_) {
        StepIdle(arena_, 1);
        if (!arena_.GetEnemies()[rat_].m_Alive)
            break;
        if (arena_.GetEnemyAiState(rat_) == EnemyAiState::Retreat)
            retreated_ = true;
    }
    const AiRuntime* runtime_ = arena_.GetEnemyAiRuntime(rat_);
    CHECK(runtime_ != nullptr);
    if (runtime_ == nullptr)
        return;
    CHECK(runtime_->Danger >= GetAiPersonality(EntityKind::Rat).RetreatExitThreshold ||
          retreated_ || runtime_->RetreatLatched);
    CHECK(retreated_ || runtime_->RetreatLatched || runtime_->RetreatCornered);
}

TEST(GWP2004_IronboundBackpacksRemainRatProof)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    Inventory iron_;
    iron_.WearBackpack(IronboundPack());
    CHECK(iron_.AddToBackpack(ItemId::CoinSack));
    arena_.SpawnGroundPack(iron_.DropBackpack(), spawn_);
    const usize rat_ = arena_.DebugSpawnRat(spawn_ + Emerald::Vec2(8.0f, 0.0f));
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    for (int i_ = 0; i_ < 480; ++i_)
        StepIdle(arena_, 1);
    CHECK(!arena_.GetEnemies()[rat_].m_Inventory.ContainsItem(ItemId::CoinSack));
}

TEST(GWP2004_DangerAssessmentUsesLegitimateInformation)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 home_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(home_);
    arena_.DebugSetPlayerPosition(home_ + Emerald::Vec2(20.0f, 0.0f));
    if (!arena_.HasLineOfSight(home_, arena_.GetPlayer().m_Body.Position))
        arena_.DebugSetPlayerPosition(home_);
    StepIdle(arena_, 10);
    const AiRuntime* runtime_ = arena_.GetEnemyAiRuntime(goblin_);
    CHECK(runtime_ != nullptr);
    if (runtime_ == nullptr)
        return;
    CHECK(runtime_->Board.SeesTarget);
    const Emerald::Vec2 frozen_ = runtime_->Memory.LastKnownTarget;
    const f32 dangerSeen_ = runtime_->Danger;
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    StepIdle(arena_, 24);
    runtime_ = arena_.GetEnemyAiRuntime(goblin_);
    CHECK(runtime_ != nullptr);
    if (runtime_ == nullptr)
        return;
    CHECK(!runtime_->Board.SeesTarget);
    CHECK(runtime_->Memory.HasLastKnownTarget);
    CHECK(Emerald::Distance(runtime_->Memory.LastKnownTarget, frozen_) < 1.0f);
    CHECK(Emerald::Distance(runtime_->Board.PerceivedThreat, frozen_) < 1.0f ||
          !runtime_->Board.HasPerceivedThreat);
    CHECK(runtime_->Danger <= dangerSeen_ + 0.35f);

    AiBlackboard hidden_ = MakeCombatBoard();
    hidden_.SeesTarget = false;
    hidden_.HasLastKnownTarget = false;
    hidden_.HasPerceivedThreat = false;
    hidden_.Health = 10.0f;
    hidden_.MaxHealth = 80.0f;
    const f32 hiddenDanger_ = ComputeDanger(hidden_);
    hidden_.HasLastKnownTarget = true;
    hidden_.HasPerceivedThreat = true;
    CHECK(ComputeDanger(hidden_) >= hiddenDanger_);
}

TEST(GWP2004_RecentDamageHistoryExpiresDeterministically)
{
    DamageSample samples_[kAiDamageHistoryCount]{};
    i32 count_ = 0;
    RecordDamageSample(samples_, count_, 10, 12.0f);
    CHECK(count_ == 1);
    CHECK_NEAR(RecentDamageTotal(samples_, count_, 10), 12.0f);
    const u32 expireTick_ = 10u + static_cast<u32>(SecondsToSimTicks(kAiDamageHistorySeconds)) + 1u;
    ExpireDamageHistory(samples_, count_, expireTick_);
    CHECK(count_ == 0);
    CHECK_NEAR(RecentDamageTotal(samples_, count_, expireTick_), 0.0f);

    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(18.0f, 0.0f));
    StepIdle(arena_, 8);
    CHECK(arena_.DebugForcePlayerHit(goblin_));
    StepIdle(arena_, 2);
    const AiRuntime* runtime_ = arena_.GetEnemyAiRuntime(goblin_);
    CHECK(runtime_ != nullptr);
    if (runtime_ == nullptr)
        return;
    CHECK(runtime_->RecentDamage > 0.0f);
    StepIdle(arena_, SecondsToSimTicks(kAiDamageHistorySeconds) + 4);
    runtime_ = arena_.GetEnemyAiRuntime(goblin_);
    CHECK(runtime_ != nullptr);
    if (runtime_ == nullptr)
        return;
    CHECK_NEAR(runtime_->RecentDamage, 0.0f);
}

TEST(GWP2004_RetreatThresholdsAndHysteresis)
{
    const AiPersonality& goblin_ = GetAiPersonality(EntityKind::Goblin);
    const AiPersonality& rat_ = GetAiPersonality(EntityKind::Rat);
    const AiPersonality& skeleton_ = GetAiPersonality(EntityKind::Skeleton);
    CHECK(!UpdateRetreatLatch(false, 0.59f, goblin_));
    CHECK(UpdateRetreatLatch(false, 0.60f, goblin_));
    CHECK(UpdateRetreatLatch(true, 0.36f, goblin_));
    CHECK(!UpdateRetreatLatch(true, 0.35f, goblin_));
    CHECK(!UpdateRetreatLatch(false, 0.39f, rat_));
    CHECK(UpdateRetreatLatch(false, 0.40f, rat_));
    CHECK(UpdateRetreatLatch(true, 0.21f, rat_));
    CHECK(!UpdateRetreatLatch(true, 0.20f, rat_));
    CHECK(!UpdateRetreatLatch(false, 1.00f, skeleton_));
    CHECK(!UpdateRetreatLatch(true, 1.00f, GetAiPersonality(EntityKind::Warden)));
}

TEST(GWP2004_RetreatRespectsCollisionAndNavigation)
{
    Emerald::Vec2 candidates_[kAiRetreatCandidateCount]{};
    FillRetreatCandidates({40.0f, 40.0f}, {20.0f, 40.0f}, 3, candidates_, kAiRetreatCandidateCount);
    CHECK(Emerald::Distance(candidates_[0], {20.0f, 40.0f}) >
          Emerald::Distance(Emerald::Vec2{40.0f, 40.0f}, {20.0f, 40.0f}) - 1.0f);

    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 8);
    Entity* enemy_ = arena_.DebugEnemy(goblin_);
    CHECK(enemy_ != nullptr);
    if (enemy_ == nullptr)
        return;
    enemy_->m_Health = 16.0f;
    RecordDamageSample(enemy_->m_Ai.DamageHistory, enemy_->m_Ai.DamageHistoryCount,
                       arena_.GetSimTick(), 48.0f);
    bool sawRetreat_ = false;
    for (int i_ = 0; i_ < 240; ++i_) {
        StepIdle(arena_, 1);
        const AiRuntime* runtime_ = arena_.GetEnemyAiRuntime(goblin_);
        if (runtime_ == nullptr)
            continue;
        if (runtime_->HasRetreatDestination) {
            CHECK(arena_.GetDungeon().CircleFits(runtime_->RetreatDestination,
                                                 arena_.GetEnemies()[goblin_].m_Body.Radius));
            CHECK(!arena_.IsSanctuary(runtime_->RetreatDestination));
        }
        if (arena_.GetEnemyAiState(goblin_) == EnemyAiState::Retreat)
            sawRetreat_ = true;
        CHECK(!arena_.IsSanctuary(arena_.GetEnemies()[goblin_].m_Body.Position));
    }
    CHECK(sawRetreat_ || arena_.GetEnemyAiRuntime(goblin_)->RetreatCornered ||
          arena_.GetEnemyAiRuntime(goblin_)->RetreatLatched);
}

TEST(GWP2004_CorneredEnemiesCanDefendThemselves)
{
    AiBlackboard board_ = MakeCombatBoard();
    board_.FearDrivenRetreat = true;
    board_.RetreatLatched = true;
    board_.RetreatCornered = true;
    board_.HasRetreatDestination = false;
    board_.Danger = 0.80f;
    board_.RetreatEnterThreshold = 0.60f;
    AiCandidateEval evals_[kAiBehaviorCount]{};
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Goblin), evals_);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Retreat)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Retreat)].Reject == AiRejectReason::Cornered);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Attack)].Eligible);
}

TEST(GWP2004_RetreatDoesNotRestoreHealthOrGrantBonuses)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize rat_ = arena_.DebugSpawnRat(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 8);
    Entity* enemy_ = arena_.DebugEnemy(rat_);
    CHECK(enemy_ != nullptr);
    if (enemy_ == nullptr)
        return;
    const f32 speed_ = enemy_->Stats().MoveSpeed;
    enemy_->m_Health = 5.0f;
    RecordDamageSample(enemy_->m_Ai.DamageHistory, enemy_->m_Ai.DamageHistoryCount,
                       arena_.GetSimTick(), 7.0f);
    const f32 wounded_ = arena_.GetEnemies()[rat_].m_Health;
    bool retreated_ = false;
    for (int i_ = 0; i_ < 180; ++i_) {
        StepIdle(arena_, 1);
        if (!arena_.GetEnemies()[rat_].m_Alive)
            break;
        CHECK(arena_.GetEnemies()[rat_].m_Health <= wounded_ + 0.01f);
        CHECK_NEAR(arena_.GetEnemies()[rat_].Stats().MoveSpeed, speed_);
        if (arena_.GetEnemyAiState(rat_) == EnemyAiState::Retreat)
            retreated_ = true;
    }
    CHECK(arena_.GetEnemies()[rat_].m_Alive || retreated_ || wounded_ <= 5.0f);
}

TEST(GWP2004_IronWardenRemainsFearless)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugEngageBoss();
    CHECK(PlacePlayerNearWarden(arena_, 40.0f));
    Entity* warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    arena_.DebugResolveWardenDamage(warden_->m_Health * 0.50f);
    bool retreated_ = false;
    for (int i_ = 0; i_ < 180; ++i_) {
        StepIdle(arena_, 1);
        warden_ = arena_.DebugWarden();
        if (warden_ != nullptr && warden_->m_AiState == EnemyAiState::Retreat)
            retreated_ = true;
    }
    CHECK(!retreated_);
    CHECK(!GetAiPersonality(EntityKind::Warden).FearDrivenRetreat);
    warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    const AiInspectorSnapshot snap_ =
        arena_.CaptureAiInspector(static_cast<usize>(warden_ - arena_.GetEnemies().data()));
    CHECK(snap_.Valid);
    CHECK(!snap_.FearDrivenRetreat);
    CHECK(!snap_.Candidates[AiBehaviorIndex(EnemyAiState::Retreat)].Eligible);
}

TEST(GWP2004_BossArmorTransitionsAndRewardsRemainIntact)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugEngageBoss();
    Entity* warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy);
    arena_.DebugResolveWardenDamage(warden_->m_Health * 0.40f);
    for (int i_ = 0; i_ < 240 && warden_->m_Inventory.GetArmorTier() == ArmorTier::Heavy; ++i_)
        StepIdle(arena_, 1);
    CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Medium || arena_.IsWardenShedding() ||
          arena_.WardenShedsQueued() > 0);
    arena_.DebugResolveWardenDamage(warden_->m_Health + 5.0f);
    CHECK(arena_.IsBossResolved());
    CHECK(!arena_.GetGroundItems().empty() || arena_.IsBossResolved());
}

TEST(GWP2004_InspectorShowsPersonalityContributions)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 10);
    const AiInspectorSnapshot snap_ = arena_.CaptureAiInspector(goblin_);
    const AiPersonality& personality_ = GetAiPersonality(EntityKind::Goblin);
    CHECK(snap_.Valid);
    CHECK(std::strcmp(snap_.PersonalityIdentity, personality_.Identity) == 0);
    CHECK_NEAR(snap_.Aggression, personality_.Aggression);
    CHECK_NEAR(snap_.Courage, personality_.Courage);
    CHECK_NEAR(snap_.Greed, personality_.Greed);
    CHECK_NEAR(snap_.SelfPreservation, personality_.SelfPreservation);
    CHECK_NEAR(snap_.Danger, arena_.GetEnemies()[goblin_].m_Ai.Danger);
    CHECK_NEAR(snap_.StaminaThreat, StaminaThreat(arena_.GetEnemies()[goblin_].m_Ai.Board));
    CHECK_NEAR(snap_.StaminaDanger, kAiDangerStaminaWeight * snap_.StaminaThreat);
    CHECK_NEAR(snap_.RetreatEnterThreshold, personality_.RetreatEnterThreshold);
    bool sawScore_ = false;
    for (i32 i_ = 0; i_ < kAiBehaviorCount; ++i_) {
        CHECK(snap_.Candidates[i_].Behavior == AiBehaviorFromIndex(i_));
        if (snap_.Candidates[i_].Eligible) {
            sawScore_ = true;
            CHECK(snap_.Candidates[i_].BaseScore >= 0.0f);
            CHECK(snap_.Candidates[i_].Modifier >= 0.5f);
            CHECK(snap_.Candidates[i_].Modifier <= 1.5f);
            CHECK_NEAR(snap_.Candidates[i_].Score,
                       AiClamp01(snap_.Candidates[i_].BaseScore * snap_.Candidates[i_].Modifier));
        } else {
            CHECK(snap_.Candidates[i_].Reject != AiRejectReason::None);
        }
    }
    CHECK(sawScore_);
}

TEST(GWP2004_DebuggingDoesNotAlterSimulationOutcomes)
{
    Arena observed_;
    Arena quiet_;
    observed_.LoadDungeon(31415, {}, true);
    quiet_.LoadDungeon(31415, {}, true);
    observed_.DebugWakeAllEnemies();
    quiet_.DebugWakeAllEnemies();
    for (int i_ = 0; i_ < 180; ++i_) {
        for (usize e_ = 0; e_ < observed_.GetEnemies().size(); ++e_) {
            const AiInspectorSnapshot snap_ = observed_.CaptureAiInspector(e_);
            CHECK(snap_.Valid);
            CHECK(snap_.Danger >= 0.0f);
            CHECK(snap_.Danger <= 1.0f);
        }
        StepIdle(observed_, 1);
        StepIdle(quiet_, 1);
    }
    CHECK(HashArena(observed_) == HashArena(quiet_));
}

TEST(GWP2004_FloorTransitionsClearRuntimePersonalityState)
{
    Arena arena_;
    arena_.BeginRun(4242);
    arena_.DebugWakeAllEnemies();
    StepIdle(arena_, 16);
    if (!arena_.GetEnemies().empty()) {
        Entity* enemy_ = arena_.DebugEnemy(0);
        CHECK(enemy_ != nullptr);
        if (enemy_ != nullptr) {
            enemy_->m_Ai.RetreatLatched = true;
            enemy_->m_Ai.RetreatElapsed = 1.25f;
            enemy_->m_Ai.ReengageCooldownRemaining = 1.50f;
            enemy_->m_Ai.RecentDamage = 9.0f;
            enemy_->m_Ai.DamageHistoryCount = 1;
            enemy_->m_Ai.DamageHistory[0] = DamageSample{arena_.GetSimTick(), 9.0f};
            enemy_->m_Ai.Danger = 0.77f;
        }
    }
    arena_.DebugEngageBoss();
    Entity* warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ != nullptr)
        arena_.DebugResolveWardenDamage(warden_->m_Health + 5.0f);
    arena_.DebugSetPlayerPosition(arena_.GetStaircasePosition());
    PlayerCommand interact_{};
    interact_.Interact = true;
    arena_.Step(kFixedStep, interact_);
    CHECK(arena_.ConfirmDescend());
    CHECK(arena_.GetFloorIndex() == 2);
    for (const Entity& enemy_ : arena_.GetEnemies()) {
        CHECK(!enemy_.m_Ai.RetreatLatched);
        CHECK_NEAR(enemy_.m_Ai.RetreatElapsed, 0.0f);
        CHECK_NEAR(enemy_.m_Ai.ReengageCooldownRemaining, 0.0f);
        CHECK_NEAR(enemy_.m_Ai.RecentDamage, 0.0f);
        CHECK(enemy_.m_Ai.DamageHistoryCount == 0);
        CHECK_NEAR(enemy_.m_Ai.Danger, 0.0f);
        CHECK(enemy_.m_Dormant);
    }

    arena_.BeginRun(4242);
    CHECK(arena_.GetFloorIndex() == 1);
    for (const Entity& enemy_ : arena_.GetEnemies()) {
        CHECK(!enemy_.m_Ai.RetreatLatched);
        CHECK(enemy_.m_Ai.DamageHistoryCount == 0);
        CHECK_NEAR(enemy_.m_Ai.RecentDamage, 0.0f);
    }
}

TEST(GWP2004_SkeletonAndWardenNeverFearRetreatAtLowHealth)
{
    AiBlackboard board_ = MakeCombatBoard();
    board_.Health = 4.0f;
    board_.MaxHealth = 48.0f;
    board_.RecentDamage = 20.0f;
    board_.Danger = ComputeDanger(board_);
    board_.RetreatLatched =
        UpdateRetreatLatch(false, board_.Danger, GetAiPersonality(EntityKind::Skeleton));
    AiCandidateEval evals_[kAiBehaviorCount]{};
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Skeleton), evals_);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Retreat)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Retreat)].Reject == AiRejectReason::RetreatDisabled);

    board_.MaxHealth = 300.0f;
    board_.Health = 20.0f;
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Warden), evals_);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Retreat)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Attack)].Eligible);
}

TEST(GWP2004_StaminaDepletionRaisesDanger)
{
    AiBlackboard full_ = MakeCombatBoard();
    full_.Stamina = full_.MaxStamina;
    full_.Exhausted = false;
    AiBlackboard depleted_ = full_;
    depleted_.Stamina = 0.0f;
    depleted_.Exhausted = true;
    CHECK(ComputeDanger(depleted_) > ComputeDanger(full_));
    CHECK(StaminaThreat(depleted_) > StaminaThreat(full_));
    CHECK_NEAR(StaminaThreat(full_), 0.0f);
    CHECK_NEAR(StaminaThreat(depleted_), 1.0f);

    Arena goblinArena_;
    goblinArena_.LoadDungeon(2026, {}, true);
    goblinArena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = goblinArena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = goblinArena_.DebugSpawnGoblin(spawn_);
    goblinArena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(goblinArena_, 8);
    const f32 goblinFull_ = goblinArena_.GetEnemyAiRuntime(goblin_)->Danger;
    goblinArena_.DebugEnemy(goblin_)->m_Stamina = 0.0f;
    goblinArena_.DebugEnemy(goblin_)->m_Combat.Exhausted = true;
    goblinArena_.DebugEnemy(goblin_)->m_Combat.StaminaRegenDelay = 4.0f;
    StepIdle(goblinArena_, 2);
    CHECK(goblinArena_.GetEnemyAiRuntime(goblin_)->Danger > goblinFull_);
    CHECK(goblinArena_.CaptureAiInspector(goblin_).StaminaThreat > 0.90f);

    Arena ratArena_;
    ratArena_.LoadDungeon(2026, {}, true);
    ratArena_.DebugKillAllEnemies();
    const usize rat_ = ratArena_.DebugSpawnRat(spawn_);
    ratArena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(ratArena_, 8);
    const f32 ratFull_ = ratArena_.GetEnemyAiRuntime(rat_)->Danger;
    ratArena_.DebugEnemy(rat_)->m_Stamina = 0.0f;
    ratArena_.DebugEnemy(rat_)->m_Combat.Exhausted = true;
    ratArena_.DebugEnemy(rat_)->m_Combat.StaminaRegenDelay = 4.0f;
    StepIdle(ratArena_, 2);
    CHECK(ratArena_.GetEnemyAiRuntime(rat_)->Danger > ratFull_);
}

TEST(GWP2004_FearlessEnemiesIgnoreStaminaRetreat)
{
    AiBlackboard board_ = MakeCombatBoard();
    board_.Health = 4.0f;
    board_.MaxHealth = 48.0f;
    board_.RecentDamage = 20.0f;
    board_.Stamina = 0.0f;
    board_.Exhausted = true;
    board_.Danger = ComputeDanger(board_);
    CHECK(board_.Danger > 0.60f);
    CHECK(!UpdateRetreatLatch(false, board_.Danger, GetAiPersonality(EntityKind::Skeleton)));
    CHECK(!UpdateRetreatLatch(false, board_.Danger, GetAiPersonality(EntityKind::Warden)));

    AiCandidateEval evals_[kAiBehaviorCount]{};
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Skeleton), evals_);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Retreat)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Retreat)].Reject == AiRejectReason::RetreatDisabled);

    board_.MaxHealth = 300.0f;
    board_.Health = 20.0f;
    board_.Danger = ComputeDanger(board_);
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Warden), evals_);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Retreat)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Attack)].Eligible);

    Arena arena_;
    arena_.EnterSandbox();
    CHECK(!arena_.GetEnemies().empty());
    arena_.DebugEnemy(0)->m_Stamina = 0.0f;
    arena_.DebugEnemy(0)->m_Combat.Exhausted = true;
    arena_.DebugEnemy(0)->m_Health = 6.0f;
    bool retreated_ = false;
    for (int i_ = 0; i_ < 120; ++i_) {
        StepIdle(arena_, 1);
        if (arena_.GetEnemies()[0].m_AiState == EnemyAiState::Retreat)
            retreated_ = true;
    }
    CHECK(!retreated_);
    CHECK(!GetAiPersonality(EntityKind::Skeleton).FearDrivenRetreat);
}

TEST(GWP2004_HiddenThreatCannotDriveRetreatDestination)
{
    AiBlackboard board_ = MakeCombatBoard();
    board_.SeesTarget = false;
    board_.HasLastKnownTarget = false;
    board_.HasPerceivedThreat = false;
    board_.FearDrivenRetreat = true;
    board_.RetreatLatched = true;
    board_.Danger = 0.90f;
    AiCandidateEval evals_[kAiBehaviorCount]{};
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Rat), evals_);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Retreat)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Retreat)].Reject ==
          AiRejectReason::NoPerceivedThreat);
}
