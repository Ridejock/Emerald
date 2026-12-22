#pragma once

// Shared vision, hearing, awareness, and target memory. Perception writes the blackboard;
// utility evaluation never reads hidden world positions.

#include <Emerald/Math/Vec2.h>

#include "Sim/Ai/AiTypes.h"

namespace Graveweight {

enum class EntityKind : u8;

inline constexpr f32 kAwarenessDetectSeconds = 0.60f;
inline constexpr f32 kAwarenessSuspicionThreshold = 0.25f;
inline constexpr f32 kAwarenessEngageThreshold = 1.00f;
inline constexpr f32 kAwarenessDecayPerSecond = 0.25f;
inline constexpr f32 kHearingAwarenessCap = 0.50f;
inline constexpr i32 kNoiseEventLifetimeTicks = kAiDecisionTicks;
inline constexpr f32 kSearchArriveDistance = 18.0f;
inline constexpr i32 kSearchRingTiles = 3;

struct PerceptionProfile {
    f32 VisionRangeTiles = 5.0f;
    f32 FieldOfViewDeg = 120.0f;
    f32 ProximityTiles = 1.0f;
    f32 HostileMemorySeconds = 8.0f;
    f32 LocalSearchSeconds = 4.0f;
};

struct NoiseEvent {
    Emerald::Vec2 Origin{};
    NoiseCategory Category = NoiseCategory::LightAttack;
    f32 Radius = 0.0f;
    u32 SourceId = 0;
    u32 Tick = 0;
};

struct PerceptionMemory {
    AwarenessState Awareness = AwarenessState::Unaware;
    f32 AwarenessMeter = 0.0f;
    StimulusKind LastStimulus = StimulusKind::None;
    Emerald::Vec2 LastKnownTarget{};
    Emerald::Vec2 LastHeardPosition{};
    Emerald::Vec2 RememberedLoot{};
    Emerald::Vec2 SearchDestination{};
    u32 LastObservationTick = 0;
    u32 MemoryExpireTick = 0;
    u32 SearchExpireTick = 0;
    u32 LastPerceptionTick = 0;
    u32 LastHeardTick = 0;
    i32 SearchIndex = 0;
    bool VisualContact = false;
    bool ProximityContact = false;
    bool HasLastKnownTarget = false;
    bool HasHeardNoise = false;
    bool HasRememberedLoot = false;
    bool HasSearchDestination = false;
    bool SearchActive = false;
    bool ConfirmedHostile = false;
    bool HeardThisSample = false;
};

[[nodiscard]] const PerceptionProfile& GetPerceptionProfile(EntityKind kind);
[[nodiscard]] f32 NoiseRadiusTiles(NoiseCategory category);
[[nodiscard]] f32 PerceptionRangeWorld(f32 tiles, f32 tileSize);
[[nodiscard]] bool InFieldOfView(Emerald::Vec2 observer, Emerald::Vec2 facing, Emerald::Vec2 target,
                                 f32 fieldOfViewDeg);
[[nodiscard]] bool VisionCanSee(Emerald::Vec2 observer, Emerald::Vec2 facing, Emerald::Vec2 target,
                                const PerceptionProfile& profile, f32 tileSize, bool hasLineOfSight);
[[nodiscard]] bool ProximityCanNotice(Emerald::Vec2 observer, Emerald::Vec2 target,
                                      const PerceptionProfile& profile, f32 tileSize,
                                      bool hasLineOfSight);
[[nodiscard]] bool HearingCanHear(Emerald::Vec2 observer, const NoiseEvent& noise, bool hasLineOfSight);
void ResetPerceptionMemory(PerceptionMemory& memory);
void AccumulateVisualAwareness(PerceptionMemory& memory, f32 elapsedSeconds);
void DecayUnconfirmedAwareness(PerceptionMemory& memory, f32 elapsedSeconds);
void ApplyHearingSuspicion(PerceptionMemory& memory);
void ConfirmHostileAwareness(PerceptionMemory& memory, StimulusKind stimulus, u32 tick,
                             const PerceptionProfile& profile);
void LoseVisualContact(PerceptionMemory& memory, u32 tick, const PerceptionProfile& profile);
void ExpireMemoryIfNeeded(PerceptionMemory& memory, u32 tick);
void RefreshAwarenessState(PerceptionMemory& memory);
[[nodiscard]] i32 MemoryRemainingTicks(const PerceptionMemory& memory, u32 tick);
[[nodiscard]] i32 SearchRemainingTicks(const PerceptionMemory& memory, u32 tick);
[[nodiscard]] i32 ObservationAgeTicks(const PerceptionMemory& memory, u32 tick);
[[nodiscard]] Emerald::Vec2 ChooseSearchDestination(Emerald::Vec2 lastKnown, u32 enemyId,
                                                    i32 searchIndex, f32 tileSize);

} // namespace Graveweight
