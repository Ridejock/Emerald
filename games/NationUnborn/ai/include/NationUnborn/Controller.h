#pragma once

// Manual, delegated, and immediate controllers share the same AI and
// simulation. Manual orders override delegated unit orders for that turn.
// Takeover is allowed only at a planning boundary.

#include <string>
#include <vector>

#include "NationUnborn/Orders.h"
#include "NationUnborn/PlanningContext.h"
#include "NationUnborn/TacticalAi.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

class Battle;

enum class ControllerKind : u8 { Manual, Delegated, Immediate };

[[nodiscard]] const char* ControllerKindName(ControllerKind kind);

class Controller {
public:
    virtual ~Controller() = default;
    [[nodiscard]] virtual ControllerKind Kind() const = 0;
    [[nodiscard]] virtual i32 Side() const = 0;
    [[nodiscard]] virtual OrderSet Plan(const Battle& battle) = 0;
    [[nodiscard]] virtual const std::vector<AiDecision>& LastLog() const = 0;
};

class ManualController final : public Controller {
public:
    ManualController(i32 side, TacticalAi ai);

    [[nodiscard]] ControllerKind Kind() const override { return ControllerKind::Manual; }
    [[nodiscard]] i32 Side() const override { return m_Side; }
    void SetManualOrders(const OrderSet& orders);
    void ClearManualOrders();
    [[nodiscard]] OrderSet Plan(const Battle& battle) override;
    [[nodiscard]] const std::vector<AiDecision>& LastLog() const override { return m_Log; }

private:
    i32 m_Side = 0;
    TacticalAi m_Ai;
    OrderSet m_Manual{};
    bool m_HasManual = false;
    std::vector<AiDecision> m_Log;
};

class DelegatedController final : public Controller {
public:
    DelegatedController(i32 side, TacticalAi ai);

    [[nodiscard]] ControllerKind Kind() const override { return ControllerKind::Delegated; }
    [[nodiscard]] i32 Side() const override { return m_Side; }
    void SetOverrideOrders(const OrderSet& orders);
    void ClearOverrideOrders();
    [[nodiscard]] OrderSet Plan(const Battle& battle) override;
    [[nodiscard]] const std::vector<AiDecision>& LastLog() const override { return m_Log; }

private:
    i32 m_Side = 0;
    TacticalAi m_Ai;
    OrderSet m_Override{};
    bool m_HasOverride = false;
    std::vector<AiDecision> m_Log;
};

class ImmediateController final : public Controller {
public:
    ImmediateController(i32 side, TacticalAi ai);

    [[nodiscard]] ControllerKind Kind() const override { return ControllerKind::Immediate; }
    [[nodiscard]] i32 Side() const override { return m_Side; }
    [[nodiscard]] OrderSet Plan(const Battle& battle) override;
    [[nodiscard]] const std::vector<AiDecision>& LastLog() const override { return m_Log; }

private:
    i32 m_Side = 0;
    TacticalAi m_Ai;
    std::vector<AiDecision> m_Log;
};

// Explicit legal unit orders replace every delegated order for that unit.
// Routed units keep no player override; the simulation ignores their orders.
[[nodiscard]] OrderSet MergeManualOverrides(const OrderSet& delegated, const OrderSet& manual);

} // namespace NationUnborn
