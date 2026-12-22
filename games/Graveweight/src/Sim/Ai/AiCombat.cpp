#include "Sim/Ai/AiCombat.h"

#include <cmath>

#include <Emerald/Math/Math.h>

#include "Sim/Entity.h"
#include "Sim/Warden.h"

namespace Graveweight {

namespace {

using Emerald::Clamp;
using Emerald::Distance;
using Emerald::Dot;
using Emerald::LengthSquared;
using Emerald::Normalize;
using Emerald::Vec2;

constexpr f32 kTwoPi = 6.28318530718f;

void RejectAttack(AttackCandidateEval& eval, const AttackDef& attack, AttackRejectReason reason)
{
    eval.Attack = attack.Id;
    eval.Name = attack.Name;
    eval.Eligible = false;
    eval.Reject = reason;
}

[[nodiscard]] f32 RangeSuitability(const AttackDef& attack, f32 distance, f32 ideal, f32 maxReach)
{
    if (maxReach <= 0.001f)
        return 0.0f;
    if (attack.Shape == AttackShape::ImpactCircle) {
        const f32 window_ = attack.ImpactRadius + 12.0f;
        const f32 delta_ = std::fabs(distance - ideal);
        return AiClamp01(1.0f - delta_ / (window_ + ideal * 0.35f));
    }
    const f32 delta_ = std::fabs(distance - ideal);
    return AiClamp01(1.0f - delta_ / maxReach);
}

[[nodiscard]] f32 StaminaEfficiency(const AttackDef& attack, const CombatQuery& query)
{
    const f32 cost_ = attack.StaminaCost * query.StaminaCostMul;
    const f32 maxStamina_ = query.MaxStamina > 1.0f ? query.MaxStamina : 1.0f;
    const f32 remain_ = AiClamp01((query.Stamina - cost_) / maxStamina_);
    const f32 cheap_ = AiClamp01(1.0f - cost_ / maxStamina_);
    return AiClamp01(0.55f * cheap_ + 0.45f * remain_);
}

} // namespace

const char* ObservedTargetStateName(ObservedTargetState state)
{
    switch (state) {
    case ObservedTargetState::Neutral:
        return "Neutral";
    case ObservedTargetState::AttackStartup:
        return "Attack startup";
    case ObservedTargetState::ActiveAttack:
        return "Active attack";
    case ObservedTargetState::AttackRecovery:
        return "Recovery";
    case ObservedTargetState::Dodge:
        return "Dodge";
    case ObservedTargetState::Stagger:
        return "Stagger";
    case ObservedTargetState::LostContact:
        return "Lost contact";
    }
    return "Neutral";
}

const char* AttackRejectReasonName(AttackRejectReason reason)
{
    switch (reason) {
    case AttackRejectReason::None:
        return "None";
    case AttackRejectReason::NoValidTarget:
        return "No valid target";
    case AttackRejectReason::InsufficientStamina:
        return "Insufficient stamina";
    case AttackRejectReason::CombatStateLocked:
        return "Combat state locked";
    case AttackRejectReason::AttackUnavailable:
        return "Attack unavailable";
    case AttackRejectReason::OutOfRange:
        return "Out of range";
    case AttackRejectReason::PoorAlignment:
        return "Poor alignment";
    case AttackRejectReason::Obstructed:
        return "Obstructed";
    }
    return "None";
}

ObservedTargetState ObserveCombatPhase(ActionPhase phase, bool seesTarget)
{
    if (!seesTarget)
        return ObservedTargetState::LostContact;
    switch (phase) {
    case ActionPhase::Startup:
        return ObservedTargetState::AttackStartup;
    case ActionPhase::Active:
        return ObservedTargetState::ActiveAttack;
    case ActionPhase::Recovery:
        return ObservedTargetState::AttackRecovery;
    case ActionPhase::Dodge:
        return ObservedTargetState::Dodge;
    case ActionPhase::Stagger:
        return ObservedTargetState::Stagger;
    case ActionPhase::Idle:
    case ActionPhase::Brace:
    case ActionPhase::Swap:
    case ActionPhase::Dead:
        return ObservedTargetState::Neutral;
    }
    return ObservedTargetState::Neutral;
}

f32 AttackGeometricReach(const AttackDef& attack, f32 targetRadius, f32 extraTravel)
{
    f32 reach_ = 0.0f;
    switch (attack.Shape) {
    case AttackShape::ArcSector:
        reach_ = attack.Reach + targetRadius;
        break;
    case AttackShape::ThrustCapsule:
        reach_ = attack.Reach + attack.CapsuleWidth * 0.5f + targetRadius;
        break;
    case AttackShape::ImpactCircle:
        reach_ = attack.ImpactOffset + attack.ImpactRadius + targetRadius;
        break;
    }
    return reach_ + extraTravel;
}

f32 AttackIdealDistance(const AttackDef& attack, f32 targetRadius, f32 extraTravel)
{
    if (attack.Shape == AttackShape::ImpactCircle)
        return attack.ImpactOffset + extraTravel * 0.50f;
    return AttackGeometricReach(attack, targetRadius, extraTravel) * kAiIdealMul;
}

EngagementBand MakeEngagementBand(const AttackDef& primary, f32 targetRadius)
{
    EngagementBand band_{};
    band_.EffectiveReach = AttackGeometricReach(primary, targetRadius, 0.0f);
    band_.MinPreferred = band_.EffectiveReach * kAiMinPreferredMul;
    band_.Ideal = band_.EffectiveReach * kAiIdealMul;
    band_.MaxPreferred = band_.EffectiveReach * kAiMaxPreferredMul;
    band_.Approach = band_.EffectiveReach * kAiApproachMul;
    return band_;
}

i32 CollectEnemyAttacks(EntityKind kind, AttackId* attacks, i32 capacity)
{
    if (attacks == nullptr || capacity <= 0)
        return 0;
    i32 count_ = 0;
    auto push_ = [&](AttackId id) {
        if (count_ < capacity)
            attacks[count_++] = id;
    };
    switch (kind) {
    case EntityKind::Skeleton:
        push_(AttackId::SkeletonSlash);
        push_(AttackId::SkeletonCleave);
        break;
    case EntityKind::Goblin:
    case EntityKind::Rat:
        push_(AttackId::GoblinStab);
        break;
    case EntityKind::Warden:
        push_(AttackId::WardenCleave);
        push_(AttackId::WardenOverhead);
        push_(AttackId::WardenLunge);
        break;
    case EntityKind::Player:
        break;
    }
    return count_;
}

f32 AttackExtraTravel(const AttackDef& attack, f32 moveSpeed, f32 timingMul)
{
    if (attack.Id != AttackId::WardenLunge)
        return 0.0f;
    const f32 windup_ = attack.Windup * (timingMul > 0.0f ? timingMul : 1.0f);
    return moveSpeed * windup_ * kWardenLungeMoveMul;
}

bool AttackAligned(const AttackDef& attack, Vec2 origin, Vec2 facing, Vec2 target)
{
    const Vec2 delta_ = target - origin;
    if (LengthSquared(delta_) < 0.0001f)
        return true;
    const f32 dot_ = Dot(Normalize(facing), Normalize(delta_));
    if (attack.Shape == AttackShape::ArcSector)
        return dot_ + 0.0001f >= attack.ArcDot;
    if (attack.Shape == AttackShape::ThrustCapsule)
        return dot_ >= 0.82f;
    return FacingToward(origin, facing, target);
}

f32 AttackAlignmentScore(const AttackDef& attack, Vec2 origin, Vec2 facing, Vec2 target)
{
    const Vec2 delta_ = target - origin;
    if (LengthSquared(delta_) < 0.0001f)
        return 1.0f;
    const f32 dot_ = Clamp(Dot(Normalize(facing), Normalize(delta_)), -1.0f, 1.0f);
    if (attack.Shape == AttackShape::ArcSector) {
        const f32 span_ = 1.0f - attack.ArcDot;
        if (span_ <= 0.001f)
            return dot_ >= attack.ArcDot ? 1.0f : 0.0f;
        return AiClamp01((dot_ - attack.ArcDot) / span_);
    }
    return AiClamp01((dot_ + 1.0f) * 0.5f);
}

f32 OpportunityScore(ObservedTargetState observed, const AttackDef& attack)
{
    f32 base_ = 0.55f;
    switch (observed) {
    case ObservedTargetState::Neutral:
        base_ = 0.55f;
        break;
    case ObservedTargetState::AttackStartup:
        base_ = 0.38f;
        break;
    case ObservedTargetState::ActiveAttack:
        base_ = 0.12f;
        break;
    case ObservedTargetState::AttackRecovery:
        base_ = 0.95f;
        break;
    case ObservedTargetState::Dodge:
        base_ = 0.34f;
        break;
    case ObservedTargetState::Stagger:
        base_ = 1.00f;
        break;
    case ObservedTargetState::LostContact:
        base_ = 0.0f;
        break;
    }

    const f32 windup_ = attack.Windup;
    const bool opening_ = observed == ObservedTargetState::AttackRecovery ||
                          observed == ObservedTargetState::Stagger;
    if (opening_) {
        if (attack.Heavy)
            return AiClamp01(base_);
        return AiClamp01(base_ * 0.82f);
    }
    if (observed == ObservedTargetState::AttackStartup || observed == ObservedTargetState::Dodge ||
        observed == ObservedTargetState::Neutral) {
        const f32 speed_ = AiClamp01(1.0f - windup_ / 1.10f);
        return AiClamp01(base_ * (0.70f + 0.30f * speed_));
    }
    return AiClamp01(base_);
}

void EvaluateAttackCandidate(const AttackDef& attack, const CombatQuery& query,
                             AttackCandidateEval& eval)
{
    eval = {};
    eval.Attack = attack.Id;
    eval.Name = attack.Name;
    const f32 extra_ = AttackExtraTravel(attack, query.MoveSpeed, query.AttackTimingMul);
    eval.MaxReach = AttackGeometricReach(attack, query.TargetRadius, extra_);

    if (!query.HasTarget || !query.SeesTarget || !query.TargetAlive) {
        RejectAttack(eval, attack, AttackRejectReason::NoValidTarget);
        eval.Score = 0.0f;
        return;
    }
    const f32 ideal_ = AttackIdealDistance(attack, query.TargetRadius, extra_);
    eval.RangeSuitability = RangeSuitability(attack, query.Distance, ideal_, eval.MaxReach);
    eval.Opportunity = OpportunityScore(query.Observed, attack);
    eval.StaminaEfficiency = StaminaEfficiency(attack, query);
    eval.Alignment = AttackAlignmentScore(attack, query.SelfPosition, query.SelfFacing,
                                          query.TargetPosition);
    eval.Variety = (!query.HasLastAttack || query.LastAttack != attack.Id) ? 1.0f : 0.45f;
    eval.Score = AiClamp01(kAiScoreRangeWeight * eval.RangeSuitability +
                           kAiScoreOpportunityWeight * eval.Opportunity +
                           kAiScoreStaminaWeight * eval.StaminaEfficiency +
                           kAiScoreAlignWeight * eval.Alignment +
                           kAiScoreVarietyWeight * eval.Variety);

    if (query.SelfPhase != ActionPhase::Idle || !query.AttackReady)
        return RejectAttack(eval, attack, AttackRejectReason::CombatStateLocked);
    if (attack.Heavy && query.Exhausted)
        return RejectAttack(eval, attack, AttackRejectReason::InsufficientStamina);
    const f32 cost_ = attack.StaminaCost * query.StaminaCostMul;
    if (!query.Exhausted && query.Stamina + 0.001f < cost_)
        return RejectAttack(eval, attack, AttackRejectReason::InsufficientStamina);
    if (query.Distance > eval.MaxReach + 0.001f)
        return RejectAttack(eval, attack, AttackRejectReason::OutOfRange);
    if (!AttackAligned(attack, query.SelfPosition, query.SelfFacing, query.TargetPosition))
        return RejectAttack(eval, attack, AttackRejectReason::PoorAlignment);
    if (!query.PathClear)
        return RejectAttack(eval, attack, AttackRejectReason::Obstructed);

    eval.Eligible = true;
    eval.Reject = AttackRejectReason::None;
}

namespace {

[[nodiscard]] bool BetterAttack(const AttackCandidateEval& candidate, const AttackCandidateEval& best)
{
    if (candidate.Score > best.Score + 0.0001f)
        return true;
    if (std::fabs(candidate.Score - best.Score) > 0.0001f)
        return false;
    return static_cast<u8>(candidate.Attack) < static_cast<u8>(best.Attack);
}

[[nodiscard]] bool IntendedAttackUsable(const AttackCandidateEval& eval)
{
    return eval.Reject == AttackRejectReason::None ||
           eval.Reject == AttackRejectReason::InsufficientStamina ||
           eval.Reject == AttackRejectReason::CombatStateLocked;
}

} // namespace

i32 SelectAttackCandidate(const AttackCandidateEval* candidates, i32 count, bool requireAffordable)
{
    if (candidates == nullptr || count <= 0)
        return -1;
    i32 best_ = -1;
    for (i32 i_ = 0; i_ < count; ++i_) {
        if (requireAffordable) {
            if (!candidates[i_].Eligible)
                continue;
        } else if (!IntendedAttackUsable(candidates[i_])) {
            continue;
        }
        if (best_ < 0 || BetterAttack(candidates[i_], candidates[best_]))
            best_ = i_;
    }
    return best_;
}

i32 SelectIntendedAttack(const AttackCandidateEval* candidates, i32 count)
{
    return SelectAttackCandidate(candidates, count, false);
}

void FillRepositionCandidates(Vec2 target, f32 idealDistance, u32 enemyId, Vec2* candidates,
                              i32 count)
{
    if (candidates == nullptr || count <= 0)
        return;
    const f32 radius_ = idealDistance > 8.0f ? idealDistance : 8.0f;
    const f32 phase_ = static_cast<f32>(enemyId % 8u) * (kTwoPi / 64.0f);
    for (i32 i_ = 0; i_ < count; ++i_) {
        const f32 angle_ = phase_ + kTwoPi * (static_cast<f32>(i_) / static_cast<f32>(count));
        candidates[i_] = target + Vec2{std::cos(angle_), std::sin(angle_)} * radius_;
    }
}

f32 ScoreRepositionCandidate(Vec2 self, Vec2 candidate, Vec2 target, f32 idealDistance,
                             f32 nearestOther)
{
    const f32 travel_ = Distance(self, candidate);
    const f32 range_ = Distance(candidate, target);
    const f32 travelScore_ = AiClamp01(1.0f - travel_ / 160.0f);
    const f32 rangeScore_ =
        idealDistance > 0.001f ? AiClamp01(1.0f - std::fabs(range_ - idealDistance) / idealDistance)
                               : 0.0f;
    const f32 spaceScore_ = AiClamp01(nearestOther / 48.0f);
    return AiClamp01(0.40f * travelScore_ + 0.40f * rangeScore_ + 0.20f * spaceScore_);
}

Vec2 CreateDistanceDestination(Vec2 self, Vec2 target, f32 idealDistance)
{
    Vec2 away_ = self - target;
    if (LengthSquared(away_) < 0.0001f)
        away_ = {1.0f, 0.0f};
    return target + Normalize(away_) * (idealDistance > 8.0f ? idealDistance : 8.0f);
}

} // namespace Graveweight
