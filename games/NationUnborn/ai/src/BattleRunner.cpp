#include "NationUnborn/BattleRunner.h"

#include <algorithm>
#include <memory>

namespace NationUnborn {

namespace {

std::vector<i32> SortedSides(const Battle& battle)
{
    std::vector<i32> ids_;
    for (const FactionDef& faction_ : battle.State().GetScenario().m_Factions)
        ids_.push_back(faction_.m_Id);
    std::sort(ids_.begin(), ids_.end());
    return ids_;
}

} // namespace

bool ApplyCommittedTurn(Battle& battle, const CommittedTurn& turn, std::string& error)
{
    if (battle.GetPhase() != BattlePhase::Planning) {
        error = "committed turn applied outside planning";
        return false;
    }
    if (battle.GetTurn() != turn.m_Turn) {
        error = "committed turn does not match battle turn";
        return false;
    }
    for (const OrderSet& orders_ : turn.m_Sides) {
        if (!orders_.m_Orders.empty() || !orders_.m_BrigadeOrders.empty() ||
            orders_.m_Revision != 0) {
            const OrderValidation draft_ = battle.SetDraftOrders(orders_);
            if (!draft_.m_Ok) {
                error = "committed orders failed validation";
                return false;
            }
        }
        if (!battle.CommitSide(orders_.m_Side)) {
            error = "failed to commit faction";
            return false;
        }
    }
    battle.RunUntilPlanningOrEnd();
    return true;
}

RunnerResult RunControllers(Battle& battle, Controller& sideA, Controller& sideB)
{
    RunnerResult result_;
    const std::vector<i32> sides_ = SortedSides(battle);
    if (sides_.size() < 2) {
        result_.m_Error = "battle needs two factions";
        return result_;
    }
    Controller* controllers_[2] = {&sideA, &sideB};
    while (battle.GetPhase() == BattlePhase::Planning) {
        for (Controller* controller_ : controllers_) {
            if (controller_->Side() != sides_[0] && controller_->Side() != sides_[1]) {
                result_.m_Error = "controller side is not a battle faction";
                return result_;
            }
        }
        // Both factions plan from the same pre-turn views. Neither controller
        // reads the other side's draft.
        const OrderSet ordersA_ = sideA.Plan(battle);
        const OrderSet ordersB_ = sideB.Plan(battle);
        if (!battle.SetDraftOrders(ordersA_).m_Ok || !battle.SetDraftOrders(ordersB_).m_Ok) {
            result_.m_Error = "controller produced illegal orders";
            return result_;
        }
        if (!battle.CommitSide(ordersA_.m_Side) || !battle.CommitSide(ordersB_.m_Side)) {
            result_.m_Error = "failed to commit controller orders";
            return result_;
        }
        battle.RunUntilPlanningOrEnd();
        result_.m_Turns += 1;
        if (result_.m_Turns > battle.State().GetRules().m_Objective.m_TimeCapTurns + 1)
            break;
    }
    result_.m_Ok = battle.GetPhase() == BattlePhase::Finished;
    if (!result_.m_Ok)
        result_.m_Error = "battle did not reach a finished state";
    result_.m_Hash = battle.CanonicalHash();
    result_.m_Report = battle.GetReport();
    result_.m_Events = battle.State().GetEvents();
    result_.m_Replay =
        MakeReplay(battle.State().GetRules(), battle.State().GetScenario(), battle.State());
    return result_;
}

RunnerResult RunCommittedTrace(Battle& battle, const std::vector<CommittedTurn>& turns)
{
    RunnerResult result_;
    for (const CommittedTurn& turn_ : turns) {
        if (!ApplyCommittedTurn(battle, turn_, result_.m_Error))
            return result_;
        result_.m_Turns += 1;
    }
    result_.m_Ok = true;
    result_.m_Hash = battle.CanonicalHash();
    result_.m_Report = battle.GetReport();
    result_.m_Events = battle.State().GetEvents();
    result_.m_Replay =
        MakeReplay(battle.State().GetRules(), battle.State().GetScenario(), battle.State());
    return result_;
}

RunnerResult RunAiBattle(const RulesProfile& rules, Scenario scenario, const AiProfile& ai,
                         const std::string& presetA, const std::string& presetB,
                         ControllerKind kindA, ControllerKind kindB)
{
    RunnerResult result_;
    scenario.m_ContentHash = ComputeScenarioHash(scenario);
    const BattleLoadResult loaded_ = CreateInitialBattleState(rules, scenario);
    if (!loaded_.m_Ok) {
        result_.m_Error = "failed to start battle";
        return result_;
    }
    const AiPreset* a_ = ai.FindPreset(presetA);
    const AiPreset* b_ = ai.FindPreset(presetB);
    if (a_ == nullptr || b_ == nullptr) {
        result_.m_Error = "unknown AI preset";
        return result_;
    }
    Battle battle_(loaded_.m_State);
    std::vector<i32> sides_ = SortedSides(battle_);
    auto make_ = [](ControllerKind kind, i32 side,
                    const AiPreset& preset) -> std::unique_ptr<Controller> {
        if (kind == ControllerKind::Manual)
            return std::make_unique<ManualController>(side, TacticalAi(preset));
        if (kind == ControllerKind::Delegated)
            return std::make_unique<DelegatedController>(side, TacticalAi(preset));
        return std::make_unique<ImmediateController>(side, TacticalAi(preset));
    };
    std::unique_ptr<Controller> first_ = make_(kindA, sides_[0], *a_);
    std::unique_ptr<Controller> second_ = make_(kindB, sides_[1], *b_);
    return RunControllers(battle_, *first_, *second_);
}

} // namespace NationUnborn
