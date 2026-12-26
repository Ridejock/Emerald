#pragma once

// Unit and brigade order sets, draft validation, and structured reason codes.
// Validation never mutates battle state. Public headers stay free of JSON.

#include <optional>
#include <string>
#include <vector>

#include "NationUnborn/Hex.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

struct UnitOrder {
    i32 m_UnitId = 0;
    OrderKind m_Kind = OrderKind::Hold;
    Hex m_Destination{};
    std::vector<Hex> m_Path;
    std::optional<i32> m_FinalFacing;
    i32 m_Facing = 0;
    Formation m_Formation = Formation::Line;
    i32 m_TargetId = 0;
    bool m_HoldFire = false;
};

struct BrigadeOrder {
    i32 m_BrigadeId = 0;
    BrigadeOrderKind m_Kind = BrigadeOrderKind::Defend;
    Hex m_Objective{};
};

struct OrderSet {
    i32 m_Side = 0;
    i32 m_Turn = 0;
    i32 m_Revision = 0;
    std::vector<UnitOrder> m_Orders;
    std::vector<BrigadeOrder> m_BrigadeOrders;
};

struct OrderIssue {
    std::string m_Code;
    std::string m_Message;
    i32 m_UnitId = 0;
    i32 m_BrigadeId = 0;
};

struct OrderValidation {
    bool m_Ok = false;
    std::vector<OrderIssue> m_Issues;

    [[nodiscard]] bool HasCode(const std::string& code) const;
};

[[nodiscard]] bool FormationAllowed(UnitType type, Formation formation);
[[nodiscard]] i32 FacingStepCount(i32 fromFacing, i32 toFacing);

} // namespace NationUnborn
