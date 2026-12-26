#include "NationUnborn/Controller.h"

#include "NationUnborn/Battle.h"

#include <algorithm>
#include <set>

namespace NationUnborn {

const char* ControllerKindName(ControllerKind kind)
{
    switch (kind) {
    case ControllerKind::Manual:
        return "manual";
    case ControllerKind::Delegated:
        return "delegated";
    case ControllerKind::Immediate:
        return "immediate";
    }
    return "";
}

OrderSet MergeManualOverrides(const OrderSet& delegated, const OrderSet& manual)
{
    OrderSet merged_ = delegated;
    merged_.m_Side = delegated.m_Side != 0 ? delegated.m_Side : manual.m_Side;
    merged_.m_Turn = delegated.m_Turn != 0 || manual.m_Turn == 0 ? delegated.m_Turn : manual.m_Turn;
    merged_.m_Revision = std::max(delegated.m_Revision, manual.m_Revision);
    if (manual.m_Side != 0)
        merged_.m_Side = manual.m_Side;
    merged_.m_Turn = manual.m_Turn;

    std::set<i32> overridden_;
    for (const UnitOrder& order_ : manual.m_Orders)
        overridden_.insert(order_.m_UnitId);

    std::vector<UnitOrder> kept_;
    for (const UnitOrder& order_ : delegated.m_Orders) {
        if (overridden_.count(order_.m_UnitId) == 0)
            kept_.push_back(order_);
    }
    for (const UnitOrder& order_ : manual.m_Orders)
        kept_.push_back(order_);
    merged_.m_Orders = kept_;

    if (!manual.m_BrigadeOrders.empty()) {
        std::set<i32> brigades_;
        for (const BrigadeOrder& order_ : manual.m_BrigadeOrders)
            brigades_.insert(order_.m_BrigadeId);
        std::vector<BrigadeOrder> brigadeKept_;
        for (const BrigadeOrder& order_ : delegated.m_BrigadeOrders) {
            if (brigades_.count(order_.m_BrigadeId) == 0)
                brigadeKept_.push_back(order_);
        }
        for (const BrigadeOrder& order_ : manual.m_BrigadeOrders)
            brigadeKept_.push_back(order_);
        merged_.m_BrigadeOrders = brigadeKept_;
    }
    return merged_;
}

namespace {

OrderSet SanitizePlan(const Battle& battle, i32 side, OrderSet orders, std::vector<AiDecision>& log)
{
    orders.m_Side = side;
    orders.m_Turn = battle.GetTurn();
    const OrderValidation check_ = battle.ValidateOrders(side, orders);
    if (check_.m_Ok)
        return orders;

    std::set<i32> badUnits_;
    for (const OrderIssue& issue_ : check_.m_Issues) {
        if (issue_.m_UnitId != 0)
            badUnits_.insert(issue_.m_UnitId);
    }
    std::vector<UnitOrder> kept_;
    for (const UnitOrder& order_ : orders.m_Orders) {
        if (badUnits_.count(order_.m_UnitId) == 0)
            kept_.push_back(order_);
    }
    for (const i32 unitId_ : badUnits_) {
        UnitOrder hold_;
        hold_.m_UnitId = unitId_;
        hold_.m_Kind = OrderKind::Hold;
        kept_.push_back(hold_);
        AiDecision decision_;
        decision_.m_UnitId = unitId_;
        decision_.m_Kind = OrderKind::Hold;
        decision_.m_Reason = "illegal candidate replaced with hold";
        log.push_back(decision_);
    }
    orders.m_Orders = kept_;
    const OrderValidation again_ = battle.ValidateOrders(side, orders);
    if (again_.m_Ok)
        return orders;
    orders.m_Orders.clear();
    orders.m_BrigadeOrders.clear();
    return orders;
}

OrderSet PlanWithAi(const Battle& battle, i32 side, const TacticalAi& ai,
                    std::vector<AiDecision>& log)
{
    const PlanningContext context_ = MakePlanningContext(battle, side);
    const AiPlan plan_ = ai.Plan(context_);
    log = plan_.m_Log;
    return SanitizePlan(battle, side, plan_.m_Orders, log);
}

} // namespace

ManualController::ManualController(i32 side, TacticalAi ai) : m_Side(side), m_Ai(std::move(ai))
{
}

void ManualController::SetManualOrders(const OrderSet& orders)
{
    m_Manual = orders;
    m_HasManual = true;
}

void ManualController::ClearManualOrders()
{
    m_Manual = OrderSet{};
    m_HasManual = false;
}

OrderSet ManualController::Plan(const Battle& battle)
{
    OrderSet delegated_ = PlanWithAi(battle, m_Side, m_Ai, m_Log);
    if (!m_HasManual)
        return delegated_;
    return SanitizePlan(battle, m_Side, MergeManualOverrides(delegated_, m_Manual), m_Log);
}

DelegatedController::DelegatedController(i32 side, TacticalAi ai)
    : m_Side(side), m_Ai(std::move(ai))
{
}

void DelegatedController::SetOverrideOrders(const OrderSet& orders)
{
    m_Override = orders;
    m_HasOverride = true;
}

void DelegatedController::ClearOverrideOrders()
{
    m_Override = OrderSet{};
    m_HasOverride = false;
}

OrderSet DelegatedController::Plan(const Battle& battle)
{
    OrderSet delegated_ = PlanWithAi(battle, m_Side, m_Ai, m_Log);
    if (!m_HasOverride)
        return delegated_;
    return SanitizePlan(battle, m_Side, MergeManualOverrides(delegated_, m_Override), m_Log);
}

ImmediateController::ImmediateController(i32 side, TacticalAi ai)
    : m_Side(side), m_Ai(std::move(ai))
{
}

OrderSet ImmediateController::Plan(const Battle& battle)
{
    return PlanWithAi(battle, m_Side, m_Ai, m_Log);
}

} // namespace NationUnborn
