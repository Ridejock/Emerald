#pragma once

// Utility evaluation and deterministic selection. Eligibility, scores, and tie-breaks live
// here so Arena only supplies a filled blackboard.

#include "Sim/Ai/AiPersonality.h"
#include "Sim/Ai/AiRuntime.h"

namespace Graveweight {

void EvaluateAiBehaviors(const AiBlackboard& board, const AiPersonality& personality,
                         AiCandidateEval* candidates);
[[nodiscard]] EnemyAiState SelectAiBehavior(const AiBlackboard& board, const AiRuntime& runtime,
                                            const AiCandidateEval* candidates, bool currentValid,
                                            bool criticalEvent);
[[nodiscard]] bool AiCurrentBehaviorValid(const AiBlackboard& board, EnemyAiState behavior);
[[nodiscard]] bool AiShouldEvaluate(const AiRuntime& runtime, u32 simTick, bool criticalEvent);

} // namespace Graveweight
