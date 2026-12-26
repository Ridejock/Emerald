#include "NationUnborn/Report.h"

#include <algorithm>
#include <map>

namespace NationUnborn {

namespace {

bool IsKnownSide(const BattleState& state, i32 side)
{
    for (const FactionDef& faction_ : state.GetScenario().m_Factions) {
        if (faction_.m_Id == side)
            return true;
    }
    return false;
}

bool EventIdsAreValid(const BattleState& state, const BattleEvent& event)
{
    if (event.m_Kind == EventKind::BattleEnded) {
        if (event.m_UnitId != 0 && state.FindUnit(event.m_UnitId) == nullptr)
            return false;
        return event.m_OtherId == 0 || IsKnownSide(state, event.m_OtherId);
    }
    if (event.m_Kind == EventKind::ObjectiveHeld) {
        if (event.m_UnitId != 0 && state.FindUnit(event.m_UnitId) == nullptr)
            return false;
        return event.m_OtherId == 0 || IsKnownSide(state, event.m_OtherId);
    }
    if (event.m_UnitId != 0 && state.FindUnit(event.m_UnitId) == nullptr)
        return false;
    if (event.m_OtherId != 0 && state.FindUnit(event.m_OtherId) == nullptr)
        return false;
    return true;
}

} // namespace

BattleReport BuildBattleReport(const BattleState& state)
{
    BattleReport report_;
    report_.m_Outcome = state.GetOutcome();
    std::map<i32, SideLedger> sides_;
    for (const FactionDef& faction_ : state.GetScenario().m_Factions) {
        SideLedger ledger_;
        ledger_.m_Side = faction_.m_Id;
        sides_[faction_.m_Id] = ledger_;
    }

    report_.m_AmmoNonNegative = true;
    report_.m_UnitSummariesMatchState = true;
    for (const UnitState& unit_ : state.GetUnits()) {
        SideLedger& ledger_ = sides_[unit_.m_Side];
        ledger_.m_Side = unit_.m_Side;
        const i32 initial_ = unit_.m_InitialStrength > 0 ? unit_.m_InitialStrength
                                                         : unit_.m_Strength + unit_.m_OutOfFight;
        ledger_.m_InitialStrength += initial_;
        if (unit_.m_Ammo < 0)
            report_.m_AmmoNonNegative = false;
        ledger_.m_AmmoRemaining += unit_.m_Ammo < 0 ? 0 : unit_.m_Ammo;
        ledger_.m_AmmoSpent += unit_.m_AmmoSpent;

        UnitBattleSummary summary_;
        summary_.m_Id = unit_.m_Id;
        summary_.m_Side = unit_.m_Side;
        summary_.m_InitialStrength = initial_;
        summary_.m_RemainingStrength = unit_.m_Strength;
        summary_.m_Casualties = unit_.m_OutOfFight;
        summary_.m_AmmoRemaining = unit_.m_Ammo;
        summary_.m_AmmoSpent = unit_.m_AmmoSpent;
        summary_.m_Fatigue = unit_.m_Fatigue;
        summary_.m_Cohesion = unit_.m_Cohesion;
        summary_.m_Morale = unit_.m_Morale;
        summary_.m_Routed = unit_.m_Routed;
        summary_.m_Withdrawn = unit_.m_Withdrawn;
        summary_.m_Destroyed = unit_.m_Destroyed;
        report_.m_Units.push_back(summary_);
        if (summary_.m_RemainingStrength != unit_.m_Strength ||
            summary_.m_Casualties != unit_.m_OutOfFight ||
            summary_.m_AmmoRemaining != unit_.m_Ammo || summary_.m_Fatigue != unit_.m_Fatigue ||
            summary_.m_Cohesion != unit_.m_Cohesion || summary_.m_Morale != unit_.m_Morale)
            report_.m_UnitSummariesMatchState = false;
        if (initial_ != unit_.m_Strength + unit_.m_OutOfFight && !unit_.m_Withdrawn)
            report_.m_UnitSummariesMatchState = false;
        if (unit_.m_Withdrawn && initial_ != unit_.m_Strength + unit_.m_OutOfFight)
            report_.m_UnitSummariesMatchState = false;

        if (unit_.m_Withdrawn) {
            ledger_.m_WithdrawnAlive += unit_.m_Strength;
            ledger_.m_OutOfFight += unit_.m_OutOfFight;
            continue;
        }
        if (unit_.m_Destroyed || unit_.m_Surrendered || unit_.m_Strength <= 0) {
            ledger_.m_OutOfFight += unit_.m_OutOfFight > 0 ? unit_.m_OutOfFight : initial_;
            continue;
        }
        if (unit_.m_Routed)
            ledger_.m_FitRouted += unit_.m_Strength;
        else
            ledger_.m_FitActive += unit_.m_Strength;
        ledger_.m_OutOfFight += unit_.m_OutOfFight;
    }
    std::sort(
        report_.m_Units.begin(), report_.m_Units.end(),
        [](const UnitBattleSummary& a, const UnitBattleSummary& b) { return a.m_Id < b.m_Id; });

    report_.m_EventsUseLiveIds = true;
    for (const BattleEvent& event_ : state.GetEvents()) {
        if (!EventIdsAreValid(state, event_))
            report_.m_EventsUseLiveIds = false;
    }

    for (const auto& row_ : sides_)
        report_.m_Sides.push_back(row_.second);
    std::sort(report_.m_Sides.begin(), report_.m_Sides.end(),
              [](const SideLedger& a, const SideLedger& b) { return a.m_Side < b.m_Side; });
    report_.m_Reconciled = LedgerReconciles(report_) && report_.m_AmmoNonNegative &&
                           report_.m_EventsUseLiveIds && report_.m_UnitSummariesMatchState;
    return report_;
}

bool LedgerReconciles(const BattleReport& report)
{
    if (!report.m_AmmoNonNegative || !report.m_EventsUseLiveIds)
        return false;
    for (const SideLedger& side_ : report.m_Sides) {
        if (side_.m_FitActive < 0 || side_.m_FitRouted < 0 || side_.m_WithdrawnAlive < 0 ||
            side_.m_OutOfFight < 0)
            return false;
        if (side_.m_InitialStrength !=
            side_.m_FitActive + side_.m_FitRouted + side_.m_WithdrawnAlive + side_.m_OutOfFight)
            return false;
    }
    return true;
}

} // namespace NationUnborn
