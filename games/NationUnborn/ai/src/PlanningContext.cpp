#include "NationUnborn/PlanningContext.h"

#include "NationUnborn/Battle.h"

#include <algorithm>

namespace NationUnborn {

bool PlanningContext::Contains(Hex hex) const
{
    return IsOnMap(hex, Bounds());
}

Terrain PlanningContext::TerrainAt(Hex hex) const
{
    if (!Contains(hex))
        return m_DefaultTerrain;
    const std::size_t index_ =
        static_cast<std::size_t>(hex.m_R) * static_cast<std::size_t>(m_Width) +
        static_cast<std::size_t>(hex.m_Q);
    if (index_ >= m_Cells.size())
        return m_DefaultTerrain;
    return m_Cells[index_];
}

const OwnBrigadeView* PlanningContext::FindBrigade(i32 id) const
{
    for (const OwnBrigadeView& brigade_ : m_OwnBrigades) {
        if (brigade_.m_Id == id)
            return &brigade_;
    }
    return nullptr;
}

Scenario PlanningContext::MapScenario() const
{
    Scenario scenario_;
    scenario_.m_Width = m_Width;
    scenario_.m_Height = m_Height;
    scenario_.m_DefaultTerrain = m_DefaultTerrain;
    scenario_.m_Cells = m_Cells;
    scenario_.m_Factions = m_Factions;
    scenario_.m_Objective = m_Objective;
    return scenario_;
}

PlanningContext MakePlanningContext(const Battle& battle, i32 side)
{
    PlanningContext context_;
    context_.m_View = battle.GetView(side);
    context_.m_Rules = battle.State().GetRules();
    const Scenario& scenario_ = battle.State().GetScenario();
    context_.m_Width = scenario_.m_Width;
    context_.m_Height = scenario_.m_Height;
    context_.m_DefaultTerrain = scenario_.m_DefaultTerrain;
    context_.m_Cells = scenario_.m_Cells;
    context_.m_Factions = scenario_.m_Factions;
    context_.m_Objective = scenario_.m_Objective;
    context_.m_Seed = battle.State().GetSeed();
    for (const FactionDef& faction_ : scenario_.m_Factions) {
        if (faction_.m_Id == side)
            context_.m_RetreatEdge = faction_.m_RetreatEdge;
    }
    for (const BrigadeState& brigade_ : battle.State().GetBrigades()) {
        if (brigade_.m_Side != side)
            continue;
        OwnBrigadeView view_;
        view_.m_Id = brigade_.m_Id;
        view_.m_Side = brigade_.m_Side;
        view_.m_Members = brigade_.m_Members;
        view_.m_CommanderRating = brigade_.m_CommanderRating;
        view_.m_Objective = brigade_.m_Objective;
        view_.m_Stance = brigade_.m_Stance;
        context_.m_OwnBrigades.push_back(view_);
    }
    std::sort(context_.m_OwnBrigades.begin(), context_.m_OwnBrigades.end(),
              [](const OwnBrigadeView& a, const OwnBrigadeView& b) { return a.m_Id < b.m_Id; });
    return context_;
}

} // namespace NationUnborn
