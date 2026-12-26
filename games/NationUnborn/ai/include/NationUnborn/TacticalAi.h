#pragma once

// Deterministic brigade and unit planner. Uses only PlanningContext. Stable ID
// tie-breaks decide otherwise equal candidates. Decision logs never mention
// hidden enemy state or opposing orders.

#include <string>
#include <vector>

#include "NationUnborn/AiProfile.h"
#include "NationUnborn/Orders.h"
#include "NationUnborn/PlanningContext.h"

namespace NationUnborn {

struct AiDecision {
    i32 m_UnitId = 0;
    i32 m_BrigadeId = 0;
    std::string m_Reason;
    OrderKind m_Kind = OrderKind::Hold;
};

struct AiPlan {
    OrderSet m_Orders{};
    std::vector<AiDecision> m_Log;
};

class TacticalAi {
public:
    explicit TacticalAi(AiPreset preset);

    [[nodiscard]] const AiPreset& Preset() const { return m_Preset; }
    [[nodiscard]] AiPlan Plan(const PlanningContext& context) const;

private:
    AiPreset m_Preset;
};

} // namespace NationUnborn
