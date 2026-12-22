#pragma once

// Shared combat positioning and attack selection. Distances come from attack geometry and
// collision radii. Evaluation uses perceived target state only.

#include <Emerald/Math/Vec2.h>

#include "Sim/Ai/AiTypes.h"
#include "Sim/Attacks.h"
#include "Sim/Combat.h"

namespace Graveweight {

enum class EntityKind : u8;

inline constexpr f32 kAiMinPreferredMul = 0.55f;
inline constexpr f32 kAiIdealMul = 0.80f;
inline constexpr f32 kAiMaxPreferredMul = 0.95f;
inline constexpr f32 kAiApproachMul = 1.10f;
inline constexpr f32 kAiReactionDelaySeconds = 0.20f;
inline constexpr i32 kAiRepositionCandidateCount = 8;
inline constexpr f32 kAiRepositionLimitSeconds = 1.50f;
inline constexpr i32 kAiMaxAttacks = 4;
inline constexpr f32 kAiScoreRangeWeight = 0.35f;
inline constexpr f32 kAiScoreOpportunityWeight = 0.25f;
inline constexpr f32 kAiScoreStaminaWeight = 0.20f;
inline constexpr f32 kAiScoreAlignWeight = 0.10f;
inline constexpr f32 kAiScoreVarietyWeight = 0.10f;

enum class ObservedTargetState : u8 {
    Neutral,
    AttackStartup,
    ActiveAttack,
    AttackRecovery,
    Dodge,
    Stagger,
    LostContact
};

enum class AttackRejectReason : u8 {
    None,
    NoValidTarget,
    InsufficientStamina,
    CombatStateLocked,
    AttackUnavailable,
    OutOfRange,
    PoorAlignment,
    Obstructed
};

struct EngagementBand {
    f32 EffectiveReach = 0.0f;
    f32 MinPreferred = 0.0f;
    f32 Ideal = 0.0f;
    f32 MaxPreferred = 0.0f;
    f32 Approach = 0.0f;
};

struct AttackCandidateEval {
    AttackId Attack = AttackId::UnarmedLight;
    const char* Name = "";
    f32 Score = 0.0f;
    f32 RangeSuitability = 0.0f;
    f32 Opportunity = 0.0f;
    f32 StaminaEfficiency = 0.0f;
    f32 Alignment = 0.0f;
    f32 Variety = 0.0f;
    f32 MaxReach = 0.0f;
    bool Eligible = false;
    AttackRejectReason Reject = AttackRejectReason::None;
};

struct CombatQuery {
    Emerald::Vec2 SelfPosition{};
    Emerald::Vec2 SelfFacing{1.0f, 0.0f};
    Emerald::Vec2 TargetPosition{};
    f32 TargetRadius = 12.0f;
    f32 Distance = 0.0f;
    f32 Stamina = 0.0f;
    f32 MaxStamina = 1.0f;
    f32 StaminaCostMul = 1.0f;
    f32 AttackTimingMul = 1.0f;
    f32 MoveSpeed = 0.0f;
    AttackId LastAttack = AttackId::UnarmedLight;
    ObservedTargetState Observed = ObservedTargetState::Neutral;
    ActionPhase SelfPhase = ActionPhase::Idle;
    bool HasTarget = false;
    bool SeesTarget = false;
    bool TargetAlive = false;
    bool PathClear = true;
    bool AttackReady = true;
    bool Exhausted = false;
    bool HasLastAttack = false;
};

[[nodiscard]] const char* ObservedTargetStateName(ObservedTargetState state);
[[nodiscard]] const char* AttackRejectReasonName(AttackRejectReason reason);
[[nodiscard]] ObservedTargetState ObserveCombatPhase(ActionPhase phase, bool seesTarget);
[[nodiscard]] f32 AttackGeometricReach(const AttackDef& attack, f32 targetRadius, f32 extraTravel);
[[nodiscard]] f32 AttackIdealDistance(const AttackDef& attack, f32 targetRadius, f32 extraTravel);
[[nodiscard]] EngagementBand MakeEngagementBand(const AttackDef& primary, f32 targetRadius);
[[nodiscard]] i32 CollectEnemyAttacks(EntityKind kind, AttackId* attacks, i32 capacity);
[[nodiscard]] f32 AttackExtraTravel(const AttackDef& attack, f32 moveSpeed, f32 timingMul);
[[nodiscard]] bool AttackAligned(const AttackDef& attack, Emerald::Vec2 origin, Emerald::Vec2 facing,
                                 Emerald::Vec2 target);
[[nodiscard]] f32 AttackAlignmentScore(const AttackDef& attack, Emerald::Vec2 origin,
                                       Emerald::Vec2 facing, Emerald::Vec2 target);
[[nodiscard]] f32 OpportunityScore(ObservedTargetState observed, const AttackDef& attack);
void EvaluateAttackCandidate(const AttackDef& attack, const CombatQuery& query,
                             AttackCandidateEval& eval);
[[nodiscard]] i32 SelectAttackCandidate(const AttackCandidateEval* candidates, i32 count,
                                        bool requireAffordable);
[[nodiscard]] i32 SelectIntendedAttack(const AttackCandidateEval* candidates, i32 count);
void FillRepositionCandidates(Emerald::Vec2 target, f32 idealDistance, u32 enemyId,
                              Emerald::Vec2* candidates, i32 count);
[[nodiscard]] f32 ScoreRepositionCandidate(Emerald::Vec2 self, Emerald::Vec2 candidate,
                                           Emerald::Vec2 target, f32 idealDistance,
                                           f32 nearestOther);
[[nodiscard]] Emerald::Vec2 CreateDistanceDestination(Emerald::Vec2 self, Emerald::Vec2 target,
                                                      f32 idealDistance);

} // namespace Graveweight
