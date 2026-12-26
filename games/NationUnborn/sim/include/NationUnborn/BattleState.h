#pragma once

// Immutable initial battle state built from validated rules and a scenario.
// M1 constructs turn-0 planning state only. No tick resolution lives here.

#include <string>
#include <vector>

#include "NationUnborn/Hash.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/RulesProfile.h"
#include "NationUnborn/Scenario.h"
#include "NationUnborn/Types.h"
#include "NationUnborn/Validation.h"

namespace NationUnborn {

struct UnitState {
    i32 m_Id = 0;
    i32 m_Side = 0;
    i32 m_Brigade = 0;
    UnitType m_Type = UnitType::Infantry;
    Hex m_Hex{};
    i32 m_Facing = 0;
    Formation m_Formation = Formation::Line;
    i32 m_ActionProgress = 0;
    i32 m_Strength = 0;
    i32 m_Morale = 0;
    i32 m_Cohesion = 0;
    i32 m_Fatigue = 0;
    i32 m_Experience = 0;
    i32 m_Discipline = 0;
    i32 m_Ammo = 0;
    i32 m_ReloadCooldown = 0;
    i32 m_Leadership = 0;
    bool m_Routed = false;
    bool m_Destroyed = false;
    bool m_Surrendered = false;
    bool m_Withdrawn = false;
};

struct BrigadeState {
    i32 m_Id = 0;
    i32 m_Side = 0;
    std::vector<i32> m_Members;
    i32 m_CommanderRating = 0;
    Hex m_Objective{};
    std::string m_Stance;
};

class BattleState {
public:
    [[nodiscard]] i32 GetTurn() const { return m_Turn; }
    [[nodiscard]] i32 GetTick() const { return m_Tick; }
    [[nodiscard]] BattlePhase GetPhase() const { return m_Phase; }
    [[nodiscard]] u64 GetSeed() const { return m_Seed; }
    [[nodiscard]] u64 GetRngState() const { return m_RngState; }
    [[nodiscard]] ContentHash GetRulesHash() const { return m_RulesHash; }
    [[nodiscard]] ContentHash GetScenarioHash() const { return m_ScenarioHash; }
    [[nodiscard]] const std::string& GetRulesId() const { return m_RulesId; }
    [[nodiscard]] const std::string& GetScenarioId() const { return m_ScenarioId; }
    [[nodiscard]] const Scenario& GetScenario() const { return m_Scenario; }
    [[nodiscard]] const RulesProfile& GetRules() const { return m_Rules; }
    [[nodiscard]] const std::vector<UnitState>& GetUnits() const { return m_Units; }
    [[nodiscard]] const std::vector<BrigadeState>& GetBrigades() const { return m_Brigades; }
    [[nodiscard]] const ObjectiveDef& GetObjective() const { return m_Objective; }
    [[nodiscard]] const UnitState* FindUnit(i32 id) const;
    [[nodiscard]] const UnitState* UnitAt(Hex hex) const;

private:
    friend struct BattleStateFactory;
    i32 m_Turn = 0;
    i32 m_Tick = 0;
    BattlePhase m_Phase = BattlePhase::Planning;
    u64 m_Seed = 0;
    u64 m_RngState = 0;
    ContentHash m_RulesHash = 0;
    ContentHash m_ScenarioHash = 0;
    std::string m_RulesId;
    std::string m_ScenarioId;
    Scenario m_Scenario{};
    RulesProfile m_Rules{};
    std::vector<UnitState> m_Units;
    std::vector<BrigadeState> m_Brigades;
    ObjectiveDef m_Objective{};
};

struct BattleStateFactory {
    static BattleState Build(const RulesProfile& rules, const Scenario& scenario);
};

struct BattleLoadResult {
    bool m_Ok = false;
    BattleState m_State{};
    ValidationReport m_Report{};
};

[[nodiscard]] BattleLoadResult CreateInitialBattleState(const RulesProfile& rules,
                                                        const Scenario& scenario);

// Line of sight on a loaded scenario. Endpoints are excluded from blockers.
[[nodiscard]] bool HasLineOfSight(const Scenario& scenario, const RulesProfile& rules, Hex from,
                                  Hex to);

// Visibility: same faction always sees itself; otherwise range + LOS.
[[nodiscard]] bool HasVisibility(const Scenario& scenario, const RulesProfile& rules, Hex from,
                                 Hex to);

[[nodiscard]] std::string DefaultContentRoot();
[[nodiscard]] std::string DefaultRulesPath();
[[nodiscard]] std::string DefaultScenarioPath();

struct SyntheticBattlefield {
    RulesProfile m_Rules{};
    Scenario m_Scenario{};
    BattleState m_State{};
};

[[nodiscard]] BattleLoadResult LoadSyntheticBattlefield();
[[nodiscard]] BattleLoadResult LoadSyntheticBattlefield(const std::string& contentRoot);

} // namespace NationUnborn
