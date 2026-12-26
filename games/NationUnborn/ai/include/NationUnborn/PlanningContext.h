#pragma once

// Faction-limited planning inputs. Terrain, own brigades, and the public
// objective are included. Hidden enemy units, opposing orders, and raw battle
// state are not.

#include <string>
#include <vector>

#include "NationUnborn/Fog.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Orders.h"
#include "NationUnborn/RulesProfile.h"
#include "NationUnborn/Scenario.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

class Battle;

struct OwnBrigadeView {
    i32 m_Id = 0;
    i32 m_Side = 0;
    std::vector<i32> m_Members;
    i32 m_CommanderRating = 0;
    Hex m_Objective{};
    std::string m_Stance;
    BrigadeOrderKind m_OrderKind = BrigadeOrderKind::Defend;
    bool m_HasExplicitOrder = false;
};

struct PlanningContext {
    FactionView m_View{};
    RulesProfile m_Rules{};
    i32 m_Width = 0;
    i32 m_Height = 0;
    Terrain m_DefaultTerrain = Terrain::Open;
    std::vector<Terrain> m_Cells;
    std::vector<FactionDef> m_Factions;
    std::vector<OwnBrigadeView> m_OwnBrigades;
    ObjectiveDef m_Objective{};
    MapEdge m_RetreatEdge = MapEdge::West;
    u64 m_Seed = 0;

    [[nodiscard]] bool Contains(Hex hex) const;
    [[nodiscard]] Terrain TerrainAt(Hex hex) const;
    [[nodiscard]] HexMapBounds Bounds() const { return HexMapBounds{m_Width, m_Height}; }
    [[nodiscard]] const OwnBrigadeView* FindBrigade(i32 id) const;
    [[nodiscard]] Scenario MapScenario() const;
};

[[nodiscard]] PlanningContext MakePlanningContext(const Battle& battle, i32 side);

} // namespace NationUnborn
