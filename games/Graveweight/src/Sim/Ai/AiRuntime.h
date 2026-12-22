#pragma once

// Mutable per-enemy decision state. Personality data stays shared and immutable.

#include "Sim/Ai/AiBlackboard.h"
#include "Sim/Ai/AiPerception.h"
#include "Sim/Ai/AiTypes.h"

namespace Graveweight {

struct AiCandidateEval {
    EnemyAiState Behavior = EnemyAiState::Idle;
    f32 Score = 0.0f;
    bool Eligible = false;
    AiRejectReason Reject = AiRejectReason::None;
};

struct AiRuntime {
    AiBlackboard Board{};
    PerceptionMemory Memory{};
    AiCandidateEval Candidates[kAiBehaviorCount]{};
    EnemyAiState Behavior = EnemyAiState::Idle;
    f32 CommitmentRemaining = 0.0f;
    f32 DecisionCooldown = 0.0f;
    u32 LastDecisionTick = 0;
    u32 DecisionCount = 0;
    i32 DecisionPhase = 0;
    bool NeedsImmediateDecision = true;
    bool NeedsImmediatePerception = true;
    bool CombatCommitted = false;
};

void ResetAiRuntime(AiRuntime& runtime, u32 entityId);
[[nodiscard]] bool AiBehaviorIsOrdinary(EnemyAiState behavior);
[[nodiscard]] bool AiCombatPhaseCommitted(u8 phaseValue);

} // namespace Graveweight
