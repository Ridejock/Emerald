#include "Sim/Ai/AiPersonality.h"
#include "Sim/Ai/AiRuntime.h"
#include "Sim/Ai/AiUtility.h"

#include <Emerald/Math/Math.h>

#include "Sim/Combat.h"
#include "Sim/Entity.h"

namespace Graveweight {

namespace {

using Emerald::Clamp;

constexpr AiPersonality kSkeletonPersonality{
    EntityKind::Skeleton,
    "SKELETON",
    false,
    true,
    false,
    {1.00f, 1.00f, 1.00f, 1.00f, 0.00f, 0.40f, 1.00f, 1.00f}};
constexpr AiPersonality kGoblinPersonality{
    EntityKind::Goblin,
    "GOBLIN",
    true,
    false,
    false,
    {1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f}};
constexpr AiPersonality kRatPersonality{
    EntityKind::Rat, "RAT", true,
    false,           false, {1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f}};
constexpr AiPersonality kWardenPersonality{
    EntityKind::Warden,
    "IRON WARDEN",
    false,
    true,
    true,
    {1.00f, 0.80f, 1.00f, 1.00f, 0.00f, 0.00f, 0.60f, 1.00f}};
constexpr AiPersonality kFallbackPersonality{
    EntityKind::Skeleton,
    "CREATURE",
    false,
    false,
    false,
    {1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f}};

void SetReject(AiCandidateEval& eval, EnemyAiState behavior, AiRejectReason reason)
{
    eval.Behavior = behavior;
    eval.Score = 0.0f;
    eval.Eligible = false;
    eval.Reject = reason;
}

void SetScore(AiCandidateEval& eval, EnemyAiState behavior, f32 score, f32 bias)
{
    eval.Behavior = behavior;
    eval.Score = AiClamp01(score * bias);
    eval.Eligible = true;
    eval.Reject = AiRejectReason::None;
}

} // namespace

const char* AiBehaviorName(EnemyAiState behavior)
{
    switch (behavior) {
    case EnemyAiState::Idle:
        return "Idle";
    case EnemyAiState::Alert:
        return "Alert";
    case EnemyAiState::Pursue:
        return "Pursue";
    case EnemyAiState::Attack:
        return "Attack";
    case EnemyAiState::Scavenge:
        return "Scavenge";
    case EnemyAiState::Escape:
        return "Escape";
    case EnemyAiState::Return:
        return "Return";
    case EnemyAiState::Recovery:
        return "Recovery";
    }
    return "Idle";
}

const char* AiRejectReasonName(AiRejectReason reason)
{
    switch (reason) {
    case AiRejectReason::None:
        return "None";
    case AiRejectReason::Dead:
        return "Dead";
    case AiRejectReason::Dormant:
        return "Dormant";
    case AiRejectReason::NoTarget:
        return "NoTarget";
    case AiRejectReason::TargetInvalid:
        return "TargetInvalid";
    case AiRejectReason::TargetLost:
        return "TargetLost";
    case AiRejectReason::OutOfRange:
        return "OutOfRange";
    case AiRejectReason::NoLoot:
        return "NoLoot";
    case AiRejectReason::NotSeekingLoot:
        return "NotSeekingLoot";
    case AiRejectReason::NotCarryingLoot:
        return "NotCarryingLoot";
    case AiRejectReason::CarryingLoot:
        return "CarryingLoot";
    case AiRejectReason::AtHome:
        return "AtHome";
    case AiRejectReason::NoNoise:
        return "NoNoise";
    case AiRejectReason::InsufficientStamina:
        return "InsufficientStamina";
    case AiRejectReason::CombatCommitted:
        return "CombatCommitted";
    case AiRejectReason::PersonalityDisabled:
        return "PersonalityDisabled";
    case AiRejectReason::Recovering:
        return "Recovering";
    case AiRejectReason::NotRecovering:
        return "NotRecovering";
    }
    return "None";
}

i32 AiBehaviorIndex(EnemyAiState behavior)
{
    const i32 index_ = static_cast<i32>(behavior);
    if (index_ < 0 || index_ >= kAiBehaviorCount)
        return 0;
    return index_;
}

EnemyAiState AiBehaviorFromIndex(i32 index)
{
    if (index < 0 || index >= kAiBehaviorCount)
        return EnemyAiState::Idle;
    return static_cast<EnemyAiState>(index);
}

f32 AiClamp01(f32 value)
{
    return Clamp(value, 0.0f, 1.0f);
}

const AiPersonality& GetAiPersonality(EntityKind kind)
{
    switch (kind) {
    case EntityKind::Skeleton:
        return kSkeletonPersonality;
    case EntityKind::Goblin:
        return kGoblinPersonality;
    case EntityKind::Rat:
        return kRatPersonality;
    case EntityKind::Warden:
        return kWardenPersonality;
    case EntityKind::Player:
        break;
    }
    return kFallbackPersonality;
}

void ResetAiRuntime(AiRuntime& runtime, u32 entityId)
{
    runtime = AiRuntime{};
    runtime.DecisionPhase = static_cast<i32>(entityId % static_cast<u32>(kAiDecisionTicks));
    runtime.NeedsImmediateDecision = true;
    runtime.Board.SelfId = entityId;
}

bool AiBehaviorIsOrdinary(EnemyAiState behavior)
{
    return behavior != EnemyAiState::Attack && behavior != EnemyAiState::Recovery;
}

bool AiCombatPhaseCommitted(u8 phaseValue)
{
    const ActionPhase phase_ = static_cast<ActionPhase>(phaseValue);
    return phase_ == ActionPhase::Startup || phase_ == ActionPhase::Active ||
           phase_ == ActionPhase::Recovery || phase_ == ActionPhase::Stagger ||
           phase_ == ActionPhase::Dodge;
}

void EvaluateAiBehaviors(const AiBlackboard& board, const AiPersonality& personality,
                         AiCandidateEval* candidates)
{
    if (candidates == nullptr)
        return;

    for (i32 i_ = 0; i_ < kAiBehaviorCount; ++i_)
        candidates[i_] = {};

    if (!board.Alive) {
        for (i32 i_ = 0; i_ < kAiBehaviorCount; ++i_)
            SetReject(candidates[i_], AiBehaviorFromIndex(i_), AiRejectReason::Dead);
        return;
    }
    if (board.Dormant) {
        SetScore(candidates[0], EnemyAiState::Idle, 0.20f, personality.ScoreBias[0]);
        for (i32 i_ = 1; i_ < kAiBehaviorCount; ++i_)
            SetReject(candidates[i_], AiBehaviorFromIndex(i_), AiRejectReason::Dormant);
        return;
    }

    const bool threatened_ = board.SeesTarget || board.HearsNoise ||
                             (board.HasLastKnownTarget && board.LostTargetTicks < kLostTargetTicks);
    const bool inReach_ = board.SeesTarget && board.DistanceToTarget < board.AttackReach;
    const bool awayFromHome_ = board.DistanceToHome > kAiHomeArriveDistance;
    const bool targetLost_ = board.HasLastKnownTarget && board.LostTargetTicks >= kLostTargetTicks;

    // Idle
    if (board.CombatBusy)
        SetReject(candidates[0], EnemyAiState::Idle, AiRejectReason::CombatCommitted);
    else
        SetScore(candidates[0], EnemyAiState::Idle, threatened_ ? 0.12f : 0.28f,
                 personality.ScoreBias[0]);

    // Alert
    if (!board.HearsNoise && !board.SeesTarget)
        SetReject(candidates[1], EnemyAiState::Alert,
                  board.HasLastKnownTarget ? AiRejectReason::NoNoise : AiRejectReason::NoTarget);
    else if (board.SeesTarget)
        SetScore(candidates[1], EnemyAiState::Alert, 0.42f, personality.ScoreBias[1]);
    else
        SetScore(candidates[1], EnemyAiState::Alert, 0.80f, personality.ScoreBias[1]);

    // Pursue
    if (board.HasTarget && !board.TargetAlive)
        SetReject(candidates[2], EnemyAiState::Pursue, AiRejectReason::TargetInvalid);
    else if (board.SeesTarget)
        SetScore(candidates[2], EnemyAiState::Pursue, inReach_ ? 0.55f : 0.86f,
                 personality.ScoreBias[2]);
    else if (board.HasLastKnownTarget && board.LostTargetTicks < kLostTargetTicks)
        SetScore(candidates[2], EnemyAiState::Pursue, 0.78f, personality.ScoreBias[2]);
    else if (targetLost_)
        SetReject(candidates[2], EnemyAiState::Pursue, AiRejectReason::TargetLost);
    else
        SetReject(candidates[2], EnemyAiState::Pursue, AiRejectReason::NoTarget);

    // Attack
    if (board.CombatBusy)
        SetScore(candidates[3], EnemyAiState::Attack, 0.96f, personality.ScoreBias[3]);
    else if (!board.SeesTarget)
        SetReject(candidates[3], EnemyAiState::Attack,
                  board.HasTarget ? AiRejectReason::TargetLost : AiRejectReason::NoTarget);
    else if (!inReach_)
        SetReject(candidates[3], EnemyAiState::Attack, AiRejectReason::OutOfRange);
    else if (!board.CanAffordAttack)
        SetReject(candidates[3], EnemyAiState::Attack, AiRejectReason::InsufficientStamina);
    else
        SetScore(candidates[3], EnemyAiState::Attack, 0.92f, personality.ScoreBias[3]);

    // Scavenge
    if (!personality.SeeksLoot)
        SetReject(candidates[4], EnemyAiState::Scavenge, AiRejectReason::NotSeekingLoot);
    else if (board.CarryingLoot)
        SetReject(candidates[4], EnemyAiState::Scavenge, AiRejectReason::CarryingLoot);
    else if (threatened_)
        SetReject(candidates[4], EnemyAiState::Scavenge, AiRejectReason::NoLoot);
    else if (!board.HasNearbyLoot)
        SetReject(candidates[4], EnemyAiState::Scavenge, AiRejectReason::NoLoot);
    else
        SetScore(candidates[4], EnemyAiState::Scavenge, 0.66f, personality.ScoreBias[4]);

    // Escape
    if (!board.CarryingLoot)
        SetReject(candidates[5], EnemyAiState::Escape, AiRejectReason::NotCarryingLoot);
    else if (personality.ScoreBias[5] <= 0.0f)
        SetReject(candidates[5], EnemyAiState::Escape, AiRejectReason::PersonalityDisabled);
    else
        SetScore(candidates[5], EnemyAiState::Escape, 0.98f, personality.ScoreBias[5]);

    // Return
    if (!awayFromHome_)
        SetReject(candidates[6], EnemyAiState::Return, AiRejectReason::AtHome);
    else if (threatened_ && !targetLost_)
        SetReject(candidates[6], EnemyAiState::Return, AiRejectReason::NoTarget);
    else
        SetScore(candidates[6], EnemyAiState::Return, targetLost_ ? 0.74f : 0.50f,
                 personality.ScoreBias[6]);

    // Recovery
    if (board.CombatBusy)
        SetReject(candidates[7], EnemyAiState::Recovery, AiRejectReason::CombatCommitted);
    else if (!board.IntendedAttackUnaffordable)
        SetReject(candidates[7], EnemyAiState::Recovery, AiRejectReason::NotRecovering);
    else
        SetScore(candidates[7], EnemyAiState::Recovery, 0.94f, personality.ScoreBias[7]);

    // Threatened scavengers keep the Phase 1 priority: fight or chase before loot.
    if (threatened_ && candidates[4].Eligible)
        SetReject(candidates[4], EnemyAiState::Scavenge, AiRejectReason::NoLoot);
}

EnemyAiState SelectAiBehavior(const AiBlackboard& board, const AiRuntime& runtime,
                              const AiCandidateEval* candidates, bool currentValid,
                              bool criticalEvent)
{
    if (candidates == nullptr)
        return EnemyAiState::Idle;

    EnemyAiState best_ = EnemyAiState::Idle;
    f32 bestScore_ = -1.0f;
    bool any_ = false;
    for (i32 i_ = 0; i_ < kAiBehaviorCount; ++i_) {
        if (!candidates[i_].Eligible)
            continue;
        if (!any_ || candidates[i_].Score > bestScore_) {
            best_ = AiBehaviorFromIndex(i_);
            bestScore_ = candidates[i_].Score;
            any_ = true;
        }
    }
    if (!any_)
        return EnemyAiState::Idle;

    const EnemyAiState current_ = runtime.Behavior;
    const i32 currentIndex_ = AiBehaviorIndex(current_);
    const bool currentEligible_ = candidates[currentIndex_].Eligible;
    if (board.CombatBusy)
        return EnemyAiState::Attack;
    if (!currentValid || !currentEligible_ || criticalEvent)
        return best_;
    if (best_ == current_)
        return current_;
    if (runtime.CommitmentRemaining > 0.0f && AiBehaviorIsOrdinary(current_))
        return current_;

    const f32 currentScore_ = candidates[currentIndex_].Score;
    if (bestScore_ < currentScore_ + kAiSwitchAdvantage)
        return current_;
    return best_;
}

bool AiCurrentBehaviorValid(const AiBlackboard& board, EnemyAiState behavior)
{
    if (!board.Alive)
        return false;
    if (board.Dormant)
        return behavior == EnemyAiState::Idle;
    if (board.CombatBusy)
        return behavior == EnemyAiState::Attack;
    if (board.HasTarget && !board.TargetAlive &&
        (behavior == EnemyAiState::Pursue || behavior == EnemyAiState::Attack))
        return false;

    switch (behavior) {
    case EnemyAiState::Idle:
        return !board.SeesTarget && !board.HearsNoise && !board.CarryingLoot;
    case EnemyAiState::Alert:
        return board.HearsNoise || board.SeesTarget;
    case EnemyAiState::Pursue:
        return board.SeesTarget ||
               (board.HasLastKnownTarget && board.LostTargetTicks < kLostTargetTicks);
    case EnemyAiState::Attack:
        return board.CombatBusy ||
               (board.SeesTarget && board.DistanceToTarget < board.AttackReach &&
                board.CanAffordAttack);
    case EnemyAiState::Scavenge:
        return board.HasNearbyLoot && !board.CarryingLoot && !board.SeesTarget && !board.HearsNoise;
    case EnemyAiState::Escape:
        return board.CarryingLoot;
    case EnemyAiState::Return:
        return board.DistanceToHome > kAiHomeArriveDistance && !board.SeesTarget;
    case EnemyAiState::Recovery:
        return board.IntendedAttackUnaffordable && !board.CombatBusy;
    }
    return false;
}

bool AiShouldEvaluate(const AiRuntime& runtime, u32 simTick, bool criticalEvent)
{
    if (criticalEvent || runtime.NeedsImmediateDecision)
        return true;
    const u32 phase_ = static_cast<u32>(runtime.DecisionPhase);
    return ((simTick + phase_) % static_cast<u32>(kAiDecisionTicks)) == 0;
}

} // namespace Graveweight
