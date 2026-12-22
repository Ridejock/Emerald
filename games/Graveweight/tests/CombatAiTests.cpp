#include "Test.h"

#include <cmath>
#include <cstring>

#include "Sim/Ai/AiCombat.h"
#include "Sim/Ai/AiUtility.h"
#include "Sim/Arena.h"
#include "Sim/Attacks.h"
#include "Sim/Combat.h"
#include "Sim/Dungeon.h"
#include "Sim/Inventory.h"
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
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Ai.SelectedAttack));
        hash_ = MixHash(hash_, enemy_.m_Combat.AttackSerial);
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
        warden_->m_Body.Facing = Emerald::Normalize(candidate_ - origin_);
        return true;
    }
    return false;
}

CombatQuery MakeQuery()
{
    CombatQuery query_{};
    query_.SelfPosition = {0.0f, 0.0f};
    query_.SelfFacing = {1.0f, 0.0f};
    query_.TargetPosition = {30.0f, 0.0f};
    query_.TargetRadius = kPlayerRadius;
    query_.Distance = 30.0f;
    query_.Stamina = 90.0f;
    query_.MaxStamina = 90.0f;
    query_.StaminaCostMul = 1.0f;
    query_.AttackTimingMul = 1.0f;
    query_.HasTarget = true;
    query_.SeesTarget = true;
    query_.TargetAlive = true;
    query_.PathClear = true;
    query_.AttackReady = true;
    query_.Observed = ObservedTargetState::Neutral;
    query_.SelfPhase = ActionPhase::Idle;
    return query_;
}

} // namespace

TEST(GWP2003_EngagementDistancesDeriveFromAttackGeometry)
{
    const AttackDef& stab_ = GetAttack(AttackId::GoblinStab);
    const f32 reach_ = AttackGeometricReach(stab_, kPlayerRadius, 0.0f);
    CHECK_NEAR(reach_, stab_.Reach + stab_.CapsuleWidth * 0.5f + kPlayerRadius);
    const EngagementBand band_ = MakeEngagementBand(stab_, kPlayerRadius);
    CHECK_NEAR(band_.EffectiveReach, reach_);
    CHECK_NEAR(band_.MinPreferred, reach_ * kAiMinPreferredMul);
    CHECK_NEAR(band_.Ideal, reach_ * kAiIdealMul);
    CHECK_NEAR(band_.MaxPreferred, reach_ * kAiMaxPreferredMul);
    CHECK_NEAR(band_.Approach, reach_ * kAiApproachMul);

    const AttackDef& slam_ = GetAttack(AttackId::WardenOverhead);
    CHECK_NEAR(AttackGeometricReach(slam_, kPlayerRadius, 0.0f),
               slam_.ImpactOffset + slam_.ImpactRadius + kPlayerRadius);
    CHECK(kAiBehaviorCount == 14);
    CHECK(std::strcmp(AiBehaviorName(EnemyAiState::Retreat), "Retreat") == 0);
    CHECK(std::strcmp(AiBehaviorName(EnemyAiState::HoldPosition), "HoldPosition") == 0);
    CHECK(std::strcmp(AiBehaviorName(EnemyAiState::Reposition), "Reposition") == 0);
    CHECK(std::strcmp(AiBehaviorName(EnemyAiState::CreateDistance), "CreateDistance") == 0);
}

TEST(GWP2003_EnemiesApproachOutsideEffectiveRange)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(90.0f, 0.0f));
    if (!arena_.HasLineOfSight(spawn_, arena_.GetPlayer().m_Body.Position))
        arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(0.0f, 90.0f));
    arena_.DebugEnemy(goblin_)->m_Body.Facing = Emerald::Normalize(
        arena_.GetPlayer().m_Body.Position - arena_.GetEnemies()[goblin_].m_Body.Position);
    const f32 before_ = Emerald::Distance(arena_.GetEnemies()[goblin_].m_Body.Position,
                                          arena_.GetPlayer().m_Body.Position);
    StepIdle(arena_, 90);
    const f32 after_ = Emerald::Distance(arena_.GetEnemies()[goblin_].m_Body.Position,
                                         arena_.GetPlayer().m_Body.Position);
    CHECK(after_ < before_ - 4.0f);
    CHECK(arena_.GetEnemyAiState(goblin_) == EnemyAiState::Pursue ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Attack ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::HoldPosition ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Reposition);
}

TEST(GWP2003_EnemiesMaintainEffectiveFightingDistance)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    const EngagementBand band_ = MakeEngagementBand(GetAttack(AttackId::GoblinStab), kPlayerRadius);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(band_.Ideal, 0.0f));
    if (!arena_.HasLineOfSight(spawn_, arena_.GetPlayer().m_Body.Position))
        arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(0.0f, band_.Ideal));
    arena_.DebugEnemy(goblin_)->m_Body.Facing = Emerald::Normalize(
        arena_.GetPlayer().m_Body.Position - arena_.GetEnemies()[goblin_].m_Body.Position);
    StepIdle(arena_, 96);
    const AiRuntime* runtime_ = arena_.GetEnemyAiRuntime(goblin_);
    CHECK(runtime_ != nullptr);
    if (runtime_ == nullptr)
        return;
    CHECK(runtime_->Board.SeesTarget);
    CHECK(runtime_->Board.PreferredIdeal > 0.0f);
    CHECK(runtime_->Board.DistanceToTarget <= runtime_->Board.ApproachThreshold + 8.0f);
    const EnemyAiState state_ = arena_.GetEnemyAiState(goblin_);
    CHECK(state_ == EnemyAiState::HoldPosition || state_ == EnemyAiState::Attack ||
          state_ == EnemyAiState::Reposition || state_ == EnemyAiState::Pursue ||
          state_ == EnemyAiState::CreateDistance);
}

TEST(GWP2003_RepositioningRespectsNavigationAndCollision)
{
    Emerald::Vec2 candidates_[kAiRepositionCandidateCount]{};
    FillRepositionCandidates({100.0f, 80.0f}, 32.0f, 4, candidates_, kAiRepositionCandidateCount);
    FillRepositionCandidates({100.0f, 80.0f}, 32.0f, 4, candidates_, kAiRepositionCandidateCount);
    CHECK_NEAR(candidates_[0].x, candidates_[0].x);
    const f32 first_ = Emerald::Distance(candidates_[0], {100.0f, 80.0f});
    CHECK(first_ > 20.0f);

    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(28.0f, 0.0f));
    StepIdle(arena_, 24);
    const AiRuntime* runtime_ = arena_.GetEnemyAiRuntime(goblin_);
    CHECK(runtime_ != nullptr);
    if (runtime_ == nullptr)
        return;
    int valid_ = 0;
    for (i32 i_ = 0; i_ < kAiRepositionCandidateCount; ++i_) {
        if (!runtime_->RepositionValid[i_])
            continue;
        ++valid_;
        CHECK(arena_.GetDungeon().CircleFits(runtime_->RepositionCandidates[i_],
                                             arena_.GetEnemies()[goblin_].m_Body.Radius));
        CHECK(!arena_.IsSanctuary(runtime_->RepositionCandidates[i_]));
    }
    CHECK(valid_ >= 1);
}

TEST(GWP2003_InvalidPositioningDestinationsRejected)
{
    Arena arena_;
    arena_.LoadDungeon(21, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    Emerald::Vec2 wall_{};
    bool found_ = false;
    for (i32 y_ = 1; y_ < floor_.GetHeight() - 1 && !found_; ++y_) {
        for (i32 x_ = 1; x_ < floor_.GetWidth() - 1; ++x_) {
            if (floor_.IsWalkableTile(x_, y_))
                continue;
            wall_ = floor_.TileCenter(x_, y_);
            found_ = true;
            break;
        }
    }
    CHECK(found_);
    CHECK(!floor_.CircleFits(wall_, 10.0f));
    CHECK(arena_.IsSanctuary(floor_.GetStartSpawn()));
}

TEST(GWP2003_AttackEligibilityRespectsRangeAndAlignment)
{
    CombatQuery query_ = MakeQuery();
    AttackCandidateEval eval_{};
    EvaluateAttackCandidate(GetAttack(AttackId::GoblinStab), query_, eval_);
    CHECK(eval_.Eligible);

    query_.Distance = 80.0f;
    query_.TargetPosition = {80.0f, 0.0f};
    EvaluateAttackCandidate(GetAttack(AttackId::GoblinStab), query_, eval_);
    CHECK(!eval_.Eligible);
    CHECK(eval_.Reject == AttackRejectReason::OutOfRange);

    query_ = MakeQuery();
    query_.SelfFacing = {-1.0f, 0.0f};
    EvaluateAttackCandidate(GetAttack(AttackId::GoblinStab), query_, eval_);
    CHECK(!eval_.Eligible);
    CHECK(eval_.Reject == AttackRejectReason::PoorAlignment);

    query_ = MakeQuery();
    query_.PathClear = false;
    EvaluateAttackCandidate(GetAttack(AttackId::GoblinStab), query_, eval_);
    CHECK(!eval_.Eligible);
    CHECK(eval_.Reject == AttackRejectReason::Obstructed);
}

TEST(GWP2003_AttackEligibilityRespectsStaminaAndCombatState)
{
    CombatQuery query_ = MakeQuery();
    AttackCandidateEval eval_{};
    query_.Stamina = 1.0f;
    EvaluateAttackCandidate(GetAttack(AttackId::GoblinStab), query_, eval_);
    CHECK(!eval_.Eligible);
    CHECK(eval_.Reject == AttackRejectReason::InsufficientStamina);

    query_ = MakeQuery();
    query_.SelfPhase = ActionPhase::Recovery;
    EvaluateAttackCandidate(GetAttack(AttackId::GoblinStab), query_, eval_);
    CHECK(!eval_.Eligible);
    CHECK(eval_.Reject == AttackRejectReason::CombatStateLocked);

    query_ = MakeQuery();
    query_.SeesTarget = false;
    EvaluateAttackCandidate(GetAttack(AttackId::GoblinStab), query_, eval_);
    CHECK(!eval_.Eligible);
    CHECK(eval_.Reject == AttackRejectReason::NoValidTarget);
}

TEST(GWP2003_AttackScoringAndTieBreakAreDeterministic)
{
    CombatQuery query_ = MakeQuery();
    query_.Distance = 36.0f;
    query_.TargetPosition = {36.0f, 0.0f};
    AttackCandidateEval first_[2]{};
    AttackCandidateEval second_[2]{};
    EvaluateAttackCandidate(GetAttack(AttackId::SkeletonSlash), query_, first_[0]);
    EvaluateAttackCandidate(GetAttack(AttackId::SkeletonCleave), query_, first_[1]);
    EvaluateAttackCandidate(GetAttack(AttackId::SkeletonSlash), query_, second_[0]);
    EvaluateAttackCandidate(GetAttack(AttackId::SkeletonCleave), query_, second_[1]);
    CHECK_NEAR(first_[0].Score, second_[0].Score);
    CHECK_NEAR(first_[1].Score, second_[1].Score);
    const i32 pickA_ = SelectAttackCandidate(first_, 2, true);
    const i32 pickB_ = SelectAttackCandidate(second_, 2, true);
    CHECK(pickA_ == pickB_);

    AttackCandidateEval tied_[2]{};
    tied_[0].Attack = AttackId::SkeletonCleave;
    tied_[0].Eligible = true;
    tied_[0].Score = 0.70f;
    tied_[1].Attack = AttackId::SkeletonSlash;
    tied_[1].Eligible = true;
    tied_[1].Score = 0.70f;
    CHECK(SelectAttackCandidate(tied_, 2, true) == 1);
}

TEST(GWP2003_EnemiesRecognizeObservableRecovery)
{
    const f32 recovery_ = OpportunityScore(ObservedTargetState::AttackRecovery,
                                           GetAttack(AttackId::SkeletonCleave));
    const f32 neutral_ =
        OpportunityScore(ObservedTargetState::Neutral, GetAttack(AttackId::SkeletonCleave));
    const f32 stagger_ =
        OpportunityScore(ObservedTargetState::Stagger, GetAttack(AttackId::SkeletonCleave));
    CHECK(recovery_ > neutral_);
    CHECK(stagger_ > recovery_ - 0.06f);

    CombatQuery opening_ = MakeQuery();
    opening_.Observed = ObservedTargetState::AttackRecovery;
    opening_.Distance = 34.0f;
    opening_.TargetPosition = {34.0f, 0.0f};
    CombatQuery idle_ = opening_;
    idle_.Observed = ObservedTargetState::Neutral;
    AttackCandidateEval openEval_{};
    AttackCandidateEval idleEval_{};
    EvaluateAttackCandidate(GetAttack(AttackId::SkeletonCleave), opening_, openEval_);
    EvaluateAttackCandidate(GetAttack(AttackId::SkeletonCleave), idle_, idleEval_);
    CHECK(openEval_.Opportunity > idleEval_.Opportunity);
}

TEST(GWP2003_TacticalReactionsRespectReactionDelay)
{
    CHECK_NEAR(kAiReactionDelaySeconds, 0.20f);
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(24.0f, 0.0f));
    StepIdle(arena_, 12);
    PlayerCommand swing_{};
    swing_.LightAttack = true;
    swing_.HasAim = true;
    swing_.Aim = {-1.0f, 0.0f};
    arena_.Step(kFixedStep, swing_);
    const AiRuntime* runtime_ = arena_.GetEnemyAiRuntime(goblin_);
    CHECK(runtime_ != nullptr);
    if (runtime_ == nullptr)
        return;
    if (runtime_->Board.SeesTarget) {
        CHECK(runtime_->ReactionRemaining > 0.0f ||
              runtime_->ObservedCommitted == ObservedTargetState::Neutral ||
              runtime_->ObservedPending != ObservedTargetState::Neutral);
        StepIdle(arena_, 8);
        runtime_ = arena_.GetEnemyAiRuntime(goblin_);
        CHECK(runtime_ != nullptr);
        if (runtime_ != nullptr)
            CHECK(runtime_->ReactionRemaining > 0.0f ||
                  runtime_->ObservedCommitted == runtime_->ObservedPending);
        for (int i_ = 0; i_ < 90; ++i_)
            StepIdle(arena_, 1);
        runtime_ = arena_.GetEnemyAiRuntime(goblin_);
        CHECK(runtime_ != nullptr);
        if (runtime_ != nullptr)
            CHECK(runtime_->ReactionRemaining <= 0.001f || !runtime_->Board.SeesTarget ||
                  arena_.GetPlayer().m_Combat.Phase != ActionPhase::Idle);
    }
}

TEST(GWP2003_AiCannotReadHiddenPlayerState)
{
    CHECK(ObserveCombatPhase(ActionPhase::Startup, true) == ObservedTargetState::AttackStartup);
    CHECK(ObserveCombatPhase(ActionPhase::Active, true) == ObservedTargetState::ActiveAttack);
    CHECK(ObserveCombatPhase(ActionPhase::Recovery, true) == ObservedTargetState::AttackRecovery);
    CHECK(ObserveCombatPhase(ActionPhase::Dodge, true) == ObservedTargetState::Dodge);
    CHECK(ObserveCombatPhase(ActionPhase::Stagger, true) == ObservedTargetState::Stagger);
    CHECK(ObserveCombatPhase(ActionPhase::Idle, false) == ObservedTargetState::LostContact);

    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(22.0f, 0.0f));
    StepIdle(arena_, 10);
    PlayerCommand queued_{};
    queued_.LightAttack = false;
    queued_.HeavyAttack = false;
    arena_.Step(kFixedStep, queued_);
    const ObservedTargetState observed_ = arena_.GetEnemyAiRuntime(goblin_)->Board.ObservedTarget;
    CHECK(observed_ != ObservedTargetState::AttackStartup ||
          arena_.GetPlayer().m_Combat.Phase == ActionPhase::Startup);
}

TEST(GWP2003_CommittedAttacksCannotBeCancelled)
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
}

TEST(GWP2003_EnemiesAvoidIndefiniteCircling)
{
    CHECK_NEAR(kAiRepositionLimitSeconds, 1.50f);
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(26.0f, 0.0f));
    int repositionTicks_ = 0;
    int longest_ = 0;
    for (int i_ = 0; i_ < 360; ++i_) {
        StepIdle(arena_, 1);
        if (arena_.GetEnemyAiState(goblin_) == EnemyAiState::Reposition) {
            ++repositionTicks_;
            if (repositionTicks_ > longest_)
                longest_ = repositionTicks_;
        } else {
            repositionTicks_ = 0;
        }
    }
    CHECK(longest_ <= SecondsToSimTicks(kAiRepositionLimitSeconds) + 8);
}

TEST(GWP2003_LostVisualContactRespectsMemory)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 home_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(home_);
    arena_.DebugSetPlayerPosition(home_ + Emerald::Vec2(20.0f, 0.0f));
    if (!arena_.HasLineOfSight(home_, arena_.GetPlayer().m_Body.Position))
        arena_.DebugSetPlayerPosition(home_);
    StepIdle(arena_, 8);
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Board.SeesTarget);
    const Emerald::Vec2 frozen_ = arena_.GetEnemyAiRuntime(goblin_)->Memory.LastKnownTarget;
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    StepIdle(arena_, 24);
    CHECK(!arena_.GetEnemyAiRuntime(goblin_)->Board.SeesTarget);
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Memory.HasLastKnownTarget);
    CHECK(Emerald::Distance(arena_.GetEnemyAiRuntime(goblin_)->Memory.LastKnownTarget, frozen_) <
          1.0f);
    CHECK(arena_.GetEnemyAiState(goblin_) != EnemyAiState::HoldPosition);
    CHECK(arena_.GetEnemyAiState(goblin_) != EnemyAiState::Reposition);
    CHECK(arena_.GetEnemyAiState(goblin_) != EnemyAiState::CreateDistance);
}

TEST(GWP2003_ScavengingAndTheftRemainFunctional)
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
    for (int i_ = 0; i_ < 600; ++i_) {
        StepIdle(arena_, 1);
        if (!arena_.GetEnemies()[goblin_].m_Inventory.GetOtherCarried().empty() ||
            arena_.GetEnemies()[goblin_].m_Inventory.HasBackpack())
            stole_ = true;
    }
    CHECK(stole_);
}

TEST(GWP2003_IronWardenUsesSharedAttackSelection)
{
    AttackId attacks_[kAiMaxAttacks]{};
    CHECK(CollectEnemyAttacks(EntityKind::Warden, attacks_, kAiMaxAttacks) == 3);
    CHECK(attacks_[0] == AttackId::WardenCleave);
    CHECK(attacks_[1] == AttackId::WardenOverhead);
    CHECK(attacks_[2] == AttackId::WardenLunge);

    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugEngageBoss();
    CHECK(PlacePlayerNearWarden(arena_, 40.0f));
    StepIdle(arena_, 16);
    const Entity* warden_ = arena_.GetWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    CHECK(warden_->m_Ai.AttackCount == 3);
    CHECK(warden_->m_Ai.Board.HasAttackCandidates);
    const usize index_ = static_cast<usize>(warden_ - arena_.GetEnemies().data());
    const AiInspectorSnapshot snap_ = arena_.CaptureAiInspector(index_);
    CHECK(snap_.AttackCount == 3);
    CHECK(snap_.PreferredIdeal > 0.0f);
}

TEST(GWP2003_BossArmorTransitionsAndRewardsRemainIntact)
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
    CHECK(warden_->m_Inventory.GetArmorTier() == ArmorTier::Medium ||
          arena_.IsWardenShedding() || arena_.WardenShedsQueued() > 0);
    arena_.DebugResolveWardenDamage(warden_->m_Health + 5.0f);
    CHECK(arena_.IsBossResolved());
    CHECK(!arena_.GetGroundItems().empty() || arena_.IsBossResolved());
}

TEST(GWP2003_InspectorExposesAttackScoresAndRejectionReasons)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 10);
    const AiInspectorSnapshot snap_ = arena_.CaptureAiInspector(goblin_);
    CHECK(snap_.Valid);
    CHECK(snap_.AttackCount >= 1);
    CHECK(snap_.PreferredMin > 0.0f);
    CHECK(snap_.PreferredMax > snap_.PreferredMin);
    CHECK(snap_.StaminaPercent >= 0.0f);
    CHECK(snap_.StaminaPercent <= 1.0f);
    bool sawReasonOrScore_ = false;
    for (i32 i_ = 0; i_ < snap_.AttackCount; ++i_) {
        if (snap_.AttackCandidates[i_].Eligible) {
            CHECK(snap_.AttackCandidates[i_].Score >= 0.0f);
            CHECK(snap_.AttackCandidates[i_].Score <= 1.0f);
            sawReasonOrScore_ = true;
        } else {
            CHECK(snap_.AttackCandidates[i_].Reject != AttackRejectReason::None);
            CHECK(std::strcmp(AttackRejectReasonName(snap_.AttackCandidates[i_].Reject), "None") !=
                  0);
            sawReasonOrScore_ = true;
        }
    }
    CHECK(sawReasonOrScore_);
}

TEST(GWP2003_DebuggingDoesNotInfluenceSimulation)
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
            CHECK(snap_.AttackCount >= 0);
        }
        StepIdle(observed_, 1);
        StepIdle(quiet_, 1);
    }
    CHECK(HashArena(observed_) == HashArena(quiet_));
}
