#pragma once

// Zero-SDL playable battle session. The Emerald adapter and T21 tests submit
// orders through this path so interactive, delegated, and headless runners share
// one simulation. Rendering never mutates battle state.

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "NationUnborn/AiProfile.h"
#include "NationUnborn/Battle.h"
#include "NationUnborn/Controller.h"
#include "NationUnborn/Orders.h"
#include "NationUnborn/Replay.h"
#include "NationUnborn/Report.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

enum class SessionFixture : u8 { Synthetic, Playtest };

struct SessionLoadOptions {
    std::string m_ContentRoot;
    SessionFixture m_Fixture = SessionFixture::Playtest;
    i32 m_PlayerSide = 1;
    bool m_PlayerDelegated = false;
    std::string m_PlayerPreset = "basic";
    std::string m_OpponentPreset = "coordinated";
    u64 m_Seed = 0;
    bool m_HasSeed = false;
};

class BattleSession {
public:
    [[nodiscard]] bool Load(const SessionLoadOptions& options, std::string& error);
    [[nodiscard]] bool IsLoaded() const { return m_Battle != nullptr; }

    [[nodiscard]] Battle& GetBattle() { return *m_Battle; }
    [[nodiscard]] const Battle& GetBattle() const { return *m_Battle; }
    [[nodiscard]] i32 PlayerSide() const { return m_PlayerSide; }
    [[nodiscard]] i32 OpponentSide() const { return m_OpponentSide; }
    [[nodiscard]] bool PlayerDelegated() const { return m_PlayerDelegated; }
    void SetPlayerDelegated(bool delegated) { m_PlayerDelegated = delegated; }
    [[nodiscard]] bool CanEditOrders() const;

    [[nodiscard]] FactionView PlayerView() const;
    [[nodiscard]] const OrderSet& Draft() const { return m_Draft; }
    [[nodiscard]] bool HasPlayerOrders() const;
    [[nodiscard]] std::vector<UnitOrder> UnitQueue(i32 unitId) const;
    void ClearDraft();
    void CancelUnitOrders(i32 unitId);
    void CancelLastUnitOrder(i32 unitId);
    [[nodiscard]] OrderValidation QueueUnitOrder(const UnitOrder& order);
    [[nodiscard]] OrderValidation QueueBrigadeOrder(const BrigadeOrder& order);
    [[nodiscard]] PathResult PreviewMove(i32 unitId, Hex dest) const;
    [[nodiscard]] Hex PredictedHex(i32 unitId) const;
    [[nodiscard]] Formation PredictedFormation(i32 unitId) const;
    [[nodiscard]] i32 EstimateMoveTicks(i32 unitId, const PathResult& path) const;
    [[nodiscard]] std::string FormatOrder(const UnitOrder& order) const;

    // Commits the player's draft (merged with delegation) and the opposing AI,
    // then resolves the turn. Empty player drafts require `confirmUnset`.
    [[nodiscard]] bool CommitPlanning(bool confirmUnset, std::string& error);
    [[nodiscard]] bool StepResolutionTick(std::string& error);
    void ResolveImmediately();
    void SyncTimeline();

    [[nodiscard]] bool ApplyCommittedTrace(const std::vector<CommittedTurn>& turns,
                                           std::string& error);
    [[nodiscard]] bool RunDelegatedToEnd(std::string& error);

    [[nodiscard]] ContentHash Hash() const;
    [[nodiscard]] BattleReport Report() const;
    [[nodiscard]] ReplayFile MakeReplayFile() const;
    [[nodiscard]] bool SaveReplay(const std::string& path, std::string& error) const;
    [[nodiscard]] bool LoadReplay(const std::string& path, std::string& error);

    [[nodiscard]] const RulesProfile& Rules() const { return m_Rules; }
    [[nodiscard]] const Scenario& ScenarioDef() const { return m_Scenario; }
    [[nodiscard]] const std::string& LastError() const { return m_LastError; }
    [[nodiscard]] const std::vector<std::string>& Timeline() const { return m_Timeline; }
    [[nodiscard]] std::string FactionName(i32 side) const;
    [[nodiscard]] std::string FormatEvent(const BattleEvent& event) const;
    [[nodiscard]] std::string OutcomeReasonText() const;

private:
    void RebuildDraftHeader();
    [[nodiscard]] OrderSet BuildPlayerOrders();
    [[nodiscard]] const AiPreset* FindPreset(const std::string& name) const;
    [[nodiscard]] i32 QueuedActionCount(i32 unitId) const;
    void ResolveTicksWithTimeline();
    [[nodiscard]] bool ApplyCommittedTurnStepped(const CommittedTurn& turn, std::string& error);
    void ResetTimelineTracking();

    SessionLoadOptions m_Options{};
    RulesProfile m_Rules{};
    Scenario m_Scenario{};
    AiProfile m_Ai{};
    std::unique_ptr<Battle> m_Battle;
    i32 m_PlayerSide = 1;
    i32 m_OpponentSide = 2;
    bool m_PlayerDelegated = false;
    OrderSet m_Draft{};
    std::string m_LastError;
    std::vector<std::string> m_Timeline;
    std::size_t m_SeenEvents = 0;
    std::unordered_map<i32, MoraleBand> m_LastMoraleBands;
    bool m_MoraleBandsReady = false;
};

} // namespace NationUnborn
