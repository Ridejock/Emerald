#pragma once

// Shared Graveweight AI identifiers. Behaviors stay data; later tactics add rows here
// without changing the decision pipeline.

#include <Emerald/Core/Defines.h>

namespace Graveweight {

enum class EnemyAiState : u8 {
    Idle,
    Alert,
    Pursue,
    Attack,
    Scavenge,
    Escape,
    Return,
    Recovery,
    Investigate,
    Search,
    HoldPosition,
    Reposition,
    CreateDistance,
    Retreat
};

inline constexpr i32 kAiBehaviorCount = 14;
inline constexpr f32 kAiDecisionInterval = 0.10f;
inline constexpr i32 kAiDecisionTicks = 12;
inline constexpr f32 kAiCommitSeconds = 0.30f;
inline constexpr f32 kAiSwitchAdvantage = 0.15f;
inline constexpr f32 kAiHomeArriveDistance = 18.0f;
inline constexpr u32 kAiNoTarget = 0;
inline constexpr i32 kSimTicksPerSecond = 120;
inline constexpr i32 kPerceptionTicks = kAiDecisionTicks;

enum class AwarenessState : u8 { Unaware, Suspicious, Engaged, Searching };

enum class StimulusKind : u8 {
    None,
    Vision,
    Proximity,
    Hearing,
    Damage,
    Memory,
    Loot,
    ChamberSeal
};

enum class NoiseCategory : u8 {
    Dodge,
    LightAttack,
    HeavyAttack,
    WeaponImpact,
    GuardBreak,
    BackpackDropped,
    WardenHammerImpact
};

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
    NotRecovering,
    Unaware,
    NotSearching,
    NoMemory,
    PoorAlignment,
    Obstructed,
    AttackUnavailable,
    CombatStateLocked,
    TooFar,
    TooClose,
    NoBenefit,
    RepositionLimited,
    RetreatDisabled,
    BelowRetreatThreshold,
    NoPerceivedThreat,
    Cornered,
    ReengageCooldown
};

[[nodiscard]] const char* AiBehaviorName(EnemyAiState behavior);
[[nodiscard]] const char* AiRejectReasonName(AiRejectReason reason);
[[nodiscard]] const char* AwarenessStateName(AwarenessState awareness);
[[nodiscard]] const char* StimulusKindName(StimulusKind stimulus);
[[nodiscard]] const char* NoiseCategoryName(NoiseCategory category);
[[nodiscard]] i32 AiBehaviorIndex(EnemyAiState behavior);
[[nodiscard]] EnemyAiState AiBehaviorFromIndex(i32 index);
[[nodiscard]] f32 AiClamp01(f32 value);
[[nodiscard]] i32 SecondsToSimTicks(f32 seconds);

} // namespace Graveweight
