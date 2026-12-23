#include "Sim/Ai/AiCombat.h"
#include "Sim/Ai/AiPerception.h"
#include "Sim/Ai/AiPersonality.h"
#include "Sim/Ai/AiRuntime.h"
#include "Sim/Ai/AiTactics.h"
#include "Sim/Ai/AiUtility.h"

#include <Emerald/Math/Math.h>

#include "Sim/Combat.h"
#include "Sim/Entity.h"

namespace Graveweight {

namespace {

using Emerald::Clamp;

constexpr AiPersonality kSkeletonPersonality{EntityKind::Skeleton,
                                             "SKELETON",
                                             false,
                                             true,
                                             false,
                                             {1.00f, 1.00f, 1.00f, 1.00f, 0.00f, 0.40f, 1.00f,
                                              1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
                                             "Relentless Soldier",
                                             0.85f,
                                             1.00f,
                                             0.00f,
                                             0.70f,
                                             0.40f,
                                             0.10f,
                                             0.80f,
                                             false,
                                             1.00f,
                                             0.00f};
constexpr AiPersonality kGoblinPersonality{EntityKind::Goblin,
                                           "GOBLIN",
                                           true,
                                           false,
                                           false,
                                           {1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f,
                                            1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
                                           "Opportunist",
                                           0.55f,
                                           0.40f,
                                           0.95f,
                                           0.45f,
                                           0.85f,
                                           0.85f,
                                           0.90f,
                                           true,
                                           0.60f,
                                           0.35f};
constexpr AiPersonality kRatPersonality{EntityKind::Rat,
                                        "RAT",
                                        true,
                                        false,
                                        false,
                                        {1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f,
                                         1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
                                        "Scavenger",
                                        0.35f,
                                        0.20f,
                                        0.70f,
                                        0.20f,
                                        0.95f,
                                        0.95f,
                                        0.50f,
                                        true,
                                        0.40f,
                                        0.20f};
constexpr AiPersonality kWardenPersonality{EntityKind::Warden,
                                           "IRON WARDEN",
                                           false,
                                           true,
                                           true,
                                           {1.00f, 0.80f, 1.00f, 1.00f, 0.00f, 0.00f, 0.60f, 1.00f,
                                            0.90f, 0.90f, 1.00f, 1.00f, 1.00f, 1.00f},
                                           "Juggernaut",
                                           0.90f,
                                           1.00f,
                                           0.00f,
                                           0.85f,
                                           0.25f,
                                           0.10f,
                                           0.75f,
                                           false,
                                           1.00f,
                                           0.00f};
constexpr AiPersonality kFallbackPersonality{EntityKind::Skeleton,
                                             "CREATURE",
                                             false,
                                             false,
                                             false,
                                             {1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f,
                                              1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
                                             "Creature",
                                             0.50f,
                                             0.50f,
                                             0.00f,
                                             0.50f,
                                             0.50f,
                                             0.50f,
                                             0.50f,
                                             false,
                                             1.00f,
                                             0.00f};

void SetReject(AiCandidateEval& eval, EnemyAiState behavior, AiRejectReason reason)
{
    eval.Behavior = behavior;
    eval.Score = 0.0f;
    eval.BaseScore = 0.0f;
    eval.Modifier = 1.0f;
    eval.Eligible = false;
    eval.Reject = reason;
}

void SetScore(AiCandidateEval& eval, EnemyAiState behavior, f32 score, f32 bias,
              const AiPersonality& personality, const AiBlackboard& board)
{
    const f32 preference_ = PersonalityPreference(personality, behavior, board);
    eval.Behavior = behavior;
    eval.BaseScore = AiClamp01(score * bias);
    eval.Modifier = PersonalityModifier(preference_);
    eval.Score = AiClamp01(eval.BaseScore * eval.Modifier);
    eval.Eligible = true;
    eval.Reject = AiRejectReason::None;
}

[[nodiscard]] bool BoardHasMemory(const AiBlackboard& board)
{
    return board.HasLastKnownTarget && board.MemoryRemainingTicks > 0;
}

[[nodiscard]] bool BoardEngaged(const AiBlackboard& board)
{
    return board.Awareness == AwarenessState::Engaged || board.SeesTarget || board.ConfirmedHostile;
}

[[nodiscard]] bool BoardSearching(const AiBlackboard& board)
{
    return board.Awareness == AwarenessState::Searching ||
           (board.ConfirmedHostile && !board.SeesTarget && BoardHasMemory(board));
}

[[nodiscard]] bool BoardSuspicious(const AiBlackboard& board)
{
    return board.Awareness == AwarenessState::Suspicious || board.HearsNoise ||
           (board.AwarenessMeter >= kAwarenessSuspicionThreshold && !BoardEngaged(board) &&
            !BoardSearching(board));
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
    case EnemyAiState::Investigate:
        return "Investigate";
    case EnemyAiState::Search:
        return "Search";
    case EnemyAiState::HoldPosition:
        return "HoldPosition";
    case EnemyAiState::Reposition:
        return "Reposition";
    case EnemyAiState::CreateDistance:
        return "CreateDistance";
    case EnemyAiState::Retreat:
        return "Retreat";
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
    case AiRejectReason::Unaware:
        return "Unaware";
    case AiRejectReason::NotSearching:
        return "NotSearching";
    case AiRejectReason::NoMemory:
        return "NoMemory";
    case AiRejectReason::PoorAlignment:
        return "PoorAlignment";
    case AiRejectReason::Obstructed:
        return "Obstructed";
    case AiRejectReason::AttackUnavailable:
        return "AttackUnavailable";
    case AiRejectReason::CombatStateLocked:
        return "CombatStateLocked";
    case AiRejectReason::TooFar:
        return "TooFar";
    case AiRejectReason::TooClose:
        return "TooClose";
    case AiRejectReason::NoBenefit:
        return "NoBenefit";
    case AiRejectReason::RepositionLimited:
        return "RepositionLimited";
    case AiRejectReason::RetreatDisabled:
        return "RetreatDisabled";
    case AiRejectReason::BelowRetreatThreshold:
        return "BelowRetreatThreshold";
    case AiRejectReason::NoPerceivedThreat:
        return "NoPerceivedThreat";
    case AiRejectReason::Cornered:
        return "Cornered";
    case AiRejectReason::ReengageCooldown:
        return "ReengageCooldown";
    }
    return "None";
}

const char* AwarenessStateName(AwarenessState awareness)
{
    switch (awareness) {
    case AwarenessState::Unaware:
        return "Unaware";
    case AwarenessState::Suspicious:
        return "Suspicious";
    case AwarenessState::Engaged:
        return "Engaged";
    case AwarenessState::Searching:
        return "Searching";
    }
    return "Unaware";
}

const char* StimulusKindName(StimulusKind stimulus)
{
    switch (stimulus) {
    case StimulusKind::None:
        return "None";
    case StimulusKind::Vision:
        return "Vision";
    case StimulusKind::Proximity:
        return "Proximity";
    case StimulusKind::Hearing:
        return "Hearing";
    case StimulusKind::Damage:
        return "Damage";
    case StimulusKind::Memory:
        return "Memory";
    case StimulusKind::Loot:
        return "Loot";
    case StimulusKind::ChamberSeal:
        return "Chamber seal";
    }
    return "None";
}

const char* NoiseCategoryName(NoiseCategory category)
{
    switch (category) {
    case NoiseCategory::Dodge:
        return "Dodge";
    case NoiseCategory::LightAttack:
        return "Light attack";
    case NoiseCategory::HeavyAttack:
        return "Heavy attack";
    case NoiseCategory::WeaponImpact:
        return "Weapon impact";
    case NoiseCategory::GuardBreak:
        return "Guard break";
    case NoiseCategory::BackpackDropped:
        return "Backpack dropped";
    case NoiseCategory::WardenHammerImpact:
        return "Warden hammer impact";
    }
    return "Noise";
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

i32 SecondsToSimTicks(f32 seconds)
{
    if (seconds <= 0.0f)
        return 0;
    return static_cast<i32>(seconds * static_cast<f32>(kSimTicksPerSecond) + 0.5f);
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
    runtime.NeedsImmediatePerception = true;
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
        SetScore(candidates[0], EnemyAiState::Idle, 0.20f, personality.ScoreBias[0], personality,
                 board);
        for (i32 i_ = 1; i_ < kAiBehaviorCount; ++i_)
            SetReject(candidates[i_], AiBehaviorFromIndex(i_), AiRejectReason::Dormant);
        return;
    }

    const bool engaged_ = BoardEngaged(board);
    const bool searching_ = BoardSearching(board);
    const bool suspicious_ = BoardSuspicious(board);
    const bool threatened_ =
        engaged_ || searching_ || suspicious_ || board.SeesTarget || board.HearsNoise;
    const f32 approach_ =
        board.ApproachThreshold > 0.0f ? board.ApproachThreshold : board.AttackReach;
    const f32 preferredMax_ = board.PreferredMax > 0.0f ? board.PreferredMax : board.AttackReach;
    const f32 preferredMin_ = board.PreferredMin;
    const bool inReach_ = board.SeesTarget && board.DistanceToTarget < board.AttackReach;
    const bool inPreferred_ = board.SeesTarget && board.DistanceToTarget >= preferredMin_ &&
                              board.DistanceToTarget <= preferredMax_;
    const bool tooClose_ =
        board.SeesTarget && preferredMin_ > 0.0f && board.DistanceToTarget < preferredMin_;
    const bool outsideApproach_ = board.SeesTarget && board.DistanceToTarget > approach_;
    const bool awayFromHome_ = board.DistanceToHome > kAiHomeArriveDistance;
    const bool memoryLive_ = BoardHasMemory(board);
    const bool opening_ = board.ObservedTarget == ObservedTargetState::AttackRecovery ||
                          board.ObservedTarget == ObservedTargetState::Stagger;
    const bool threatenedBySwing_ = board.ObservedTarget == ObservedTargetState::ActiveAttack;
    const bool coolingDown_ = board.ReengageCooldownRemaining > 0.0f;
    const bool greedyScavenge_ = personality.Greed >= kAiThreatenedScavengeGreed;

    // Idle
    if (board.CombatBusy)
        SetReject(candidates[0], EnemyAiState::Idle, AiRejectReason::CombatCommitted);
    else
        SetScore(candidates[0], EnemyAiState::Idle, threatened_ ? 0.12f : 0.28f,
                 personality.ScoreBias[0], personality, board);

    // Alert
    if (!board.HearsNoise && !board.SeesTarget && !suspicious_)
        SetReject(candidates[1], EnemyAiState::Alert,
                  board.HasLastKnownTarget ? AiRejectReason::NoNoise : AiRejectReason::NoTarget);
    else if (board.SeesTarget)
        SetScore(candidates[1], EnemyAiState::Alert, 0.42f, personality.ScoreBias[1], personality,
                 board);
    else
        SetScore(candidates[1], EnemyAiState::Alert, 0.80f, personality.ScoreBias[1], personality,
                 board);

    // Pursue
    if (board.HasTarget && !board.TargetAlive)
        SetReject(candidates[2], EnemyAiState::Pursue, AiRejectReason::TargetInvalid);
    else if (coolingDown_ && !board.RetreatCornered)
        SetReject(candidates[2], EnemyAiState::Pursue, AiRejectReason::ReengageCooldown);
    else if (board.SeesTarget)
        SetScore(candidates[2], EnemyAiState::Pursue, outsideApproach_ || !inReach_ ? 0.86f : 0.42f,
                 personality.ScoreBias[2], personality, board);
    else if (engaged_ && memoryLive_)
        SetScore(candidates[2], EnemyAiState::Pursue, 0.70f, personality.ScoreBias[2], personality,
                 board);
    else if (searching_)
        SetReject(candidates[2], EnemyAiState::Pursue, AiRejectReason::TargetLost);
    else
        SetReject(candidates[2], EnemyAiState::Pursue, AiRejectReason::NoTarget);

    // Attack
    if (board.CombatBusy)
        SetScore(candidates[3], EnemyAiState::Attack, 0.96f, personality.ScoreBias[3], personality,
                 board);
    else if (coolingDown_ && !board.RetreatCornered)
        SetReject(candidates[3], EnemyAiState::Attack, AiRejectReason::ReengageCooldown);
    else if (!board.SeesTarget)
        SetReject(candidates[3], EnemyAiState::Attack,
                  board.HasTarget ? AiRejectReason::TargetLost : AiRejectReason::NoTarget);
    else if (!inReach_)
        SetReject(candidates[3], EnemyAiState::Attack, AiRejectReason::OutOfRange);
    else if (!board.AttackPathClear)
        SetReject(candidates[3], EnemyAiState::Attack, AiRejectReason::Obstructed);
    else if (!board.AttackAligned)
        SetReject(candidates[3], EnemyAiState::Attack, AiRejectReason::PoorAlignment);
    else if (!board.CanAffordAttack)
        SetReject(candidates[3], EnemyAiState::Attack, AiRejectReason::InsufficientStamina);
    else if (board.HasAttackCandidates && !board.HasEligibleAttack)
        SetReject(candidates[3], EnemyAiState::Attack, AiRejectReason::AttackUnavailable);
    else
        SetScore(candidates[3], EnemyAiState::Attack, opening_ ? 0.96f : 0.92f,
                 personality.ScoreBias[3], personality, board);

    // Scavenge
    if (!personality.SeeksLoot)
        SetReject(candidates[4], EnemyAiState::Scavenge, AiRejectReason::NotSeekingLoot);
    else if (board.CarryingLoot)
        SetReject(candidates[4], EnemyAiState::Scavenge, AiRejectReason::CarryingLoot);
    else if (board.RetreatLatched)
        SetReject(candidates[4], EnemyAiState::Scavenge, AiRejectReason::NoLoot);
    else if (!board.HasNearbyLoot)
        SetReject(candidates[4], EnemyAiState::Scavenge, AiRejectReason::NoLoot);
    else if (threatened_ && !greedyScavenge_)
        SetReject(candidates[4], EnemyAiState::Scavenge, AiRejectReason::NoLoot);
    else if (threatened_) {
        const bool lootCloser_ =
            board.DistanceToLoot + 8.0f < board.DistanceToTarget && board.DistanceToLoot < 48.0f;
        SetScore(candidates[4], EnemyAiState::Scavenge, lootCloser_ ? 0.72f : 0.40f,
                 personality.ScoreBias[4], personality, board);
    } else
        SetScore(candidates[4], EnemyAiState::Scavenge,
                 board.DistanceToLoot > 0.0f && board.DistanceToLoot < 48.0f ? 0.78f : 0.66f,
                 personality.ScoreBias[4], personality, board);

    // Escape
    if (!board.CarryingLoot)
        SetReject(candidates[5], EnemyAiState::Escape, AiRejectReason::NotCarryingLoot);
    else if (personality.ScoreBias[5] <= 0.0f)
        SetReject(candidates[5], EnemyAiState::Escape, AiRejectReason::PersonalityDisabled);
    else
        SetScore(candidates[5], EnemyAiState::Escape, 0.98f, personality.ScoreBias[5], personality,
                 board);

    // Return
    if (!awayFromHome_)
        SetReject(candidates[6], EnemyAiState::Return, AiRejectReason::AtHome);
    else if (threatened_ && memoryLive_)
        SetReject(candidates[6], EnemyAiState::Return, AiRejectReason::NoTarget);
    else
        SetScore(candidates[6], EnemyAiState::Return, searching_ ? 0.40f : 0.50f,
                 personality.ScoreBias[6], personality, board);

    // Recovery
    if (board.CombatBusy)
        SetReject(candidates[7], EnemyAiState::Recovery, AiRejectReason::CombatCommitted);
    else if (!board.IntendedAttackUnaffordable)
        SetReject(candidates[7], EnemyAiState::Recovery, AiRejectReason::NotRecovering);
    else
        SetScore(candidates[7], EnemyAiState::Recovery, 0.94f, personality.ScoreBias[7],
                 personality, board);

    // Investigate
    if (engaged_ && board.SeesTarget)
        SetReject(candidates[8], EnemyAiState::Investigate, AiRejectReason::NoNoise);
    else if (board.HearsNoise || suspicious_ || (searching_ && !board.HasSearchDestination))
        SetScore(candidates[8], EnemyAiState::Investigate, searching_ ? 0.72f : 0.84f,
                 personality.ScoreBias[8], personality, board);
    else
        SetReject(candidates[8], EnemyAiState::Investigate, AiRejectReason::NoNoise);

    // Search
    if (!searching_ && !(memoryLive_ && !board.SeesTarget && board.ConfirmedHostile))
        SetReject(candidates[9], EnemyAiState::Search, AiRejectReason::NotSearching);
    else if (!memoryLive_)
        SetReject(candidates[9], EnemyAiState::Search, AiRejectReason::NoMemory);
    else
        SetScore(candidates[9], EnemyAiState::Search, 0.82f, personality.ScoreBias[9], personality,
                 board);

    // HoldPosition
    if (!board.SeesTarget)
        SetReject(candidates[10], EnemyAiState::HoldPosition,
                  board.HasTarget ? AiRejectReason::TargetLost : AiRejectReason::NoTarget);
    else if (board.CombatBusy)
        SetReject(candidates[10], EnemyAiState::HoldPosition, AiRejectReason::CombatCommitted);
    else if (outsideApproach_)
        SetReject(candidates[10], EnemyAiState::HoldPosition, AiRejectReason::TooFar);
    else if (tooClose_ && !board.HasEligibleAttack)
        SetReject(candidates[10], EnemyAiState::HoldPosition, AiRejectReason::TooClose);
    else
        SetScore(candidates[10], EnemyAiState::HoldPosition,
                 inPreferred_ ? (board.HasEligibleAttack ? 0.58f : 0.74f) : 0.64f,
                 personality.ScoreBias[10], personality, board);

    // Reposition
    if (!board.SeesTarget)
        SetReject(candidates[11], EnemyAiState::Reposition,
                  board.HasTarget ? AiRejectReason::TargetLost : AiRejectReason::NoTarget);
    else if (board.CombatBusy)
        SetReject(candidates[11], EnemyAiState::Reposition, AiRejectReason::CombatCommitted);
    else if (board.RepositionLimited)
        SetReject(candidates[11], EnemyAiState::Reposition, AiRejectReason::RepositionLimited);
    else if (!board.HasCombatDestination)
        SetReject(candidates[11], EnemyAiState::Reposition, AiRejectReason::NoBenefit);
    else if (!board.AttackAligned || !board.AttackPathClear || threatenedBySwing_)
        SetScore(candidates[11], EnemyAiState::Reposition, threatenedBySwing_ ? 0.84f : 0.80f,
                 personality.ScoreBias[11], personality, board);
    else if (!inPreferred_ && !outsideApproach_)
        SetScore(candidates[11], EnemyAiState::Reposition, 0.68f, personality.ScoreBias[11],
                 personality, board);
    else
        SetReject(candidates[11], EnemyAiState::Reposition, AiRejectReason::NoBenefit);

    // CreateDistance
    if (!board.SeesTarget)
        SetReject(candidates[12], EnemyAiState::CreateDistance,
                  board.HasTarget ? AiRejectReason::TargetLost : AiRejectReason::NoTarget);
    else if (board.CombatBusy)
        SetReject(candidates[12], EnemyAiState::CreateDistance, AiRejectReason::CombatCommitted);
    else if (!tooClose_ && !threatenedBySwing_)
        SetReject(candidates[12], EnemyAiState::CreateDistance, AiRejectReason::NoBenefit);
    else if (board.HasEligibleAttack && !threatenedBySwing_)
        SetScore(candidates[12], EnemyAiState::CreateDistance, 0.48f, personality.ScoreBias[12],
                 personality, board);
    else
        SetScore(candidates[12], EnemyAiState::CreateDistance, threatenedBySwing_ ? 0.88f : 0.76f,
                 personality.ScoreBias[12], personality, board);

    // Retreat
    if (!personality.FearDrivenRetreat)
        SetReject(candidates[13], EnemyAiState::Retreat, AiRejectReason::RetreatDisabled);
    else if (board.CarryingLoot)
        SetReject(candidates[13], EnemyAiState::Retreat, AiRejectReason::CarryingLoot);
    else if (board.CombatBusy)
        SetReject(candidates[13], EnemyAiState::Retreat, AiRejectReason::CombatCommitted);
    else if (!board.HasPerceivedThreat)
        SetReject(candidates[13], EnemyAiState::Retreat, AiRejectReason::NoPerceivedThreat);
    else if (!board.RetreatLatched)
        SetReject(candidates[13], EnemyAiState::Retreat, AiRejectReason::BelowRetreatThreshold);
    else if (board.RetreatCornered || !board.HasRetreatDestination)
        SetReject(candidates[13], EnemyAiState::Retreat, AiRejectReason::Cornered);
    else
        SetScore(candidates[13], EnemyAiState::Retreat,
                 board.Danger >= personality.RetreatEnterThreshold ? 0.90f : 0.78f,
                 personality.ScoreBias[13], personality, board);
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

    const bool memoryLive_ = BoardHasMemory(board);
    switch (behavior) {
    case EnemyAiState::Idle:
        return !board.SeesTarget && !board.HearsNoise && !board.CarryingLoot &&
               board.Awareness == AwarenessState::Unaware;
    case EnemyAiState::Alert:
        return board.HearsNoise || board.SeesTarget ||
               board.Awareness == AwarenessState::Suspicious;
    case EnemyAiState::Pursue:
        return (board.SeesTarget || (board.ConfirmedHostile && memoryLive_ &&
                                     board.Awareness == AwarenessState::Engaged)) &&
               (board.ReengageCooldownRemaining <= 0.0f || board.RetreatCornered);
    case EnemyAiState::Attack:
        return board.CombatBusy ||
               ((board.ReengageCooldownRemaining <= 0.0f || board.RetreatCornered) &&
                board.SeesTarget && board.DistanceToTarget < board.AttackReach &&
                board.CanAffordAttack && board.AttackPathClear && board.AttackAligned &&
                (!board.HasAttackCandidates || board.HasEligibleAttack));
    case EnemyAiState::Scavenge:
        if (board.CarryingLoot || !board.HasNearbyLoot || board.RetreatLatched)
            return false;
        if (board.SeesTarget || board.HearsNoise || board.Awareness != AwarenessState::Unaware)
            return board.HasNearbyLoot;
        return true;
    case EnemyAiState::Escape:
        return board.CarryingLoot;
    case EnemyAiState::Return:
        return board.DistanceToHome > kAiHomeArriveDistance && !board.SeesTarget;
    case EnemyAiState::Recovery:
        return board.IntendedAttackUnaffordable && !board.CombatBusy;
    case EnemyAiState::Investigate:
        return board.HearsNoise || board.Awareness == AwarenessState::Suspicious ||
               (board.Awareness == AwarenessState::Searching && memoryLive_);
    case EnemyAiState::Search:
        return memoryLive_ && !board.SeesTarget &&
               (board.Awareness == AwarenessState::Searching || board.ConfirmedHostile);
    case EnemyAiState::HoldPosition:
        return board.SeesTarget && !board.CombatBusy &&
               board.DistanceToTarget <=
                   (board.ApproachThreshold > 0.0f ? board.ApproachThreshold : board.AttackReach);
    case EnemyAiState::Reposition:
        return board.SeesTarget && !board.CombatBusy && board.HasCombatDestination &&
               !board.RepositionLimited;
    case EnemyAiState::CreateDistance:
        return board.SeesTarget && !board.CombatBusy &&
               (board.TooClose || board.ObservedTarget == ObservedTargetState::ActiveAttack);
    case EnemyAiState::Retreat:
        return board.FearDrivenRetreat && board.RetreatLatched && board.HasPerceivedThreat &&
               board.HasRetreatDestination && !board.RetreatCornered && !board.CombatBusy &&
               !board.CarryingLoot && board.RetreatElapsed < kAiRetreatMaxSeconds;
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
