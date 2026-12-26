#include "Test.h"

#include "BattleSession.h"
#include "NationUnborn/Battle.h"
#include "NationUnborn/BattleRunner.h"
#include "NationUnborn/Hash.h"
#include "NationUnborn/Replay.h"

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

OrderSet MakeSideOrders(i32 side, i32 turn, const std::vector<UnitOrder>& orders)
{
    OrderSet set_;
    set_.m_Side = side;
    set_.m_Turn = turn;
    set_.m_Revision = 1;
    set_.m_Orders = orders;
    return set_;
}

} // namespace

TEST(M5_PlaytestFixtureUsesFourTurnHoldAndDefaultStaysTwo)
{
    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    CHECK(rules_.m_Ok);
    CHECK(rules_.m_Rules.m_Objective.m_HoldTurns == 2);
    const ScenarioLoadResult synthetic_ =
        LoadScenarioFromFile(DefaultScenarioPath(), rules_.m_Rules);
    CHECK(synthetic_.m_Ok);
    CHECK(synthetic_.m_Scenario.m_Objective.m_HoldTurns == 2);
    const ScenarioLoadResult playtest_ =
        LoadScenarioFromFile(DefaultPlaytestScenarioPath(), rules_.m_Rules);
    CHECK(playtest_.m_Ok);
    CHECK(playtest_.m_Scenario.m_ScenarioId == "synthetic_bilateral_playtest_v1");
    CHECK(playtest_.m_Scenario.m_Objective.m_HoldTurns == 4);

    RulesProfile playtestRules_ = rules_.m_Rules;
    ApplyScenarioObjectiveHold(playtestRules_, playtest_.m_Scenario);
    CHECK(playtestRules_.m_Objective.m_HoldTurns == 4);
    CHECK(playtestRules_.m_ContentHash != rules_.m_Rules.m_ContentHash);

    RulesProfile unchanged_ = rules_.m_Rules;
    ApplyScenarioObjectiveHold(unchanged_, synthetic_.m_Scenario);
    CHECK(unchanged_.m_Objective.m_HoldTurns == 2);
    CHECK(unchanged_.m_ContentHash == rules_.m_Rules.m_ContentHash);
}

TEST(T21_InteractiveAdapterCommittedTraceMatchesHeadless)
{
    BattleSession session_;
    SessionLoadOptions options_;
    options_.m_Fixture = SessionFixture::Synthetic;
    options_.m_ContentRoot = DefaultContentRoot();
    std::string error_;
    CHECK(session_.Load(options_, error_));
    if (!session_.IsLoaded())
        return;

    std::vector<UnitOrder> patriot_;
    std::vector<UnitOrder> crown_;
    for (const UnitState& unit_ : session_.GetBattle().State().GetUnits()) {
        if (unit_.m_Side == 1)
            patriot_.push_back(MakeHold(unit_.m_Id));
        else
            crown_.push_back(MakeHold(unit_.m_Id));
    }
    CommittedTurn turn_;
    turn_.m_Turn = 0;
    turn_.m_Sides.push_back(MakeSideOrders(1, 0, patriot_));
    turn_.m_Sides.push_back(MakeSideOrders(2, 0, crown_));

    CHECK(session_.ApplyCommittedTrace({turn_}, error_));
    const ContentHash adapterHash_ = session_.Hash();

    const BattleLoadResult loaded_ = LoadSyntheticBattlefield();
    CHECK(loaded_.m_Ok);
    Battle headless_(loaded_.m_State);
    CHECK(ApplyCommittedTurn(headless_, turn_, error_));
    CHECK(adapterHash_ == headless_.CanonicalHash());
}

TEST(M5_PlaytestReplayReproducesFourTurnHold)
{
    BattleSession session_;
    SessionLoadOptions options_;
    options_.m_Fixture = SessionFixture::Playtest;
    options_.m_ContentRoot = DefaultContentRoot();
    options_.m_PlayerDelegated = true;
    std::string error_;
    CHECK(session_.Load(options_, error_));
    if (!session_.IsLoaded())
        return;
    CHECK(session_.Rules().m_Objective.m_HoldTurns == 4);
    CHECK(session_.GetBattle().State().GetObjective().m_HoldTurns == 4);
    CHECK(session_.RunDelegatedToEnd(error_));
    const ContentHash hash_ = session_.Hash();
    const std::string path_ = "/tmp/nation_unborn_playtest_replay.json";
    CHECK(session_.SaveReplay(path_, error_));

    BattleSession replayed_;
    CHECK(replayed_.Load(options_, error_));
    CHECK(replayed_.Rules().m_Objective.m_HoldTurns == 4);
    CHECK(replayed_.LoadReplay(path_, error_));
    CHECK(replayed_.Hash() == hash_);
}

TEST(T28_AutomatedBothFactionsCanFinishPlaytestBattle)
{
    for (const i32 side_ : {1, 2}) {
        BattleSession session_;
        SessionLoadOptions options_;
        options_.m_Fixture = SessionFixture::Playtest;
        options_.m_ContentRoot = DefaultContentRoot();
        options_.m_PlayerSide = side_;
        options_.m_PlayerDelegated = true;
        std::string error_;
        CHECK(session_.Load(options_, error_));
        if (!session_.IsLoaded())
            continue;
        CHECK(session_.PlayerSide() == side_);
        CHECK(session_.RunDelegatedToEnd(error_));
        CHECK(session_.GetBattle().GetPhase() == BattlePhase::Finished);
        CHECK(session_.Report().m_Reconciled);
        std::cout << "T28 automated side=" << side_
                  << " hash=" << FormatContentHash(session_.Hash())
                  << " reason=" << session_.GetBattle().GetOutcome().m_Reason << "\n";
    }
}
