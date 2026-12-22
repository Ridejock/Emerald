#include "Sim/Ai/AiPerception.h"

#include <cmath>

#include <Emerald/Math/Math.h>

#include "Sim/Dungeon.h"
#include "Sim/Entity.h"

namespace Graveweight {

namespace {

using Emerald::Distance;
using Emerald::Dot;
using Emerald::LengthSquared;
using Emerald::Normalize;
using Emerald::Vec2;

constexpr PerceptionProfile kSkeletonPerception{5.0f, 120.0f, 1.0f, 8.0f, 4.0f};
constexpr PerceptionProfile kGoblinPerception{6.0f, 150.0f, 1.0f, 12.0f, 6.0f};
constexpr PerceptionProfile kRatPerception{4.0f, 180.0f, 1.5f, 4.0f, 2.0f};
constexpr PerceptionProfile kWardenPerception{6.0f, 120.0f, 1.5f, 15.0f, 6.0f};
constexpr PerceptionProfile kFallbackPerception{5.0f, 120.0f, 1.0f, 8.0f, 4.0f};

constexpr i32 kSearchOffsets[][2] = {
    {1, 0},  {-1, 0}, {0, 1},  {0, -1}, {1, 1},   {1, -1}, {-1, 1}, {-1, -1},
    {2, 0},  {-2, 0}, {0, 2},  {0, -2}, {2, 1},   {2, -1}, {-2, 1}, {-2, -1},
    {1, 2},  {1, -2}, {-1, 2}, {-1, -2}, {2, 2},  {2, -2}, {-2, 2}, {-2, -2},
    {3, 0},  {-3, 0}, {0, 3},  {0, -3}, {3, 1},   {3, -1}, {-3, 1}, {-3, -1},
    {1, 3},  {1, -3}, {-1, 3}, {-1, -3}, {3, 2},  {3, -2}, {-3, 2}, {-3, -2},
    {2, 3},  {2, -3}, {-2, 3}, {-2, -3}, {3, 3},  {3, -3}, {-3, 3}, {-3, -3}};

} // namespace

const PerceptionProfile& GetPerceptionProfile(EntityKind kind)
{
    switch (kind) {
    case EntityKind::Skeleton:
        return kSkeletonPerception;
    case EntityKind::Goblin:
        return kGoblinPerception;
    case EntityKind::Rat:
        return kRatPerception;
    case EntityKind::Warden:
        return kWardenPerception;
    case EntityKind::Player:
        break;
    }
    return kFallbackPerception;
}

f32 NoiseRadiusTiles(NoiseCategory category)
{
    switch (category) {
    case NoiseCategory::Dodge:
        return 2.0f;
    case NoiseCategory::LightAttack:
        return 3.0f;
    case NoiseCategory::HeavyAttack:
        return 5.0f;
    case NoiseCategory::WeaponImpact:
        return 4.0f;
    case NoiseCategory::GuardBreak:
        return 5.0f;
    case NoiseCategory::BackpackDropped:
        return 2.0f;
    case NoiseCategory::WardenHammerImpact:
        return 7.0f;
    }
    return 0.0f;
}

f32 PerceptionRangeWorld(f32 tiles, f32 tileSize)
{
    return tiles * tileSize;
}

bool InFieldOfView(Vec2 observer, Vec2 facing, Vec2 target, f32 fieldOfViewDeg)
{
    const Vec2 delta_ = target - observer;
    if (LengthSquared(delta_) <= 0.0001f)
        return true;
    Vec2 face_ = facing;
    if (LengthSquared(face_) <= 0.0001f)
        face_ = {1.0f, 0.0f};
    else
        face_ = Normalize(face_);
    const Vec2 dir_ = Normalize(delta_);
    const f32 halfRad_ = fieldOfViewDeg * 0.5f * 0.01745329252f;
    const f32 minDot_ = std::cos(halfRad_);
    return Dot(face_, dir_) + 0.0001f >= minDot_;
}

bool VisionCanSee(Vec2 observer, Vec2 facing, Vec2 target, const PerceptionProfile& profile,
                  f32 tileSize, bool hasLineOfSight)
{
    if (!hasLineOfSight)
        return false;
    const f32 range_ = PerceptionRangeWorld(profile.VisionRangeTiles, tileSize);
    if (Distance(observer, target) > range_)
        return false;
    return InFieldOfView(observer, facing, target, profile.FieldOfViewDeg);
}

bool ProximityCanNotice(Vec2 observer, Vec2 target, const PerceptionProfile& profile, f32 tileSize,
                        bool hasLineOfSight)
{
    if (!hasLineOfSight)
        return false;
    const f32 range_ = PerceptionRangeWorld(profile.ProximityTiles, tileSize);
    return Distance(observer, target) <= range_;
}

bool HearingCanHear(Vec2 observer, const NoiseEvent& noise, bool hasLineOfSight)
{
    if (!hasLineOfSight)
        return false;
    return Distance(observer, noise.Origin) <= noise.Radius;
}

void ResetPerceptionMemory(PerceptionMemory& memory)
{
    memory = PerceptionMemory{};
}

void AccumulateVisualAwareness(PerceptionMemory& memory, f32 elapsedSeconds)
{
    if (elapsedSeconds <= 0.0f)
        return;
    memory.AwarenessMeter =
        AiClamp01(memory.AwarenessMeter + elapsedSeconds / kAwarenessDetectSeconds);
}

void DecayUnconfirmedAwareness(PerceptionMemory& memory, f32 elapsedSeconds)
{
    if (elapsedSeconds <= 0.0f)
        return;
    if (memory.ConfirmedHostile)
        return;
    memory.AwarenessMeter =
        AiClamp01(memory.AwarenessMeter - kAwarenessDecayPerSecond * elapsedSeconds);
}

void ApplyHearingSuspicion(PerceptionMemory& memory)
{
    if (memory.AwarenessMeter < kAwarenessSuspicionThreshold)
        memory.AwarenessMeter = kAwarenessSuspicionThreshold;
    if (!memory.ConfirmedHostile && memory.AwarenessMeter > kHearingAwarenessCap)
        memory.AwarenessMeter = kHearingAwarenessCap;
}

void ConfirmHostileAwareness(PerceptionMemory& memory, StimulusKind stimulus, u32 tick,
                             const PerceptionProfile& profile)
{
    memory.AwarenessMeter = kAwarenessEngageThreshold;
    memory.ConfirmedHostile = true;
    memory.Awareness = AwarenessState::Engaged;
    memory.LastStimulus = stimulus;
    memory.LastObservationTick = tick;
    memory.MemoryExpireTick = tick + static_cast<u32>(SecondsToSimTicks(profile.HostileMemorySeconds));
    memory.SearchActive = false;
    memory.HasSearchDestination = false;
    memory.SearchExpireTick = 0;
}

void LoseVisualContact(PerceptionMemory& memory, u32 tick, const PerceptionProfile& profile)
{
    memory.VisualContact = false;
    memory.ProximityContact = false;
    if (!memory.ConfirmedHostile || !memory.HasLastKnownTarget)
        return;
    memory.Awareness = AwarenessState::Searching;
    memory.LastStimulus = StimulusKind::Memory;
    if (memory.MemoryExpireTick == 0)
        memory.MemoryExpireTick =
            tick + static_cast<u32>(SecondsToSimTicks(profile.HostileMemorySeconds));
}

void ExpireMemoryIfNeeded(PerceptionMemory& memory, u32 tick)
{
    if (!memory.HasLastKnownTarget)
        return;
    if (memory.MemoryExpireTick != 0 && tick >= memory.MemoryExpireTick) {
        memory.HasLastKnownTarget = false;
        memory.ConfirmedHostile = false;
        memory.SearchActive = false;
        memory.HasSearchDestination = false;
        memory.AwarenessMeter = 0.0f;
        memory.Awareness = AwarenessState::Unaware;
        memory.LastStimulus = StimulusKind::None;
        memory.HasHeardNoise = false;
    }
}

void RefreshAwarenessState(PerceptionMemory& memory)
{
    if (memory.ConfirmedHostile && memory.VisualContact)
        memory.Awareness = AwarenessState::Engaged;
    else if (memory.ConfirmedHostile && memory.HasLastKnownTarget)
        memory.Awareness = AwarenessState::Searching;
    else if (memory.AwarenessMeter >= kAwarenessSuspicionThreshold || memory.HasHeardNoise)
        memory.Awareness = AwarenessState::Suspicious;
    else
        memory.Awareness = AwarenessState::Unaware;
}

i32 MemoryRemainingTicks(const PerceptionMemory& memory, u32 tick)
{
    if (!memory.HasLastKnownTarget || memory.MemoryExpireTick == 0)
        return 0;
    if (tick >= memory.MemoryExpireTick)
        return 0;
    return static_cast<i32>(memory.MemoryExpireTick - tick);
}

i32 SearchRemainingTicks(const PerceptionMemory& memory, u32 tick)
{
    if (!memory.SearchActive || memory.SearchExpireTick == 0)
        return 0;
    if (tick >= memory.SearchExpireTick)
        return 0;
    i32 remaining_ = static_cast<i32>(memory.SearchExpireTick - tick);
    const i32 memoryLeft_ = MemoryRemainingTicks(memory, tick);
    if (memoryLeft_ < remaining_)
        remaining_ = memoryLeft_;
    return remaining_;
}

i32 ObservationAgeTicks(const PerceptionMemory& memory, u32 tick)
{
    if (memory.LastObservationTick == 0 && !memory.HasLastKnownTarget)
        return -1;
    if (tick < memory.LastObservationTick)
        return 0;
    return static_cast<i32>(tick - memory.LastObservationTick);
}

Vec2 ChooseSearchDestination(Vec2 lastKnown, u32 enemyId, i32 searchIndex, f32 tileSize)
{
    const i32 count_ = static_cast<i32>(sizeof(kSearchOffsets) / sizeof(kSearchOffsets[0]));
    const i32 start_ = static_cast<i32>((enemyId + static_cast<u32>(searchIndex < 0 ? 0 : searchIndex)) %
                                        static_cast<u32>(count_));
    const i32 pick_ = (start_ + (searchIndex < 0 ? 0 : searchIndex)) % count_;
    const f32 tile_ = tileSize > 1.0f ? tileSize : kDungeonTileSize;
    return lastKnown + Vec2(static_cast<f32>(kSearchOffsets[pick_][0]) * tile_,
                            static_cast<f32>(kSearchOffsets[pick_][1]) * tile_);
}

} // namespace Graveweight
