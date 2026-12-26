#pragma once

// Deterministic weighted Dijkstra over the hex grid. Integer costs only.
// Open-set order is (cost, q, r). Neighbors expand in canonical direction
// order. Equal-cost arrivals keep the first parent, so ties never depend on
// hash iteration or floating-point scores.

#include <vector>

#include "NationUnborn/Hex.h"
#include "NationUnborn/RulesProfile.h"
#include "NationUnborn/Scenario.h"

namespace NationUnborn {

struct PathResult {
    bool m_Found = false;
    std::vector<Hex> m_Hexes;
    i32 m_Cost = 0;
};

struct PathQuery {
    Hex m_Start{};
    Hex m_Goal{};
    std::vector<Hex> m_Blocked;
};

[[nodiscard]] PathResult FindPath(const Scenario& scenario, const RulesProfile& rules,
                                  const PathQuery& query);

} // namespace NationUnborn
