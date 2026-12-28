#include "NationUnborn/BattleState.h"

#include <algorithm>
#include <map>

#ifndef NATION_UNBORN_CONTENT_DIR
#define NATION_UNBORN_CONTENT_DIR "content"
#endif

namespace NationUnborn {

const UnitState* BattleState::FindUnit(i32 id) const
{
    for (const UnitState& unit_ : m_Units) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

const UnitState* BattleState::UnitAt(Hex hex) const
{
    for (const UnitState& unit_ : m_Units) {
        if (unit_.m_Withdrawn || unit_.m_Destroyed || unit_.m_Surrendered)
            continue;
        if (unit_.m_Hex == hex)
            return &unit_;
    }
    return nullptr;
}

bool BattleState::SideCommitted(i32 side) const
{
    std::vector<i32> ids_;
    ids_.reserve(m_Scenario.m_Factions.size());
    for (const FactionDef& faction_ : m_Scenario.m_Factions)
        ids_.push_back(faction_.m_Id);
    std::sort(ids_.begin(), ids_.end());
    if (!ids_.empty() && side == ids_[0])
        return m_CommittedA;
    if (ids_.size() > 1 && side == ids_[1])
        return m_CommittedB;
    return false;
}

BattleState BattleStateFactory::Build(const RulesProfile& rules, const Scenario& scenario)
{
    BattleState state_;
    state_.m_Turn = 0;
    state_.m_Tick = 0;
    state_.m_Phase = BattlePhase::Planning;
    state_.m_Seed = scenario.m_Seed;
    state_.m_RngState = scenario.m_Seed;
    state_.m_RulesHash = rules.m_ContentHash;
    state_.m_ScenarioHash = scenario.m_ContentHash;
    state_.m_RulesId = rules.m_RulesId;
    state_.m_ScenarioId = scenario.m_ScenarioId;
    state_.m_Scenario = scenario;
    state_.m_Rules = rules;
    state_.m_Objective = scenario.m_Objective;

    std::vector<UnitDef> units_ = scenario.m_Units;
    std::sort(units_.begin(), units_.end(),
              [](const UnitDef& a, const UnitDef& b) { return a.m_Id < b.m_Id; });
    for (const UnitDef& def_ : units_) {
        UnitState unit_;
        unit_.m_Id = def_.m_Id;
        unit_.m_Side = def_.m_Side;
        unit_.m_Brigade = def_.m_Brigade;
        unit_.m_Type = def_.m_Type;
        unit_.m_Hex = def_.m_Hex;
        unit_.m_Facing = def_.m_Facing;
        unit_.m_Formation = def_.m_Formation;
        unit_.m_Strength = def_.m_Strength;
        unit_.m_Morale = def_.m_Morale;
        unit_.m_Cohesion = def_.m_Cohesion;
        unit_.m_Fatigue = def_.m_Fatigue;
        unit_.m_Experience = def_.m_Experience;
        unit_.m_Discipline = def_.m_Discipline;
        unit_.m_Ammo = def_.m_Ammo;
        unit_.m_Leadership = def_.m_Leadership;
        unit_.m_InitialStrength = def_.m_Strength;
        UnitOrder hold_;
        hold_.m_UnitId = unit_.m_Id;
        hold_.m_Kind = OrderKind::Hold;
        unit_.m_Standing.push_back(hold_);
        state_.m_Units.push_back(unit_);
    }
    std::map<i32, i32> strengthBySide_;
    std::map<i32, i32> ammoBySide_;
    for (const UnitState& unit_ : state_.m_Units) {
        strengthBySide_[unit_.m_Side] += unit_.m_InitialStrength;
        ammoBySide_[unit_.m_Side] += unit_.m_Ammo;
    }
    for (const FactionDef& faction_ : scenario.m_Factions) {
        state_.m_InitialStrength.push_back(strengthBySide_[faction_.m_Id]);
        state_.m_InitialAmmo.push_back(ammoBySide_[faction_.m_Id]);
    }

    std::vector<BrigadeDef> brigades_ = scenario.m_Brigades;
    std::sort(brigades_.begin(), brigades_.end(),
              [](const BrigadeDef& a, const BrigadeDef& b) { return a.m_Id < b.m_Id; });
    for (const BrigadeDef& def_ : brigades_) {
        BrigadeState brigade_;
        brigade_.m_Id = def_.m_Id;
        brigade_.m_Side = def_.m_Side;
        brigade_.m_CommanderRating = def_.m_CommanderRating;
        brigade_.m_Objective = def_.m_Objective;
        brigade_.m_Stance = def_.m_Stance;
        brigade_.m_Order.m_BrigadeId = def_.m_Id;
        brigade_.m_Order.m_Kind = BrigadeOrderKind::Defend;
        brigade_.m_Order.m_Objective = def_.m_Objective;
        for (const UnitState& unit_ : state_.m_Units) {
            if (unit_.m_Brigade == def_.m_Id)
                brigade_.m_Members.push_back(unit_.m_Id);
        }
        state_.m_Brigades.push_back(brigade_);
    }
    return state_;
}

BattleLoadResult CreateInitialBattleState(const RulesProfile& rules, const Scenario& scenario)
{
    BattleLoadResult result_;
    ValidationReport rulesReport_ = ValidateRules(rules);
    ValidationReport scenarioReport_ = ValidateScenario(scenario, rules);
    result_.m_Report.m_Issues.insert(result_.m_Report.m_Issues.end(), rulesReport_.m_Issues.begin(),
                                     rulesReport_.m_Issues.end());
    result_.m_Report.m_Issues.insert(result_.m_Report.m_Issues.end(),
                                     scenarioReport_.m_Issues.begin(),
                                     scenarioReport_.m_Issues.end());
    if (!result_.m_Report.Ok())
        return result_;
    if (rules.m_ContentHash == 0 || scenario.m_ContentHash == 0) {
        result_.m_Report.Add(
            "content", "missing_hash",
            "rules and scenario content hashes must be computed before state build");
        return result_;
    }
    result_.m_State = BattleStateFactory::Build(rules, scenario);
    result_.m_Ok = true;
    return result_;
}

bool HasLineOfSight(const Scenario& scenario, const RulesProfile& rules, Hex from, Hex to)
{
    if (!scenario.Contains(from) || !scenario.Contains(to))
        return false;
    if (from == to)
        return true;
    const TerrainRules* fromTerrain_ = rules.FindTerrain(scenario.TerrainAt(from));
    const TerrainRules* toTerrain_ = rules.FindTerrain(scenario.TerrainAt(to));
    const i32 fromElev_ = fromTerrain_ == nullptr ? 0 : fromTerrain_->m_Elevation;
    const i32 toElev_ = toTerrain_ == nullptr ? 0 : toTerrain_->m_Elevation;
    const i32 maxEnd_ = std::max(fromElev_, toElev_);
    const std::vector<Hex> line_ = HexLine(from, to);
    if (line_.size() < 2)
        return false;
    for (std::size_t i_ = 1; i_ + 1 < line_.size(); ++i_) {
        const Hex hex_ = line_[i_];
        if (!scenario.Contains(hex_))
            return false;
        const TerrainRules* terrain_ = rules.FindTerrain(scenario.TerrainAt(hex_));
        if (terrain_ == nullptr)
            return false;
        if (terrain_->m_BlocksLos)
            return false;
        if (terrain_->m_Elevation > maxEnd_)
            return false;
    }
    return true;
}

bool HasVisibility(const Scenario& scenario, const RulesProfile& rules, Hex from, Hex to)
{
    if (!scenario.Contains(from) || !scenario.Contains(to))
        return false;
    if (Distance(from, to) > rules.m_ObservationRadius)
        return false;
    return HasLineOfSight(scenario, rules, from, to);
}

std::string DefaultContentRoot()
{
    return NATION_UNBORN_CONTENT_DIR;
}

std::string DefaultRulesPath()
{
    return DefaultContentRoot() + "/rules/phase1_default_v1.json";
}

std::string DefaultScenarioPath()
{
    return DefaultContentRoot() + "/scenarios/synthetic_bilateral_v1.json";
}

std::string DefaultPlaytestScenarioPath()
{
    return DefaultContentRoot() + "/scenarios/synthetic_bilateral_playtest_v1.json";
}

void ApplyScenarioObjectiveHold(RulesProfile& rules, const Scenario& scenario)
{
    if (rules.m_Objective.m_HoldTurns == scenario.m_Objective.m_HoldTurns)
        return;
    rules.m_Objective.m_HoldTurns = scenario.m_Objective.m_HoldTurns;
    rules.m_ContentHash = ComputeRulesHash(rules);
}

BattleLoadResult LoadSyntheticBattlefield(const std::string& contentRoot)
{
    BattleLoadResult result_;
    const RulesLoadResult rules_ = LoadRulesFromFile(contentRoot + "/rules/phase1_default_v1.json");
    if (!rules_.m_Ok) {
        result_.m_Report = rules_.m_Report;
        return result_;
    }
    const ScenarioLoadResult scenario_ = LoadScenarioFromFile(
        contentRoot + "/scenarios/synthetic_bilateral_v1.json", rules_.m_Rules);
    if (!scenario_.m_Ok) {
        result_.m_Report = scenario_.m_Report;
        return result_;
    }
    return CreateInitialBattleState(rules_.m_Rules, scenario_.m_Scenario);
}

BattleLoadResult LoadSyntheticBattlefield()
{
    return LoadSyntheticBattlefield(DefaultContentRoot());
}

} // namespace NationUnborn
