#pragma once

// After-action conservation ledger. Initial strength must equal fit active
// plus withdrawn alive plus out of fight. Routed units still on the field
// count as fit-but-routed and are not counted twice.

#include <vector>

#include "NationUnborn/BattleState.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

struct SideLedger {
    i32 m_Side = 0;
    i32 m_InitialStrength = 0;
    i32 m_FitActive = 0;
    i32 m_FitRouted = 0;
    i32 m_WithdrawnAlive = 0;
    i32 m_OutOfFight = 0;
    i32 m_AmmoSpent = 0;
    i32 m_AmmoRemaining = 0;
};

// Exact per-unit remainder for later campaign handoff. Values are copied from
// live battle state and are never clamped or reset at battle end.
struct UnitBattleSummary {
    i32 m_Id = 0;
    i32 m_Side = 0;
    i32 m_InitialStrength = 0;
    i32 m_RemainingStrength = 0;
    i32 m_Casualties = 0;
    i32 m_AmmoRemaining = 0;
    i32 m_AmmoSpent = 0;
    i32 m_Fatigue = 0;
    i32 m_Cohesion = 0;
    i32 m_Morale = 0;
    bool m_Routed = false;
    bool m_Withdrawn = false;
    bool m_Destroyed = false;
};

struct BattleReport {
    BattleOutcome m_Outcome{};
    std::vector<SideLedger> m_Sides;
    std::vector<UnitBattleSummary> m_Units;
    bool m_Reconciled = false;
    bool m_AmmoNonNegative = false;
    bool m_EventsUseLiveIds = false;
    bool m_UnitSummariesMatchState = false;
};

[[nodiscard]] BattleReport BuildBattleReport(const BattleState& state);
[[nodiscard]] bool LedgerReconciles(const BattleReport& report);

} // namespace NationUnborn
