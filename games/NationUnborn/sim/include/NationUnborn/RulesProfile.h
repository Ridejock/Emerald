#pragma once

// Versioned, data-driven Phase 1 rules. Provisional gameplay numbers live in
// JSON, not in simulation logic. Public headers never mention a JSON library.

#include <string>
#include <string_view>
#include <vector>

#include "NationUnborn/Hash.h"
#include "NationUnborn/Types.h"
#include "NationUnborn/Validation.h"

namespace NationUnborn {

struct TerrainRules {
    Terrain m_Terrain = Terrain::Open;
    i32 m_MoveCost = 1;
    i32 m_CoverBp = 10000;
    i32 m_Elevation = 0;
    bool m_Passable = true;
    bool m_BlocksLos = false;
};

struct FormationRules {
    Formation m_Formation = Formation::Line;
    UnitType m_UnitType = UnitType::Infantry;
    i32 m_TicksPerHex = 1;
    i32 m_RotateTicksPerStep = 1;
    i32 m_ReformTicks = 1;
    bool m_CanMove = true;
};

struct WeaponRules {
    std::string m_Id;
    UnitType m_UnitType = UnitType::Infantry;
    Formation m_Formation = Formation::Line;
    i32 m_Range = 0;
    i32 m_ReloadTicks = 0;
    i32 m_AmmoCost = 0;
    i32 m_CoefficientBp = 0;
    bool m_RequiresFrontArc = true;
};

struct StartingRatings {
    i32 m_InfantryStrengthMin = 0;
    i32 m_InfantryStrengthMax = 0;
    i32 m_ArtilleryCrew = 0;
    i32 m_Ammo = 0;
    i32 m_Morale = 0;
    i32 m_Cohesion = 0;
    i32 m_Discipline = 0;
    i32 m_Experience = 0;
    i32 m_Fatigue = 0;
    i32 m_Leadership = 0;
};

struct MoraleBands {
    i32 m_SteadyMin = 0;
    i32 m_ShakenMin = 0;
    i32 m_DisorderedMin = 0;
    i32 m_BreakingMin = 0;
    i32 m_RoutCohesionBelow = 0;
};

struct CombatRules {
    i32 m_RangeFactorHalfBp = 0;
    i32 m_RearFlankFactorBp = 0;
    i32 m_RandomFactorMin = 0;
    i32 m_RandomFactorMax = 0;
    i32 m_CohesionLossBase = 0;
    i32 m_MoraleLossCap = 0;
    i32 m_ChargeWindupTicks = 0;
    i32 m_ChargeMoraleMin = 0;
    i32 m_ChargeCohesionMin = 0;
    i32 m_ChargeWinnerLossBp = 0;
    i32 m_ChargeLoserLossBp = 0;
    i32 m_ChargeLoserMorale = 0;
    i32 m_ChargeLoserCohesion = 0;
    i32 m_ChargeWinnerCohesion = 0;
    i32 m_ChargeVariationBp = 0;
};

struct RecoveryRules {
    i32 m_FatiguePerMove = 0;
    i32 m_FatiguePerVolley = 0;
    i32 m_FatiguePerCharge = 0;
    i32 m_FatigueRecoverPerTick = 0;
    i32 m_RallyTicks = 0;
    i32 m_RallyMorale = 0;
    i32 m_RallyCohesion = 0;
    i32 m_RallyReturnMin = 0;
    i32 m_FatigueMoveStep = 0;
    i32 m_FatigueMovePenaltyBp = 0;
};

struct ObjectiveRules {
    i32 m_HoldTurns = 0;
    i32 m_TimeCapTurns = 0;
};

struct RulesProfile {
    i32 m_SchemaVersion = 0;
    std::string m_RulesId;
    std::string m_RulesVersion;
    i32 m_HexSpacingM = 0;
    i32 m_ObservationRadius = 0;
    i32 m_TicksPerTurn = 0;
    i32 m_TickSeconds = 0;
    i32 m_PlanningMinutes = 0;
    i32 m_MaxActionsPerUnit = 0;
    i32 m_StallAfterBlocks = 0;
    std::vector<TerrainRules> m_Terrain;
    std::vector<FormationRules> m_Formations;
    std::vector<WeaponRules> m_Weapons;
    StartingRatings m_Starting{};
    MoraleBands m_Morale{};
    CombatRules m_Combat{};
    RecoveryRules m_Recovery{};
    ObjectiveRules m_Objective{};
    ContentHash m_ContentHash = 0;

    [[nodiscard]] const TerrainRules* FindTerrain(Terrain terrain) const;
    [[nodiscard]] const FormationRules* FindFormation(Formation formation) const;
    [[nodiscard]] const WeaponRules* FindWeapon(UnitType type, Formation formation) const;
    [[nodiscard]] i32 MoveCost(Terrain terrain) const;
    [[nodiscard]] bool IsPassable(Terrain terrain) const;
    [[nodiscard]] i32 MinPassableMoveCost() const;
};

struct RulesLoadResult {
    bool m_Ok = false;
    RulesProfile m_Rules{};
    ValidationReport m_Report{};
};

[[nodiscard]] RulesLoadResult LoadRulesFromJson(std::string_view json);
[[nodiscard]] RulesLoadResult LoadRulesFromFile(const std::string& path);
[[nodiscard]] ContentHash ComputeRulesHash(const RulesProfile& rules);
[[nodiscard]] ValidationReport ValidateRules(const RulesProfile& rules);

} // namespace NationUnborn
