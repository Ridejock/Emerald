#pragma once

// Versioned battle replay: initial setup identity, seed, committed orders, and
// the final canonical hash. Mid-resolution full saves remain deferred. Public
// headers never mention a JSON library.

#include <string>
#include <vector>

#include "NationUnborn/BattleState.h"
#include "NationUnborn/Hash.h"
#include "NationUnborn/Orders.h"
#include "NationUnborn/Types.h"
#include "NationUnborn/Validation.h"

namespace NationUnborn {

inline constexpr i32 kReplayVersion = 1;

struct ReplayFile {
    i32 m_SchemaVersion = 0;
    i32 m_ReplayVersion = 0;
    std::string m_RulesId;
    std::string m_RulesVersion;
    ContentHash m_RulesHash = 0;
    std::string m_ScenarioId;
    ContentHash m_ScenarioHash = 0;
    u64 m_Seed = 0;
    std::vector<CommittedTurn> m_CommittedTurns;
    ContentHash m_FinalHash = 0;
};

struct ReplayLoadResult {
    bool m_Ok = false;
    ReplayFile m_Replay{};
    ValidationReport m_Report{};
};

struct ReplayRunResult {
    bool m_Ok = false;
    BattleState m_State{};
    ContentHash m_FinalHash = 0;
    ValidationReport m_Report{};
};

[[nodiscard]] ReplayFile MakeReplay(const RulesProfile& rules, const Scenario& scenario,
                                    const BattleState& finished);
[[nodiscard]] std::string SerializeReplay(const ReplayFile& replay);
[[nodiscard]] ReplayLoadResult LoadReplayFromJson(std::string_view json);
[[nodiscard]] ReplayLoadResult LoadReplayFromFile(const std::string& path);
[[nodiscard]] bool SaveReplayToFile(const ReplayFile& replay, const std::string& path,
                                    std::string& error);
[[nodiscard]] ReplayRunResult ReplayBattle(const RulesProfile& rules, const Scenario& scenario,
                                           const ReplayFile& replay);

} // namespace NationUnborn
