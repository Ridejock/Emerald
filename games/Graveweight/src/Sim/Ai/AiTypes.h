#pragma once

// Shared Graveweight AI identifiers. Behaviors stay data; later tactics add rows here
// without changing the decision pipeline.

#include <Emerald/Core/Defines.h>

namespace Graveweight {

enum class EnemyAiState : u8 { Idle, Alert, Pursue, Attack, Scavenge, Escape, Return, Recovery };

inline constexpr i32 kAiBehaviorCount = 8;
inline constexpr f32 kAiDecisionInterval = 0.10f;
inline constexpr i32 kAiDecisionTicks = 12;
inline constexpr f32 kAiCommitSeconds = 0.30f;
inline constexpr f32 kAiSwitchAdvantage = 0.15f;
inline constexpr f32 kAiHomeArriveDistance = 18.0f;
inline constexpr u32 kAiNoTarget = 0;

enum class AiRejectReason : u8 {
    None,
    Dead,
    Dormant,
    NoTarget,
    TargetInvalid,
    TargetLost,
    OutOfRange,
    NoLoot,
    NotSeekingLoot,
    NotCarryingLoot,
    CarryingLoot,
    AtHome,
    NoNoise,
    InsufficientStamina,
    CombatCommitted,
    PersonalityDisabled,
    Recovering,
    NotRecovering
};

[[nodiscard]] const char* AiBehaviorName(EnemyAiState behavior);
[[nodiscard]] const char* AiRejectReasonName(AiRejectReason reason);
[[nodiscard]] i32 AiBehaviorIndex(EnemyAiState behavior);
[[nodiscard]] EnemyAiState AiBehaviorFromIndex(i32 index);
[[nodiscard]] f32 AiClamp01(f32 value);

} // namespace Graveweight
