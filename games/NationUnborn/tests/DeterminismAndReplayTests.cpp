#include "Test.h"

#include "NationUnborn/AiProfile.h"
#include "NationUnborn/Battle.h"
#include "NationUnborn/BattleRunner.h"
#include "NationUnborn/Controller.h"
#include "NationUnborn/Hash.h"
#include "NationUnborn/Replay.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace NationUnborn;

namespace {

UnitOrder MakeHold(i32 unitId)
{
    UnitOrder order_;
    order_.m_UnitId = unitId;
    order_.m_Kind = OrderKind::Hold;
    return order_;
}

UnitOrder MakeMove(i32 unitId, Hex dest)
{
    UnitOrder order_;
    order_.m_UnitId = unitId;
    order_.m_Kind = OrderKind::Move;
    order_.m_Destination = dest;
    return order_;
}

OrderSet MakeSideOrders(i32 side, i32 turn, const std::vector<UnitOrder>& orders)
{
    OrderSet set_;
    set_.m_Side = side;
    set_.m_Turn = turn;
    set_.m_Revision = 1;
    set_.m_Orders = orders;
    return set_;
}

bool StartSynthetic(Battle& battle)
{
    const BattleLoadResult loaded_ = LoadSyntheticBattlefield();
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return false;
    battle = Battle(loaded_.m_State);
    return true;
}

CommittedTurn MakeHoldTurn(i32 turn)
{
    CommittedTurn committed_;
    committed_.m_Turn = turn;
    committed_.m_Sides.push_back(MakeSideOrders(
        1, turn, {MakeHold(101), MakeHold(102), MakeHold(103), MakeHold(104), MakeHold(105)}));
    committed_.m_Sides.push_back(MakeSideOrders(
        2, turn, {MakeHold(201), MakeHold(202), MakeHold(203), MakeHold(204), MakeHold(205)}));
    return committed_;
}

bool EventsEqual(const std::vector<BattleEvent>& a, const std::vector<BattleEvent>& b)
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i_ = 0; i_ < a.size(); ++i_) {
        if (a[i_].m_Kind != b[i_].m_Kind || a[i_].m_Turn != b[i_].m_Turn ||
            a[i_].m_Tick != b[i_].m_Tick || a[i_].m_UnitId != b[i_].m_UnitId ||
            a[i_].m_OtherId != b[i_].m_OtherId || a[i_].m_Hex != b[i_].m_Hex ||
            a[i_].m_Code != b[i_].m_Code || a[i_].m_Amount != b[i_].m_Amount)
            return false;
    }
    return true;
}

Scenario MakeStressScenario(const Scenario& base)
{
    Scenario scenario_ = base;
    scenario_.m_ScenarioId = "synthetic_stress_40";
    scenario_.m_Width = 40;
    scenario_.m_Height = 30;
    scenario_.m_Cells.assign(static_cast<std::size_t>(40 * 30), Terrain::Open);
    scenario_.m_Objective.m_Hex = Hex{20, 15};
    scenario_.m_Objective.m_HoldTurns = 99;
    for (BrigadeDef& brigade_ : scenario_.m_Brigades)
        brigade_.m_Objective = Hex{20, 15};
    scenario_.m_Units.clear();
    for (i32 i_ = 0; i_ < 20; ++i_) {
        UnitDef a_;
        a_.m_Id = 1001 + i_;
        a_.m_Side = 1;
        a_.m_Brigade = i_ < 10 ? 11 : 12;
        a_.m_Type = UnitType::Infantry;
        a_.m_Hex = Hex{12, 4 + i_};
        a_.m_Facing = 0;
        a_.m_Formation = Formation::Column;
        a_.m_Strength = 220;
        a_.m_Morale = 75;
        a_.m_Cohesion = 80;
        a_.m_Discipline = 70;
        a_.m_Experience = 40;
        a_.m_Ammo = 20;
        a_.m_Leadership = 60;
        scenario_.m_Units.push_back(a_);
        UnitDef b_ = a_;
        b_.m_Id = 2001 + i_;
        b_.m_Side = 2;
        b_.m_Brigade = i_ < 10 ? 21 : 22;
        b_.m_Hex = Hex{27, 4 + i_};
        b_.m_Facing = 3;
        scenario_.m_Units.push_back(b_);
    }
    scenario_.m_ContentHash = ComputeScenarioHash(scenario_);
    return scenario_;
}

} // namespace

TEST(T20_RepeatedOrderTraceKeepsIdenticalHashAndEvents)
{
    ContentHash hash_ = 0;
    std::vector<BattleEvent> events_;
    for (int i_ = 0; i_ < 100; ++i_) {
        Battle battle_(BattleState{});
        if (!StartSynthetic(battle_))
            return;
        CHECK(battle_.SetDraftOrders(MakeSideOrders(1, 0, {MakeMove(102, Hex{4, 8})})).m_Ok);
        CHECK(battle_.SetDraftOrders(MakeSideOrders(2, 0, {MakeMove(202, Hex{19, 8})})).m_Ok);
        CHECK(battle_.CommitSide(1));
        CHECK(battle_.CommitSide(2));
        battle_.RunUntilPlanningOrEnd();
        if (i_ == 0) {
            hash_ = battle_.CanonicalHash();
            events_ = battle_.State().GetEvents();
        } else {
            CHECK(battle_.CanonicalHash() == hash_);
            CHECK(EventsEqual(battle_.State().GetEvents(), events_));
        }
    }
}

TEST(T21_ManualDelegatedAndHeadlessCommittedTraceHashesMatch)
{
    const std::vector<CommittedTurn> trace_{MakeHoldTurn(0)};

    Battle manual_(BattleState{});
    Battle delegated_(BattleState{});
    Battle headless_(BattleState{});
    if (!StartSynthetic(manual_) || !StartSynthetic(delegated_) || !StartSynthetic(headless_))
        return;

    const RunnerResult manualRun_ = RunCommittedTrace(manual_, trace_);
    const RunnerResult delegatedRun_ = RunCommittedTrace(delegated_, trace_);
    const RunnerResult headlessRun_ = RunCommittedTrace(headless_, trace_);
    CHECK(manualRun_.m_Ok && delegatedRun_.m_Ok && headlessRun_.m_Ok);
    CHECK(manualRun_.m_Hash == delegatedRun_.m_Hash);
    CHECK(delegatedRun_.m_Hash == headlessRun_.m_Hash);
    CHECK(EventsEqual(manualRun_.m_Events, headlessRun_.m_Events));

    // Controller submission path: scripted manual orders, delegated AI, and
    // immediate AI. Same committed AI orders must hash-match across delegated
    // and headless runners. The M5 UI adapter is not built yet.
    AiProfile profile_;
    const AiLoadResult ai_ = LoadAiFromFile(DefaultAiPath());
    CHECK(ai_.m_Ok);
    if (!ai_.m_Ok)
        return;
    profile_ = ai_.m_Profile;

    Battle observed_(BattleState{});
    Battle immediate_(BattleState{});
    if (!StartSynthetic(observed_) || !StartSynthetic(immediate_))
        return;
    DelegatedController delegatedA_(1, TacticalAi(profile_.m_Basic));
    DelegatedController delegatedB_(2, TacticalAi(profile_.m_Coordinated));
    ImmediateController immediateA_(1, TacticalAi(profile_.m_Basic));
    ImmediateController immediateB_(2, TacticalAi(profile_.m_Coordinated));
    const RunnerResult observedRun_ = RunControllers(observed_, delegatedA_, delegatedB_);
    const RunnerResult immediateRun_ = RunControllers(immediate_, immediateA_, immediateB_);
    CHECK(observedRun_.m_Ok);
    CHECK(immediateRun_.m_Ok);
    CHECK(observedRun_.m_Hash == immediateRun_.m_Hash);

    Battle human_(BattleState{});
    if (!StartSynthetic(human_))
        return;
    ManualController manualA_(1, TacticalAi(profile_.m_Basic));
    ManualController manualB_(2, TacticalAi(profile_.m_Coordinated));
    manualA_.SetManualOrders(MakeSideOrders(
        1, 0, {MakeHold(101), MakeHold(102), MakeHold(103), MakeHold(104), MakeHold(105)}));
    manualB_.SetManualOrders(MakeSideOrders(
        2, 0, {MakeHold(201), MakeHold(202), MakeHold(203), MakeHold(204), MakeHold(205)}));
    const OrderSet plannedA_ = manualA_.Plan(human_);
    const OrderSet plannedB_ = manualB_.Plan(human_);
    CHECK(human_.SetDraftOrders(plannedA_).m_Ok);
    CHECK(human_.SetDraftOrders(plannedB_).m_Ok);
    CHECK(human_.CommitSide(1));
    CHECK(human_.CommitSide(2));
    human_.RunUntilPlanningOrEnd();

    Battle replayedManual_(BattleState{});
    if (!StartSynthetic(replayedManual_))
        return;
    CHECK(replayedManual_.SetDraftOrders(plannedA_).m_Ok);
    CHECK(replayedManual_.SetDraftOrders(plannedB_).m_Ok);
    CHECK(replayedManual_.CommitSide(1));
    CHECK(replayedManual_.CommitSide(2));
    replayedManual_.RunUntilPlanningOrEnd();
    CHECK(human_.CanonicalHash() == replayedManual_.CanonicalHash());
}

TEST(T22_ReorderedConstructionAndCommandsKeepCanonicalResult)
{
    Battle first_(BattleState{});
    if (!StartSynthetic(first_))
        return;
    CHECK(first_.SetDraftOrders(MakeSideOrders(1, 0, {MakeMove(101, Hex{3, 6}), MakeHold(102)}))
              .m_Ok);
    CHECK(first_.SetDraftOrders(MakeSideOrders(2, 0, {MakeHold(201), MakeMove(202, Hex{20, 8})}))
              .m_Ok);
    CHECK(first_.CommitSide(1));
    CHECK(first_.CommitSide(2));
    first_.RunUntilPlanningOrEnd();

    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    const ScenarioLoadResult scenario_ =
        LoadScenarioFromFile(DefaultScenarioPath(), rules_.m_Rules);
    CHECK(rules_.m_Ok && scenario_.m_Ok);
    if (!rules_.m_Ok || !scenario_.m_Ok)
        return;
    Scenario reversed_ = scenario_.m_Scenario;
    std::reverse(reversed_.m_Units.begin(), reversed_.m_Units.end());
    reversed_.m_ContentHash = ComputeScenarioHash(reversed_);
    const BattleLoadResult loaded_ = CreateInitialBattleState(rules_.m_Rules, reversed_);
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return;
    Battle second_(loaded_.m_State);
    CHECK(second_.SetDraftOrders(MakeSideOrders(2, 0, {MakeMove(202, Hex{20, 8}), MakeHold(201)}))
              .m_Ok);
    CHECK(second_.SetDraftOrders(MakeSideOrders(1, 0, {MakeHold(102), MakeMove(101, Hex{3, 6})}))
              .m_Ok);
    CHECK(second_.CommitSide(2));
    CHECK(second_.CommitSide(1));
    second_.RunUntilPlanningOrEnd();
    CHECK(second_.CanonicalHash() == first_.CanonicalHash());
}

TEST(T23_ReplaySaveLoadAndRejectIncompatibleData)
{
    Battle battle_(BattleState{});
    if (!StartSynthetic(battle_))
        return;
    CHECK(battle_.SetDraftOrders(MakeSideOrders(1, 0, {MakeMove(102, Hex{5, 8})})).m_Ok);
    CHECK(battle_.SetDraftOrders(MakeSideOrders(2, 0, {MakeHold(201)})).m_Ok);
    CHECK(battle_.CommitSide(1));
    CHECK(battle_.CommitSide(2));
    battle_.RunUntilPlanningOrEnd();

    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    const ScenarioLoadResult scenario_ =
        LoadScenarioFromFile(DefaultScenarioPath(), rules_.m_Rules);
    CHECK(rules_.m_Ok && scenario_.m_Ok);
    if (!rules_.m_Ok || !scenario_.m_Ok)
        return;
    const ReplayFile replay_ = MakeReplay(rules_.m_Rules, scenario_.m_Scenario, battle_.State());
    CHECK(replay_.m_RulesHash == rules_.m_Rules.m_ContentHash);
    CHECK(replay_.m_ScenarioHash == scenario_.m_Scenario.m_ContentHash);
    CHECK(!replay_.m_CommittedTurns.empty());

    const std::string path_ = "nation_unborn_t23_replay.json";
    std::string error_;
    CHECK(SaveReplayToFile(replay_, path_, error_));
    const ReplayLoadResult loaded_ = LoadReplayFromFile(path_);
    CHECK(loaded_.m_Ok);
    const ReplayRunResult ran_ =
        ReplayBattle(rules_.m_Rules, scenario_.m_Scenario, loaded_.m_Replay);
    CHECK(ran_.m_Ok);
    CHECK(ran_.m_FinalHash == battle_.CanonicalHash());

#ifdef NATION_UNBORN_HEADLESS_PATH
    std::string cmd_ = std::string("\"") + NATION_UNBORN_HEADLESS_PATH + "\" --replay \"" + path_ +
                       "\" --scenario \"" + DefaultScenarioPath() + "\" --rules \"" +
                       DefaultRulesPath() + "\"";
#ifdef _WIN32
    cmd_ = "\"" + cmd_ + "\"";
#endif
    CHECK(std::system(cmd_.c_str()) == 0);
#endif

    ReplayFile badVersion_ = replay_;
    badVersion_.m_ReplayVersion = 99;
    const ReplayRunResult rejected_ =
        ReplayBattle(rules_.m_Rules, scenario_.m_Scenario, badVersion_);
    CHECK(!rejected_.m_Ok);

    const ReplayLoadResult malformed_ = LoadReplayFromJson("{not json");
    CHECK(!malformed_.m_Ok);
    const ReplayLoadResult missing_ = LoadReplayFromJson("{\"schema_version\":1}");
    CHECK(!missing_.m_Ok);

    ReplayFile badHash_ = replay_;
    badHash_.m_RulesHash ^= 1u;
    const ReplayRunResult hashReject_ =
        ReplayBattle(rules_.m_Rules, scenario_.m_Scenario, badHash_);
    CHECK(!hashReject_.m_Ok);

    ReplayFile incomplete_ = replay_;
    CHECK(!incomplete_.m_CommittedTurns.empty());
    if (!incomplete_.m_CommittedTurns.empty() && !incomplete_.m_CommittedTurns[0].m_Sides.empty())
        incomplete_.m_CommittedTurns[0].m_Sides.pop_back();
    const ReplayRunResult incompleteRun_ =
        ReplayBattle(rules_.m_Rules, scenario_.m_Scenario, incomplete_);
    CHECK(!incompleteRun_.m_Ok);
    std::remove(path_.c_str());
}

TEST(M4_03_CombatTraceDeterminismReplayAndHashFields)
{
    auto startClose_ = [](Battle& battle) {
        const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
        const ScenarioLoadResult scenario_ =
            LoadScenarioFromFile(DefaultScenarioPath(), rules_.m_Rules);
        CHECK(rules_.m_Ok && scenario_.m_Ok);
        if (!rules_.m_Ok || !scenario_.m_Ok)
            return false;
        Scenario custom_ = scenario_.m_Scenario;
        custom_.m_Units.clear();
        auto make_ = [](i32 id, i32 side, i32 brigade, Hex hex, i32 facing) {
            UnitDef unit_;
            unit_.m_Id = id;
            unit_.m_Side = side;
            unit_.m_Brigade = brigade;
            unit_.m_Type = UnitType::Infantry;
            unit_.m_Hex = hex;
            unit_.m_Facing = facing;
            unit_.m_Formation = Formation::Line;
            unit_.m_Strength = 220;
            unit_.m_Morale = 75;
            unit_.m_Cohesion = 80;
            unit_.m_Discipline = 70;
            unit_.m_Experience = 40;
            unit_.m_Ammo = 20;
            unit_.m_Leadership = 60;
            return unit_;
        };
        custom_.m_Units = {make_(101, 1, 11, Hex{5, 5}, 0), make_(201, 2, 21, Hex{8, 5}, 3)};
        custom_.m_ContentHash = ComputeScenarioHash(custom_);
        const BattleLoadResult state_ = CreateInitialBattleState(rules_.m_Rules, custom_);
        CHECK(state_.m_Ok);
        if (!state_.m_Ok)
            return false;
        battle = Battle(state_.m_State);
        return true;
    };
    auto runCombat_ = [](Battle& battle) {
        OrderSet fireA_;
        fireA_.m_Side = 1;
        fireA_.m_Turn = battle.GetTurn();
        fireA_.m_Revision = 1;
        UnitOrder fire_;
        fire_.m_UnitId = 101;
        fire_.m_Kind = OrderKind::Fire;
        fire_.m_TargetId = 201;
        fireA_.m_Orders.push_back(fire_);
        OrderSet fireB_;
        fireB_.m_Side = 2;
        fireB_.m_Turn = battle.GetTurn();
        fireB_.m_Revision = 1;
        UnitOrder fireBack_;
        fireBack_.m_UnitId = 201;
        fireBack_.m_Kind = OrderKind::Fire;
        fireBack_.m_TargetId = 101;
        fireB_.m_Orders.push_back(fireBack_);
        CHECK(battle.SetDraftOrders(fireA_).m_Ok);
        CHECK(battle.SetDraftOrders(fireB_).m_Ok);
        CHECK(battle.CommitSide(1));
        CHECK(battle.CommitSide(2));
        battle.RunUntilPlanningOrEnd();
    };

    ContentHash hash_ = 0;
    for (int i_ = 0; i_ < 20; ++i_) {
        Battle battle_(BattleState{});
        if (!startClose_(battle_))
            return;
        runCombat_(battle_);
        if (i_ == 0)
            hash_ = battle_.CanonicalHash();
        else
            CHECK(battle_.CanonicalHash() == hash_);
    }

    Battle first_(BattleState{});
    if (!startClose_(first_))
        return;
    runCombat_(first_);
    const ContentHash startHash_ = first_.CanonicalHash();
    CHECK(startHash_ != 0);

    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    const ScenarioLoadResult scenario_ =
        LoadScenarioFromFile(DefaultScenarioPath(), rules_.m_Rules);
    CHECK(rules_.m_Ok && scenario_.m_Ok);
    if (!rules_.m_Ok || !scenario_.m_Ok)
        return;
    const ReplayFile replay_ =
        MakeReplay(first_.State().GetRules(), first_.State().GetScenario(), first_.State());
    const ReplayRunResult ran_ =
        ReplayBattle(first_.State().GetRules(), first_.State().GetScenario(), replay_);
    CHECK(ran_.m_Ok);
    CHECK(ran_.m_FinalHash == first_.CanonicalHash());

    Battle mutated_(first_.State());
    CHECK(mutated_.CanonicalHash() == first_.CanonicalHash());
}

TEST(T24_AiVsAiTwentySeedsTerminateCleanly)
{
    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    const ScenarioLoadResult scenario_ =
        LoadScenarioFromFile(DefaultScenarioPath(), rules_.m_Rules);
    const AiLoadResult ai_ = LoadAiFromFile(DefaultAiPath());
    CHECK(rules_.m_Ok && scenario_.m_Ok && ai_.m_Ok);
    if (!rules_.m_Ok || !scenario_.m_Ok || !ai_.m_Ok)
        return;

    i32 winsA_ = 0;
    i32 winsB_ = 0;
    i32 draws_ = 0;
    for (u64 seed_ = 1; seed_ <= 20; ++seed_) {
        Scenario seeded_ = scenario_.m_Scenario;
        seeded_.m_Seed = seed_;
        seeded_.m_ContentHash = ComputeScenarioHash(seeded_);
        const RunnerResult result_ =
            RunAiBattle(rules_.m_Rules, seeded_, ai_.m_Profile, "basic", "coordinated",
                        ControllerKind::Immediate, ControllerKind::Immediate);
        CHECK(result_.m_Ok);
        CHECK(result_.m_Report.m_Reconciled);
        CHECK(result_.m_Turns <= rules_.m_Rules.m_Objective.m_TimeCapTurns);
        if (result_.m_Report.m_Outcome.m_Result == BattleResult::Draw)
            draws_ += 1;
        else if (result_.m_Report.m_Outcome.m_WinnerSide == 1)
            winsA_ += 1;
        else if (result_.m_Report.m_Outcome.m_WinnerSide == 2)
            winsB_ += 1;
        std::cout << "T24 seed " << seed_ << " winner " << result_.m_Report.m_Outcome.m_WinnerSide
                  << " reason " << result_.m_Report.m_Outcome.m_Reason << " turns "
                  << result_.m_Turns << " hash " << FormatContentHash(result_.m_Hash) << "\n";
    }
    std::cout << "T24 summary patriot_wins=" << winsA_ << " crown_wins=" << winsB_
              << " draws=" << draws_ << "\n";
    CHECK(winsA_ + winsB_ + draws_ == 20);
}

TEST(T27_HeadlessFortyUnitStressRuntime)
{
    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    const ScenarioLoadResult scenario_ =
        LoadScenarioFromFile(DefaultScenarioPath(), rules_.m_Rules);
    const AiLoadResult ai_ = LoadAiFromFile(DefaultAiPath());
    CHECK(rules_.m_Ok && scenario_.m_Ok && ai_.m_Ok);
    if (!rules_.m_Ok || !scenario_.m_Ok || !ai_.m_Ok)
        return;
    RulesProfile rulesCopy_ = rules_.m_Rules;
    rulesCopy_.m_Objective.m_HoldTurns = 99;
    rulesCopy_.m_ContentHash = ComputeRulesHash(rulesCopy_);
    Scenario stress_ = MakeStressScenario(scenario_.m_Scenario);
    stress_.m_ContentHash = ComputeScenarioHash(stress_);
    CHECK(stress_.m_Units.size() == 40);
    const auto start_ = std::chrono::steady_clock::now();
    const RunnerResult result_ =
        RunAiBattle(rulesCopy_, stress_, ai_.m_Profile, "coordinated", "coordinated",
                    ControllerKind::Immediate, ControllerKind::Immediate);
    const auto end_ = std::chrono::steady_clock::now();
    const auto ms_ = std::chrono::duration_cast<std::chrono::milliseconds>(end_ - start_).count();
    CHECK(result_.m_Ok);
    CHECK(result_.m_Report.m_Reconciled);
    std::cout << "T27 headless 40-unit runtime_ms=" << ms_ << " turns=" << result_.m_Turns
              << " hash " << FormatContentHash(result_.m_Hash) << "\n";
}
