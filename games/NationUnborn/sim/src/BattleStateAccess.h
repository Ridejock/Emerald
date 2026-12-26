#pragma once

// Private mutable access to BattleState. Not part of the public API.

#include "NationUnborn/BattleState.h"

namespace NationUnborn {

struct BattleStateAccess {
    static std::vector<UnitState>& Units(BattleState& state) { return state.m_Units; }
    static const std::vector<UnitState>& Units(const BattleState& state) { return state.m_Units; }
    static std::vector<BrigadeState>& Brigades(BattleState& state) { return state.m_Brigades; }
    static std::vector<BattleEvent>& Events(BattleState& state) { return state.m_Events; }
    static std::vector<BattleEvent>& FactionEventsA(BattleState& state)
    {
        return state.m_FactionEventsA;
    }
    static std::vector<BattleEvent>& FactionEventsB(BattleState& state)
    {
        return state.m_FactionEventsB;
    }
    static const std::vector<BattleEvent>& FactionEventsA(const BattleState& state)
    {
        return state.m_FactionEventsA;
    }
    static const std::vector<BattleEvent>& FactionEventsB(const BattleState& state)
    {
        return state.m_FactionEventsB;
    }
    static i32& Turn(BattleState& state) { return state.m_Turn; }
    static i32& Tick(BattleState& state) { return state.m_Tick; }
    static BattlePhase& Phase(BattleState& state) { return state.m_Phase; }
    static OrderSet& DraftA(BattleState& state) { return state.m_DraftA; }
    static OrderSet& DraftB(BattleState& state) { return state.m_DraftB; }
    static const OrderSet& DraftA(const BattleState& state) { return state.m_DraftA; }
    static const OrderSet& DraftB(const BattleState& state) { return state.m_DraftB; }
    static bool& HasDraftA(BattleState& state) { return state.m_HasDraftA; }
    static bool& HasDraftB(BattleState& state) { return state.m_HasDraftB; }
    static bool HasDraftA(const BattleState& state) { return state.m_HasDraftA; }
    static bool HasDraftB(const BattleState& state) { return state.m_HasDraftB; }
    static bool& CommittedA(BattleState& state) { return state.m_CommittedA; }
    static bool& CommittedB(BattleState& state) { return state.m_CommittedB; }
    static bool CommittedA(const BattleState& state) { return state.m_CommittedA; }
    static bool CommittedB(const BattleState& state) { return state.m_CommittedB; }
    static std::vector<RememberedContact>& MemoryA(BattleState& state) { return state.m_MemoryA; }
    static std::vector<RememberedContact>& MemoryB(BattleState& state) { return state.m_MemoryB; }
    static const std::vector<RememberedContact>& MemoryA(const BattleState& state)
    {
        return state.m_MemoryA;
    }
    static const std::vector<RememberedContact>& MemoryB(const BattleState& state)
    {
        return state.m_MemoryB;
    }
    static u64 Seed(const BattleState& state) { return state.m_Seed; }
    static u64& RngState(BattleState& state) { return state.m_RngState; }
    static u64 RngState(const BattleState& state) { return state.m_RngState; }
    static ContentHash RulesHash(const BattleState& state) { return state.m_RulesHash; }
    static ContentHash ScenarioHash(const BattleState& state) { return state.m_ScenarioHash; }
    static BattleOutcome& Outcome(BattleState& state) { return state.m_Outcome; }
    static const BattleOutcome& Outcome(const BattleState& state) { return state.m_Outcome; }
    static i32& ObjectiveHolder(BattleState& state) { return state.m_ObjectiveHolder; }
    static i32 ObjectiveHolder(const BattleState& state) { return state.m_ObjectiveHolder; }
    static i32& ObjectiveHoldTurns(BattleState& state) { return state.m_ObjectiveHoldTurns; }
    static i32 ObjectiveHoldTurns(const BattleState& state) { return state.m_ObjectiveHoldTurns; }
    static i32& BrokenTicksA(BattleState& state) { return state.m_BrokenTicksA; }
    static i32& BrokenTicksB(BattleState& state) { return state.m_BrokenTicksB; }
    static i32 BrokenTicksA(const BattleState& state) { return state.m_BrokenTicksA; }
    static i32 BrokenTicksB(const BattleState& state) { return state.m_BrokenTicksB; }
    static std::vector<i32>& InitialStrength(BattleState& state) { return state.m_InitialStrength; }
    static const std::vector<i32>& InitialStrength(const BattleState& state)
    {
        return state.m_InitialStrength;
    }
    static std::vector<i32>& InitialAmmo(BattleState& state) { return state.m_InitialAmmo; }
    static const std::vector<i32>& InitialAmmo(const BattleState& state)
    {
        return state.m_InitialAmmo;
    }
};

} // namespace NationUnborn
