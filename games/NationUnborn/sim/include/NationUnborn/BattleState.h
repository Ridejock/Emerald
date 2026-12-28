#pragma once

// Authoritative battle state. M1 constructed turn-0 planning state. M2 adds
// WEGO orders, action progress, fog memory, and the event log. Mutation goes
// through Battle so planning drafts cannot silently rewrite unit positions.

#include <string>
#include <vector>

#include <optional>

#include "NationUnborn/Events.h"
#include "NationUnborn/Fog.h"
#include "NationUnborn/Hash.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Orders.h"
#include "NationUnborn/RulesProfile.h"
#include "NationUnborn/Scenario.h"
#include "NationUnborn/Types.h"
#include "NationUnborn/Validation.h"

namespace NationUnborn {

class Battle;
struct BattleStateAccess;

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
    ActionKind m_Action = ActionKind::None;
    i32 m_ActionDuration = 0;
    i32 m_FaceTarget = 0;
    Formation m_FormTarget = Formation::Line;
    std::vector<Hex> m_Path;
    i32 m_PathIndex = 0;
    i32 m_ConsecutiveBlocks = 0;
    bool m_Stalled = false;
    std::optional<i32> m_FinalFacing;
    std::vector<UnitOrder> m_Orders;
    std::vector<UnitOrder> m_Standing;
    i32 m_InitialStrength = 0;
    i32 m_OutOfFight = 0;
    i32 m_AmmoSpent = 0;
    i32 m_ChargeTarget = 0;
    bool m_IncomingFire = false;
};

struct BattleOutcome {
    BattleResult m_Result = BattleResult::None;
    i32 m_WinnerSide = 0;
    std::string m_Reason;
};

// Frozen orders recorded when both factions commit. Replay reconstructs a
// battle from the initial setup plus this history. Mid-resolution saves stay
// deferred.
struct CommittedTurn {
    i32 m_Turn = 0;
    std::vector<OrderSet> m_Sides;
};

struct BrigadeState {
    i32 m_Id = 0;
    i32 m_Side = 0;
    std::vector<i32> m_Members;
    i32 m_CommanderRating = 0;
    Hex m_Objective{};
    std::string m_Stance;
    BrigadeOrder m_Order{};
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
    [[nodiscard]] const std::vector<BattleEvent>& GetEvents() const { return m_Events; }
    [[nodiscard]] const BattleOutcome& GetOutcome() const { return m_Outcome; }
    [[nodiscard]] i32 GetObjectiveHolder() const { return m_ObjectiveHolder; }
    [[nodiscard]] i32 GetObjectiveHoldTurns() const { return m_ObjectiveHoldTurns; }
    [[nodiscard]] const std::vector<CommittedTurn>& GetCommittedTurns() const
    {
        return m_CommittedTurns;
    }
    [[nodiscard]] const UnitState* FindUnit(i32 id) const;
    [[nodiscard]] const UnitState* UnitAt(Hex hex) const;
    [[nodiscard]] bool SideCommitted(i32 side) const;

private:
    friend struct BattleStateFactory;
    friend class Battle;
    friend struct BattleStateAccess;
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
    std::vector<BattleEvent> m_Events;
    OrderSet m_DraftA{};
    OrderSet m_DraftB{};
    bool m_HasDraftA = false;
    bool m_HasDraftB = false;
    bool m_CommittedA = false;
    bool m_CommittedB = false;
    std::vector<RememberedContact> m_MemoryA;
    std::vector<RememberedContact> m_MemoryB;
    std::vector<BattleEvent> m_FactionEventsA;
    std::vector<BattleEvent> m_FactionEventsB;
    BattleOutcome m_Outcome{};
    i32 m_ObjectiveHolder = 0;
    i32 m_ObjectiveHoldTurns = 0;
    i32 m_BrokenTicksA = 0;
    i32 m_BrokenTicksB = 0;
    std::vector<i32> m_InitialStrength;
    std::vector<i32> m_InitialAmmo;
    std::vector<CommittedTurn> m_CommittedTurns;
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
[[nodiscard]] std::string DefaultPlaytestScenarioPath();

// Copies the scenario objective hold onto the rules profile when they differ,
// then recomputes the rules content hash. Existing fixtures keep matching holds.
void ApplyScenarioObjectiveHold(RulesProfile& rules, const Scenario& scenario);

struct SyntheticBattlefield {
    RulesProfile m_Rules{};
    Scenario m_Scenario{};
    BattleState m_State{};
};

[[nodiscard]] BattleLoadResult LoadSyntheticBattlefield();
[[nodiscard]] BattleLoadResult LoadSyntheticBattlefield(const std::string& contentRoot);

} // namespace NationUnborn
