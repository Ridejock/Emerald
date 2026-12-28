#pragma once

// WEGO battle controller: planning drafts, dual commit, deterministic tick
// resolution, movement conflicts, formation timers, faction fog views,
// simultaneous combat, morale, and battle outcome.

#include <string>
#include <vector>

#include "NationUnborn/BattleState.h"
#include "NationUnborn/Events.h"
#include "NationUnborn/Fog.h"
#include "NationUnborn/Hash.h"
#include "NationUnborn/Orders.h"
#include "NationUnborn/Pathfinding.h"
#include "NationUnborn/Report.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

class Battle {
public:
    explicit Battle(BattleState state);

    [[nodiscard]] const BattleState& State() const { return m_State; }
    [[nodiscard]] i32 GetTurn() const { return m_State.GetTurn(); }
    [[nodiscard]] i32 GetTick() const { return m_State.GetTick(); }
    [[nodiscard]] BattlePhase GetPhase() const { return m_State.GetPhase(); }

    [[nodiscard]] FactionView GetView(i32 side) const;
    [[nodiscard]] std::vector<BattleEvent> GetViewEvents(i32 side) const;
    [[nodiscard]] PathResult PreviewPath(i32 side, i32 unitId, Hex dest) const;
    [[nodiscard]] PathResult PreviewPathFrom(i32 side, i32 unitId, Hex start, Hex dest) const;

    [[nodiscard]] OrderValidation ValidateOrders(i32 side, const OrderSet& orders) const;
    [[nodiscard]] OrderValidation SetDraftOrders(const OrderSet& orders);
    [[nodiscard]] const OrderSet* GetDraftOrders(i32 side) const;

    [[nodiscard]] bool CommitSide(i32 side);
    [[nodiscard]] bool BothCommitted() const;

    [[nodiscard]] std::vector<BattleEvent> StepTick();
    void RunUntilPlanningOrEnd();

    [[nodiscard]] ContentHash CanonicalHash() const;
    [[nodiscard]] const BattleOutcome& GetOutcome() const { return m_State.GetOutcome(); }
    [[nodiscard]] BattleReport GetReport() const;
    [[nodiscard]] const std::vector<CommittedTurn>& GetCommittedTurns() const
    {
        return m_State.GetCommittedTurns();
    }

    [[nodiscard]] static BattleLoadResult StartSynthetic();

private:
    BattleState m_State;
};

[[nodiscard]] BattleLoadResult StartBattle(const RulesProfile& rules, const Scenario& scenario);

} // namespace NationUnborn
