#pragma once

// Personality scaling, danger assessment, and shared retreat rules. Preferences stay
// immutable; danger, damage history, and retreat timers live on each enemy runtime.

#include <Emerald/Math/Vec2.h>

#include "Sim/Ai/AiPersonality.h"
#include "Sim/Ai/AiRuntime.h"
#include "Sim/Ai/AiTypes.h"

namespace Graveweight {

struct AiBlackboard;

inline constexpr f32 kAiPersonalityMulBase = 0.50f;
inline constexpr f32 kAiRetreatCommitSeconds = 0.75f;
inline constexpr f32 kAiRetreatMaxSeconds = 3.00f;
inline constexpr f32 kAiReengageCooldownSeconds = 2.00f;
inline constexpr f32 kAiDamageHistorySeconds = 2.00f;
inline constexpr f32 kAiRetreatDistance = 72.0f;
inline constexpr i32 kAiRetreatCandidateCount = 8;
inline constexpr f32 kAiDangerHealthWeight = 0.40f;
inline constexpr f32 kAiDangerDamageWeight = 0.35f;
inline constexpr f32 kAiDangerProximityWeight = 0.15f;
inline constexpr f32 kAiDangerObservedWeight = 0.10f;
// Own stamina is added on top of the original mix so injury-based retreat
// thresholds stay calibrated. Exhaustion counts as a full stamina threat.
inline constexpr f32 kAiDangerStaminaWeight = 0.20f;
inline constexpr f32 kAiThreatenedScavengeGreed = 0.50f;

[[nodiscard]] f32 PersonalityPreference(const AiPersonality& personality, EnemyAiState behavior,
                                        const AiBlackboard& board);
[[nodiscard]] f32 PersonalityModifier(f32 preference);
[[nodiscard]] f32 StaminaThreat(const AiBlackboard& board);
[[nodiscard]] f32 ComputeDanger(const AiBlackboard& board);
[[nodiscard]] bool UpdateRetreatLatch(bool latched, f32 danger, const AiPersonality& personality);
[[nodiscard]] f32 RecentDamageTotal(const DamageSample* samples, i32 count, u32 nowTick);
void RecordDamageSample(DamageSample* samples, i32& count, u32 tick, f32 amount);
void ExpireDamageHistory(DamageSample* samples, i32& count, u32 nowTick);
void FillRetreatCandidates(Emerald::Vec2 self, Emerald::Vec2 threat, u32 enemyId,
                           Emerald::Vec2* candidates, i32 count);
[[nodiscard]] f32 ScoreRetreatCandidate(Emerald::Vec2 self, Emerald::Vec2 candidate,
                                        Emerald::Vec2 threat);

} // namespace Graveweight
