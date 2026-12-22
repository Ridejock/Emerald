#pragma once

// Mutable per-enemy decision state. Personality data stays shared and immutable.

#include "Sim/Ai/AiBlackboard.h"
#include "Sim/Ai/AiCombat.h"
#include "Sim/Ai/AiPerception.h"
#include "Sim/Ai/AiTypes.h"

namespace Graveweight {

inline constexpr i32 kAiDamageHistoryCount = 8;

struct DamageSample {
    u32 Tick = 0;
    f32 Amount = 0.0f;
};

struct AiCandidateEval {
    EnemyAiState Behavior = EnemyAiState::Idle;
    f32 Score = 0.0f;
    f32 BaseScore = 0.0f;
    f32 Modifier = 1.0f;
    bool Eligible = false;
    AiRejectReason Reject = AiRejectReason::None;
};

struct AiRuntime {
    AiBlackboard Board{};
    PerceptionMemory Memory{};
    AiCandidateEval Candidates[kAiBehaviorCount]{};
    AttackCandidateEval AttackCandidates[kAiMaxAttacks]{};
    Emerald::Vec2 RepositionCandidates[kAiRepositionCandidateCount]{};
    bool RepositionValid[kAiRepositionCandidateCount]{};
    EnemyAiState Behavior = EnemyAiState::Idle;
    AttackId SelectedAttack = AttackId::UnarmedLight;
    AttackId LastAttack = AttackId::UnarmedLight;
    ObservedTargetState ObservedCommitted = ObservedTargetState::LostContact;
    ObservedTargetState ObservedPending = ObservedTargetState::LostContact;
    Emerald::Vec2 CombatDestination{};
    Emerald::Vec2 RetreatDestination{};
    DamageSample DamageHistory[kAiDamageHistoryCount]{};
    f32 ReactionRemaining = 0.0f;
    f32 RepositionElapsed = 0.0f;
    f32 LastRepositionDistance = 0.0f;
    f32 Danger = 0.0f;
    f32 RecentDamage = 0.0f;
    f32 RetreatElapsed = 0.0f;
    f32 ReengageCooldownRemaining = 0.0f;
    i32 DamageHistoryCount = 0;
    i32 AttackCount = 0;
    i32 SelectedAttackIndex = -1;
    i32 SelectedCandidate = -1;
    f32 CommitmentRemaining = 0.0f;
    f32 DecisionCooldown = 0.0f;
    u32 LastDecisionTick = 0;
    u32 LastReactionTick = 0;
    u32 LastPersonalityTick = 0;
    u32 DecisionCount = 0;
    i32 DecisionPhase = 0;
    bool NeedsImmediateDecision = true;
    bool NeedsImmediatePerception = true;
    bool CombatCommitted = false;
    bool HasLastAttack = false;
    bool HasCombatDestination = false;
    bool RepositionFailed = false;
    bool RetreatLatched = false;
    bool HasRetreatDestination = false;
    bool RetreatCornered = false;
};

void ResetAiRuntime(AiRuntime& runtime, u32 entityId);
[[nodiscard]] bool AiBehaviorIsOrdinary(EnemyAiState behavior);
[[nodiscard]] bool AiCombatPhaseCommitted(u8 phaseValue);

} // namespace Graveweight
