#pragma once

// One continuous Graveweight run: the seed, the floor it has reached, and the
// statistics the summary reads when the run ends. Floor layout stays in Dungeon.

#include <string>
#include <vector>

#include "Sim/Weight.h"

namespace Graveweight {

enum class RunStatus : u8 { Inactive, Active, Deceased };

struct RunStatistics {
    i32 FloorReached = 0;
    f32 SurvivalSeconds = 0.0f;
    i32 EnemiesDefeated = 0;
    i32 BossesDefeated = 0;
    f32 GoldEarned = 0.0f;
    f32 GoldRemaining = 0.0f;
    f32 PeakCarriedWeight = 0.0f;
    i32 MasterworkItemsDiscovered = 0;
};

struct RunState {
    RunStatus Status = RunStatus::Inactive;
    u64 Seed = 0;
    i32 FloorIndex = 0; // 1-based while a run is active
    u64 FloorSeed = 0;
    RunStatistics Stats{};
};

// What the descent confirmation shows. The strings below are the panel copy.
struct DescentBrief {
    i32 NextFloor = 1;
    bool HasEquippedBackpack = false;
    std::string BackpackName;
    i32 AbandonedBackpacks = 0;
    f32 GoldCarried = 0.0f;
    WeightTier Encumbrance = WeightTier::Light;
};

inline constexpr const char* kRunTitle = "GRAVEWEIGHT";
inline constexpr const char* kRunEpitaph = "Your burden became your grave.";
inline constexpr const char* kDescentWarning =
    "All possessions left behind will be permanently lost upon descending.";

// Floor N is MixSeed(run, floor). The same pair always rebuilds the same dungeon.
[[nodiscard]] u64 DeriveFloorSeed(u64 runSeed, i32 floorIndex);
// A fresh run seed. Tests pass an explicit seed into BeginRun instead of this.
[[nodiscard]] u64 MakeRunSeed();

[[nodiscard]] std::string FormatSurvivalTime(f32 seconds);
[[nodiscard]] std::string FormatCarriedGold(f32 gold);
[[nodiscard]] std::string FormatCarriedWeight(f32 weight);
[[nodiscard]] std::vector<std::string> FormatDescentLines(const DescentBrief& brief);
[[nodiscard]] std::vector<std::string> FormatRunSummaryLines(const RunStatistics& stats);

} // namespace Graveweight
