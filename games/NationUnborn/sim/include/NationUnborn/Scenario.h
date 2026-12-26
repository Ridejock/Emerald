#pragma once

// Scenario map, factions, brigades, units, and objective. Loaded from versioned
// JSON and validated against a RulesProfile before battle state is built.

#include <string>
#include <string_view>
#include <vector>

#include "NationUnborn/Hash.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/RulesProfile.h"
#include "NationUnborn/Types.h"
#include "NationUnborn/Validation.h"

namespace NationUnborn {

struct TerrainOverride {
    Hex m_Hex{};
    Terrain m_Terrain = Terrain::Open;
};

struct FactionDef {
    i32 m_Id = 0;
    std::string m_Name;
    MapEdge m_DeploymentEdge = MapEdge::West;
    MapEdge m_RetreatEdge = MapEdge::West;
};

struct BrigadeDef {
    i32 m_Id = 0;
    i32 m_Side = 0;
    std::string m_Name;
    i32 m_CommanderRating = 0;
    Hex m_Objective{};
    std::string m_Stance;
};

struct UnitDef {
    i32 m_Id = 0;
    i32 m_Side = 0;
    i32 m_Brigade = 0;
    UnitType m_Type = UnitType::Infantry;
    Hex m_Hex{};
    i32 m_Facing = 0;
    Formation m_Formation = Formation::Line;
    i32 m_Strength = 0;
    i32 m_Morale = 0;
    i32 m_Cohesion = 0;
    i32 m_Fatigue = 0;
    i32 m_Experience = 0;
    i32 m_Discipline = 0;
    i32 m_Ammo = 0;
    i32 m_Leadership = 0;
};

struct ObjectiveDef {
    Hex m_Hex{};
    i32 m_HoldTurns = 0;
};

struct Scenario {
    i32 m_SchemaVersion = 0;
    std::string m_ScenarioId;
    std::string m_RulesId;
    u64 m_Seed = 0;
    i32 m_Width = 0;
    i32 m_Height = 0;
    i32 m_HexSpacingM = 0;
    Terrain m_DefaultTerrain = Terrain::Open;
    std::vector<Terrain> m_Cells; // row-major: index = r * width + q
    std::vector<FactionDef> m_Factions;
    std::vector<BrigadeDef> m_Brigades;
    std::vector<UnitDef> m_Units;
    ObjectiveDef m_Objective{};
    ContentHash m_ContentHash = 0;

    [[nodiscard]] HexMapBounds Bounds() const { return HexMapBounds{m_Width, m_Height}; }
    [[nodiscard]] bool Contains(Hex hex) const;
    [[nodiscard]] Terrain TerrainAt(Hex hex) const;
};

struct ScenarioLoadResult {
    bool m_Ok = false;
    Scenario m_Scenario{};
    ValidationReport m_Report{};
};

[[nodiscard]] ScenarioLoadResult LoadScenarioFromJson(std::string_view json,
                                                      const RulesProfile& rules);
[[nodiscard]] ScenarioLoadResult LoadScenarioFromFile(const std::string& path,
                                                      const RulesProfile& rules);
[[nodiscard]] ContentHash ComputeScenarioHash(const Scenario& scenario);
[[nodiscard]] ValidationReport ValidateScenario(const Scenario& scenario,
                                                const RulesProfile& rules);

} // namespace NationUnborn
