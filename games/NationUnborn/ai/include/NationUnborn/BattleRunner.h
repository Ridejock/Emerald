#pragma once

// Shared planning/resolution loop for manual, delegated, and headless runners.
// All three submit orders through Battle and resolve with the same engine.

#include <string>
#include <vector>

#include "NationUnborn/Battle.h"
#include "NationUnborn/Controller.h"
#include "NationUnborn/Replay.h"
#include "NationUnborn/Report.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

struct RunnerResult {
    bool m_Ok = false;
    std::string m_Error;
    ContentHash m_Hash = 0;
    BattleReport m_Report{};
    ReplayFile m_Replay{};
    i32 m_Turns = 0;
    std::vector<BattleEvent> m_Events;
};

[[nodiscard]] bool ApplyCommittedTurn(Battle& battle, const CommittedTurn& turn,
                                      std::string& error);
[[nodiscard]] RunnerResult RunControllers(Battle& battle, Controller& sideA, Controller& sideB);
[[nodiscard]] RunnerResult RunCommittedTrace(Battle& battle,
                                             const std::vector<CommittedTurn>& turns);
[[nodiscard]] RunnerResult RunAiBattle(const RulesProfile& rules, Scenario scenario,
                                       const AiProfile& ai, const std::string& presetA,
                                       const std::string& presetB, ControllerKind kindA,
                                       ControllerKind kindB);

} // namespace NationUnborn
