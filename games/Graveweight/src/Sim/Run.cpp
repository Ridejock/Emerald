#include "Sim/Run.h"

#include <chrono>
#include <string>

#include "Sim/Rng.h"

namespace Graveweight {

u64 DeriveFloorSeed(u64 runSeed, i32 floorIndex)
{
    const u64 index_ = static_cast<u64>(floorIndex < 1 ? 1 : floorIndex);
    return MixSeed(runSeed, 0xF1000000ull ^ (index_ * 0x9E3779B97F4A7C15ull));
}

u64 MakeRunSeed()
{
    const u64 ticks_ =
        static_cast<u64>(std::chrono::steady_clock::now().time_since_epoch().count());
    static u64 sequence_ = 0;
    ++sequence_;
    return MixSeed(ticks_, sequence_ + 0xD1A7008ull);
}

std::string FormatSurvivalTime(f32 seconds)
{
    const f32 clamped_ = seconds > 0.0f ? seconds : 0.0f;
    const i32 total_ = static_cast<i32>(clamped_ + 0.5f);
    const i32 minutes_ = total_ / 60;
    const i32 remain_ = total_ % 60;
    return std::to_string(minutes_) + "m " + std::to_string(remain_) + "s";
}

std::string FormatCarriedGold(f32 gold)
{
    const f32 clamped_ = gold > 0.0f ? gold : 0.0f;
    const i32 whole_ = static_cast<i32>(clamped_ + 0.5f);
    return std::to_string(whole_) + " g";
}

std::string FormatCarriedWeight(f32 weight)
{
    const f32 clamped_ = weight > 0.0f ? weight : 0.0f;
    const i32 whole_ = static_cast<i32>(clamped_ + 0.5f);
    return std::to_string(whole_) + " wt";
}

std::vector<std::string> FormatDescentLines(const DescentBrief& brief)
{
    const std::string packs_ =
        std::to_string(brief.AbandonedBackpacks) +
        (brief.AbandonedBackpacks == 1 ? std::string(" abandoned backpack")
                                       : std::string(" abandoned backpacks"));
    return {
        "Descend to Floor " + std::to_string(brief.NextFloor) + "?",
        brief.HasEquippedBackpack ? brief.BackpackName : std::string("No backpack"),
        "Contents will accompany you.",
        packs_,
        "Remain on the current floor.",
        "Gold carried forward",
        FormatCarriedGold(brief.GoldCarried),
        "Current encumbrance",
        TierName(brief.Encumbrance),
        kDescentWarning,
        "Stay",
        "Descend",
    };
}

std::vector<std::string> FormatRunSummaryLines(const RunStatistics& stats)
{
    return {
        kRunTitle,
        kRunEpitaph,
        "Floor reached",
        std::to_string(stats.FloorReached),
        "Survival time",
        FormatSurvivalTime(stats.SurvivalSeconds),
        "Enemies defeated",
        std::to_string(stats.EnemiesDefeated),
        "Bosses defeated",
        std::to_string(stats.BossesDefeated),
        "Gold earned",
        FormatCarriedGold(stats.GoldEarned),
        "Gold remaining",
        FormatCarriedGold(stats.GoldRemaining),
        "Peak carried weight",
        FormatCarriedWeight(stats.PeakCarriedWeight),
        "Masterwork items discovered",
        std::to_string(stats.MasterworkItemsDiscovered),
        "Begin New Run",
    };
}

} // namespace Graveweight
