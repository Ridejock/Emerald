#include "Test.h"

#include <cmath>
#include <cstring>

#include "Sim/Ai/AiPersonality.h"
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
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_LostTargetTicks));
    }
    hash_ = MixHash(hash_, arena.GetSimTick());
    return hash_;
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

AiBlackboard MakeBoard()
{
    AiBlackboard board_{};
    board_.Alive = true;
    board_.SelfId = 3;
    board_.HomeLocation = {0.0f, 0.0f};
    board_.Health = 80.0f;
    board_.MaxHealth = 80.0f;
    board_.Stamina = 90.0f;
    board_.MaxStamina = 90.0f;
    board_.AttackReach = 40.0f;
    board_.CanAffordAttack = true;
    board_.DistanceToHome = 0.0f;
    return board_;
}

} // namespace

TEST(GWP2001_SharedDecisionArchitectureExists)
{
    const AiPersonality& goblin_ = GetAiPersonality(EntityKind::Goblin);
    const AiPersonality& skeleton_ = GetAiPersonality(EntityKind::Skeleton);
    const AiPersonality& rat_ = GetAiPersonality(EntityKind::Rat);
    const AiPersonality& warden_ = GetAiPersonality(EntityKind::Warden);
    CHECK(goblin_.SeeksLoot);
    CHECK(!skeleton_.SeeksLoot);
    CHECK(rat_.SeeksLoot);
    CHECK(warden_.RecoversAtHalfStamina);
    CHECK(std::strcmp(AiBehaviorName(EnemyAiState::Recovery), "Recovery") == 0);
    CHECK(kAiDecisionTicks == 12);
    CHECK_NEAR(kAiDecisionInterval, 0.10f);
    CHECK_NEAR(kAiCommitSeconds, 0.30f);
    CHECK_NEAR(kAiSwitchAdvantage, 0.15f);
}

TEST(GWP2001_IndependentBlackboardStatePerEnemy)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize a_ = arena_.DebugSpawnGoblin(spawn_);
    const usize b_ = arena_.DebugSpawnGoblin(spawn_ + Emerald::Vec2(80.0f, 0.0f));
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(20.0f, 0.0f));
    if (!arena_.HasLineOfSight(arena_.GetEnemies()[a_].m_Body.Position,
                               arena_.GetPlayer().m_Body.Position))
        arena_.DebugSetPlayerPosition(spawn_);
    arena_.DebugEnemy(a_)->m_Body.Facing = Emerald::Normalize(
        arena_.GetPlayer().m_Body.Position - arena_.GetEnemies()[a_].m_Body.Position);
    StepIdle(arena_, 4);

    const AiRuntime* runtimeA_ = arena_.GetEnemyAiRuntime(a_);
    const AiRuntime* runtimeB_ = arena_.GetEnemyAiRuntime(b_);
    CHECK(runtimeA_ != nullptr);
    CHECK(runtimeB_ != nullptr);
    if (runtimeA_ == nullptr || runtimeB_ == nullptr)
        return;
    CHECK(runtimeA_ != runtimeB_);
    CHECK(runtimeA_->Board.SelfId == arena_.GetEnemies()[a_].m_Id);
    CHECK(runtimeB_->Board.SelfId == arena_.GetEnemies()[b_].m_Id);
    CHECK(runtimeA_->Board.SelfId != runtimeB_->Board.SelfId);
    CHECK(runtimeA_->Board.SeesTarget);
    CHECK(!runtimeB_->Board.SeesTarget ||
          Emerald::Distance(arena_.GetEnemies()[b_].m_Body.Position,
                            arena_.GetPlayer().m_Body.Position) <=
              static_cast<f32>(kDetectTiles) * arena_.GetDungeon().GetTileSize());
    CHECK_NEAR(runtimeA_->Board.Health, arena_.GetEnemies()[a_].m_Health);
    CHECK_NEAR(runtimeB_->Board.Health, arena_.GetEnemies()[b_].m_Health);
}

TEST(GWP2001_UtilityEligibilityAndNormalizedScores)
{
    AiBlackboard board_ = MakeBoard();
    board_.SeesTarget = true;
    board_.HasTarget = true;
    board_.TargetAlive = true;
    board_.DistanceToTarget = 80.0f;
    AiCandidateEval evals_[kAiBehaviorCount]{};
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Goblin), evals_);

    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Pursue)].Eligible);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Attack)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Attack)].Reject == AiRejectReason::OutOfRange);
    CHECK(!evals_[AiBehaviorIndex(EnemyAiState::Escape)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Escape)].Reject == AiRejectReason::NotCarryingLoot);
    for (i32 i_ = 0; i_ < kAiBehaviorCount; ++i_) {
        if (evals_[i_].Eligible) {
            CHECK(evals_[i_].Score >= 0.0f);
            CHECK(evals_[i_].Score <= 1.0f);
        } else {
            CHECK(evals_[i_].Score == 0.0f);
            CHECK(evals_[i_].Reject != AiRejectReason::None);
        }
    }

    board_.DistanceToTarget = 20.0f;
    EvaluateAiBehaviors(board_, GetAiPersonality(EntityKind::Goblin), evals_);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Attack)].Eligible);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Attack)].Score > 0.0f);
    CHECK(evals_[AiBehaviorIndex(EnemyAiState::Attack)].Score <= 1.0f);
}

TEST(GWP2001_DeterministicSelectionAndTieBreak)
{
    AiCandidateEval evals_[kAiBehaviorCount]{};
    for (i32 i_ = 0; i_ < kAiBehaviorCount; ++i_) {
        evals_[i_].Behavior = AiBehaviorFromIndex(i_);
        evals_[i_].Eligible = false;
        evals_[i_].Score = 0.0f;
        evals_[i_].Reject = AiRejectReason::NoTarget;
    }
    evals_[AiBehaviorIndex(EnemyAiState::Pursue)].Eligible = true;
    evals_[AiBehaviorIndex(EnemyAiState::Pursue)].Score = 0.70f;
    evals_[AiBehaviorIndex(EnemyAiState::Alert)].Eligible = true;
    evals_[AiBehaviorIndex(EnemyAiState::Alert)].Score = 0.70f;

    AiRuntime runtime_{};
    ResetAiRuntime(runtime_, 4);
    runtime_.Behavior = EnemyAiState::Idle;
    runtime_.CommitmentRemaining = 0.0f;
    AiBlackboard board_ = MakeBoard();
    const EnemyAiState first_ = SelectAiBehavior(board_, runtime_, evals_, false, true);
    const EnemyAiState second_ = SelectAiBehavior(board_, runtime_, evals_, false, true);
    CHECK(first_ == second_);
    CHECK(first_ == EnemyAiState::Alert);

    Arena a_;
    Arena b_;
    a_.LoadDungeon(1234, {}, true);
    b_.LoadDungeon(1234, {}, true);
    a_.DebugWakeAllEnemies();
    b_.DebugWakeAllEnemies();
    StepIdle(a_, 90);
    StepIdle(b_, 90);
    CHECK(HashArena(a_) == HashArena(b_));
}

TEST(GWP2001_BehaviorCommitmentPreventsOscillation)
{
    AiCandidateEval evals_[kAiBehaviorCount]{};
    for (i32 i_ = 0; i_ < kAiBehaviorCount; ++i_) {
        evals_[i_].Behavior = AiBehaviorFromIndex(i_);
        evals_[i_].Eligible = true;
        evals_[i_].Reject = AiRejectReason::None;
        evals_[i_].Score = 0.20f;
    }
    evals_[AiBehaviorIndex(EnemyAiState::Pursue)].Score = 0.70f;
    evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Score = 0.80f;

    AiRuntime runtime_{};
    ResetAiRuntime(runtime_, 2);
    runtime_.Behavior = EnemyAiState::Pursue;
    runtime_.CommitmentRemaining = 0.20f;
    AiBlackboard board_ = MakeBoard();
    board_.SeesTarget = false;
    board_.HasNearbyLoot = true;
    CHECK(SelectAiBehavior(board_, runtime_, evals_, true, false) == EnemyAiState::Pursue);

    runtime_.CommitmentRemaining = 0.0f;
    evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Score = 0.80f;
    evals_[AiBehaviorIndex(EnemyAiState::Pursue)].Score = 0.70f;
    CHECK(SelectAiBehavior(board_, runtime_, evals_, true, false) == EnemyAiState::Pursue);

    evals_[AiBehaviorIndex(EnemyAiState::Scavenge)].Score = 0.90f;
    CHECK(SelectAiBehavior(board_, runtime_, evals_, true, false) == EnemyAiState::Scavenge);
}

TEST(GWP2001_CommittedCombatActionsAreNotInterrupted)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugEngageBoss();
    CHECK(PlacePlayerNearWarden(arena_, 40.0f));
    Entity* warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;

    bool started_ = false;
    for (int i_ = 0; i_ < 240; ++i_) {
        StepIdle(arena_, 1);
        warden_ = arena_.DebugWarden();
        if (warden_ != nullptr && warden_->m_Combat.Phase == ActionPhase::Startup) {
            started_ = true;
            break;
        }
    }
    CHECK(started_);
    if (!started_ || warden_ == nullptr)
        return;
    const u32 serial_ = warden_->m_Combat.AttackSerial;
    const AttackId attack_ = warden_->m_Combat.CurrentAttack.Id;
    arena_.DebugSetPlayerPosition(warden_->m_Body.Position + Emerald::Vec2(90.0f, 0.0f));
    StepIdle(arena_, 4);
    warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    CHECK(warden_->m_Combat.AttackSerial == serial_);
    CHECK(warden_->m_Combat.CurrentAttack.Id == attack_);
    CHECK(warden_->m_Combat.Phase == ActionPhase::Startup ||
          warden_->m_Combat.Phase == ActionPhase::Active ||
          warden_->m_Combat.Phase == ActionPhase::Recovery);
    CHECK(warden_->m_AiState == EnemyAiState::Attack);
}

TEST(GWP2001_InvalidTargetsAreHandledSafely)
{
    Arena arena_;
    arena_.LoadDungeon(21, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(24.0f, 0.0f));
    StepIdle(arena_, 4);
    Entity* enemy_ = arena_.DebugEnemy(goblin_);
    CHECK(enemy_ != nullptr);
    if (enemy_ == nullptr)
        return;
    enemy_->m_Ai.Board.TargetId = 9999;
    enemy_->m_Ai.Board.HasTarget = true;
    enemy_->m_Ai.Board.TargetAlive = true;
    enemy_->m_HasLastKnownPlayer = true;
    enemy_->m_LastKnownPlayer = spawn_;
    arena_.DebugSetPlayerHealth(0.0f);
    StepIdle(arena_, 8);
    enemy_ = arena_.DebugEnemy(goblin_);
    CHECK(enemy_ != nullptr);
    if (enemy_ == nullptr)
        return;
    CHECK(enemy_->m_Alive);
    CHECK(!enemy_->m_Ai.Board.SeesTarget);
    CHECK(enemy_->m_Ai.Board.TargetId != 9999 || !enemy_->m_Ai.Board.HasTarget);
    CHECK(arena_.GetEnemyAiRuntime(99) == nullptr);
    CHECK(!arena_.CaptureAiInspector(99).Valid);
}

TEST(GWP2001_DecisionSchedulingIsDeterministic)
{
    Arena a_;
    Arena b_;
    a_.LoadDungeon(77, {}, true);
    b_.LoadDungeon(77, {}, true);
    CHECK(a_.GetEnemies().size() == b_.GetEnemies().size());
    a_.DebugWakeAllEnemies();
    b_.DebugWakeAllEnemies();

    bool sawStagger_ = false;
    for (int i_ = 0; i_ < 48; ++i_) {
        StepIdle(a_, 1);
        StepIdle(b_, 1);
        CHECK(a_.GetSimTick() == b_.GetSimTick());
        for (usize e_ = 0; e_ < a_.GetEnemies().size(); ++e_) {
            CHECK(a_.GetEnemies()[e_].m_Ai.LastDecisionTick ==
                  b_.GetEnemies()[e_].m_Ai.LastDecisionTick);
            CHECK(a_.GetEnemies()[e_].m_Ai.DecisionPhase ==
                  static_cast<i32>(a_.GetEnemies()[e_].m_Id % static_cast<u32>(kAiDecisionTicks)));
        }
        if (a_.GetEnemies().size() >= 2 &&
            a_.GetEnemies()[0].m_Ai.DecisionPhase != a_.GetEnemies()[1].m_Ai.DecisionPhase)
            sawStagger_ = true;
    }
    CHECK(a_.GetSimTick() == 48);
    CHECK(sawStagger_ || a_.GetEnemies().size() < 2);

    AiRuntime runtime_{};
    ResetAiRuntime(runtime_, 5);
    runtime_.NeedsImmediateDecision = false;
    CHECK(AiShouldEvaluate(runtime_, 5, false) == false ||
          ((5u + 5u) % static_cast<u32>(kAiDecisionTicks)) == 0);
    CHECK(AiShouldEvaluate(runtime_, 7, false));
    CHECK(AiShouldEvaluate(runtime_, 1, true));
}

TEST(GWP2001_SkeletonGoblinAndRatIdentitiesPreserved)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const Emerald::Vec2 spawn_ = floor_.GetRooms()[1].Spawn;

    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_ + Emerald::Vec2(8.0f, 0.0f));
    const usize rat_ = arena_.DebugSpawnRat(spawn_ + Emerald::Vec2(16.0f, 0.0f));
    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());

    Inventory leather_;
    leather_.WearBackpack(LeatherPack());
    CHECK(leather_.AddToBackpack(ItemId::GoldIdol));
    arena_.SpawnGroundPack(leather_.DropBackpack(), spawn_);

    Inventory iron_;
    iron_.WearBackpack(IronboundPack());
    CHECK(iron_.AddToBackpack(ItemId::CoinSack));
    arena_.SpawnGroundPack(iron_.DropBackpack(), spawn_ + Emerald::Vec2(4.0f, 0.0f));

    bool goblinStole_ = false;
    bool ratBlockedIron_ = true;
    for (int i_ = 0; i_ < 600; ++i_) {
        StepIdle(arena_, 1);
        const Entity& goblinEnt_ = arena_.GetEnemies()[goblin_];
        const Entity& ratEnt_ = arena_.GetEnemies()[rat_];
        if (!goblinEnt_.m_Inventory.GetOtherCarried().empty() ||
            goblinEnt_.m_Inventory.HasBackpack())
            goblinStole_ = true;
        if (ratEnt_.m_Inventory.ContainsItem(ItemId::CoinSack))
            ratBlockedIron_ = false;
    }
    CHECK(goblinStole_);
    CHECK(arena_.GetEnemyAiState(goblin_) == EnemyAiState::Escape ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Scavenge);
    CHECK(ratBlockedIron_ || !arena_.GetEnemies()[rat_].m_Inventory.HasBackpack());

    Arena bonesArena_;
    bonesArena_.EnterSandbox();
    bonesArena_.DebugSetEnemyPosition(0, bonesArena_.GetPlayer().m_Body.Position +
                                             Emerald::Vec2(28.0f, 0.0f));
    bool skeletonSwung_ = false;
    for (int i_ = 0; i_ < 240; ++i_) {
        StepIdle(bonesArena_, 1);
        if (bonesArena_.GetEnemies()[0].m_Kind == EntityKind::Skeleton &&
            bonesArena_.GetEnemies()[0].m_Combat.AttackSerial > 0)
            skeletonSwung_ = true;
    }
    CHECK(skeletonSwung_);
}

TEST(GWP2001_IronWardenEncounterStillHolds)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugEngageBoss();
    CHECK(PlacePlayerNearWarden(arena_, 70.0f));
    CHECK(arena_.IsBossEngaged());
    CHECK(arena_.IsBossSealed());
    Entity* warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    warden_->m_Body.Facing = Emerald::Normalize(arena_.GetPlayer().m_Body.Position -
                                                warden_->m_Body.Position);
    arena_.DebugSetWardenStamina(0.0f);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    for (int i_ = 0; i_ < 120 && !arena_.IsWardenRecovering(); ++i_)
        StepIdle(arena_, 1);
    warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    CHECK(warden_->m_Kind == EntityKind::Warden);
    CHECK(warden_->m_Ai.Board.SelfId == warden_->m_Id);
    const AiInspectorSnapshot snap_ =
        arena_.CaptureAiInspector(static_cast<usize>(warden_ - arena_.GetEnemies().data()));
    CHECK(snap_.Valid);
    CHECK(snap_.Kind == EntityKind::Warden);
    CHECK(arena_.IsWardenRecovering());
    CHECK(warden_->m_AiState == EnemyAiState::Recovery);

    arena_.DebugResolveWardenDamage(warden_->m_Health + 5.0f);
    CHECK(arena_.IsBossResolved());
    CHECK(!arena_.IsBossSealed());
}

TEST(GWP2001_StaminaRecoveryUsesSharedSimulationRules)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(18.0f, 0.0f));
    Entity* enemy_ = arena_.DebugEnemy(goblin_);
    CHECK(enemy_ != nullptr);
    if (enemy_ == nullptr)
        return;
    enemy_->m_Stamina = 0.0f;
    enemy_->m_Combat.Exhausted = true;
    enemy_->m_Combat.StaminaRegenDelay = 0.0f;
    const f32 before_ = enemy_->m_Stamina;
    StepIdle(arena_, 30);
    enemy_ = arena_.DebugEnemy(goblin_);
    CHECK(enemy_ != nullptr);
    if (enemy_ == nullptr)
        return;
    CHECK(enemy_->m_Stamina > before_);
    CHECK(enemy_->m_Stamina <= enemy_->m_MaxStamina);
    CHECK_NEAR(enemy_->m_Ai.Board.Stamina, enemy_->m_Stamina);

    Arena wardenArena_;
    wardenArena_.LoadDungeon(2026, {}, true);
    wardenArena_.DebugEngageBoss();
    Entity* warden_ = wardenArena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    wardenArena_.DebugSetWardenStamina(10.0f);
    warden_->m_Combat.StaminaRegenDelay = 0.0f;
    StepIdle(wardenArena_, 20);
    CHECK(warden_->m_Stamina > 10.0f);
    CHECK(warden_->m_Stamina <= warden_->m_MaxStamina);
}

TEST(GWP2001_AiStateResetsOnFloorTransition)
{
    Arena arena_;
    arena_.BeginRun(4242);
    CHECK(arena_.GetFloorIndex() == 1);
    arena_.DebugWakeAllEnemies();
    StepIdle(arena_, 20);
    CHECK(!arena_.GetEnemies().empty());
    if (!arena_.GetEnemies().empty()) {
        CHECK(arena_.GetEnemyAiRuntime(0) != nullptr);
        arena_.DebugEnemy(0)->m_HasLastKnownPlayer = true;
        arena_.DebugEnemy(0)->m_LostTargetTicks = 12;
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
    CHECK(arena_.IsDescentOpen());
    CHECK(arena_.ConfirmDescend());
    CHECK(arena_.GetFloorIndex() == 2);
    CHECK(arena_.GetSimTick() == 0);
    for (const Entity& enemy_ : arena_.GetEnemies()) {
        CHECK(enemy_.m_Ai.Board.SelfId == enemy_.m_Id);
        CHECK(!enemy_.m_HasLastKnownPlayer);
        CHECK(enemy_.m_LostTargetTicks == 0);
        CHECK(enemy_.m_Ai.CommitmentRemaining == 0.0f);
        CHECK(enemy_.m_AiState == EnemyAiState::Idle);
        CHECK(enemy_.m_Dormant);
    }
}

TEST(GWP2001_InspectorShowsLiveSimulationState)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 6);

    const AiInspectorSnapshot snap_ = arena_.CaptureAiInspector(goblin_);
    const Entity& enemy_ = arena_.GetEnemies()[goblin_];
    CHECK(snap_.Valid);
    CHECK(snap_.EntityId == enemy_.m_Id);
    CHECK(snap_.Behavior == enemy_.m_AiState);
    CHECK_NEAR(snap_.Health, enemy_.m_Health);
    CHECK_NEAR(snap_.Stamina, enemy_.m_Stamina);
    CHECK_NEAR(snap_.Encumbrance, enemy_.CurrentWeight());
    CHECK_NEAR(snap_.CommitmentRemaining, enemy_.m_Ai.CommitmentRemaining);
    CHECK(snap_.TargetId == enemy_.m_Ai.Board.TargetId);
    bool anyEligible_ = false;
    for (i32 i_ = 0; i_ < kAiBehaviorCount; ++i_) {
        CHECK(snap_.Candidates[i_].Behavior == AiBehaviorFromIndex(i_));
        if (snap_.Candidates[i_].Eligible) {
            anyEligible_ = true;
            CHECK(snap_.Candidates[i_].Score >= 0.0f);
            CHECK(snap_.Candidates[i_].Score <= 1.0f);
        } else {
            CHECK(snap_.Candidates[i_].Reject != AiRejectReason::None);
        }
    }
    CHECK(anyEligible_);
}

TEST(GWP2001_DebuggingDoesNotAffectSimulationOutcomes)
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
            CHECK(snap_.EntityId == observed_.GetEnemies()[e_].m_Id);
        }
        StepIdle(observed_, 1);
        StepIdle(quiet_, 1);
    }
    CHECK(HashArena(observed_) == HashArena(quiet_));
    CHECK(observed_.GetSimTick() == quiet_.GetSimTick());
}
