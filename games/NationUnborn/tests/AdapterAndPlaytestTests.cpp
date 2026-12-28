#include "Test.h"

#include "BattleSession.h"
#include "NationUnborn/Battle.h"
#include "NationUnborn/BattleRunner.h"
#include "NationUnborn/Combat.h"
#include "NationUnborn/Events.h"
#include "NationUnborn/Hash.h"
#include "NationUnborn/Replay.h"

#include <filesystem>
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

UnitOrder MakeForm(i32 unitId, Formation formation)
{
    UnitOrder order_;
    order_.m_UnitId = unitId;
    order_.m_Kind = OrderKind::Form;
    order_.m_Formation = formation;
    return order_;
}

UnitOrder MakeWithdraw(i32 unitId)
{
    UnitOrder order_;
    order_.m_UnitId = unitId;
    order_.m_Kind = OrderKind::Withdraw;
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

std::string TempReplayPath()
{
    return (std::filesystem::temp_directory_path() / "nation_unborn_playtest_replay.json").string();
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

bool TimelineHas(const BattleSession& session, const std::string& text)
{
    for (const std::string& line_ : session.Timeline()) {
        if (line_.find(text) != std::string::npos)
            return true;
    }
    return false;
}

std::vector<std::string> MoraleTransitionLines(const BattleSession& session)
{
    std::vector<std::string> lines_;
    for (const std::string& line_ : session.Timeline()) {
        if (line_.find("morale dropped to") != std::string::npos ||
            line_.find("morale recovered to") != std::string::npos)
            lines_.push_back(line_);
    }
    return lines_;
}

bool EventsMovedTo(const Battle& battle, i32 unitId, Hex hex)
{
    for (const BattleEvent& event_ : battle.State().GetEvents()) {
        if (event_.m_Kind == EventKind::MoveAccepted && event_.m_UnitId == unitId &&
            event_.m_Hex == hex)
            return true;
    }
    return false;
}

bool EventsHave(const Battle& battle, EventKind kind)
{
    for (const BattleEvent& event_ : battle.State().GetEvents()) {
        if (event_.m_Kind == kind)
            return true;
    }
    return false;
}

TEST(T21_AdapterMultiTurnMoveAndCombatSequence)
{
    BattleSession session_;
    SessionLoadOptions options_;
    options_.m_Fixture = SessionFixture::Synthetic;
    options_.m_ContentRoot = DefaultContentRoot();
    options_.m_PlayerSide = 1;
    std::string error_;
    CHECK(session_.Load(options_, error_));
    if (!session_.IsLoaded())
        return;

    const UnitState* before_ = session_.GetBattle().State().FindUnit(102);
    CHECK(before_ != nullptr);
    if (before_ != nullptr)
        CHECK(before_->m_Formation == Formation::Column);
    CHECK(session_.QueueUnitOrder(MakeForm(102, Formation::Line)).m_Ok);
    CHECK(session_.QueueUnitOrder(MakeMove(102, Hex{6, 8})).m_Ok);
    CHECK(session_.CommitPlanning(true, error_));
    session_.ResolveImmediately();
    CHECK(session_.GetBattle().GetPhase() == BattlePhase::Planning);

    const UnitState* formed_ = session_.GetBattle().State().FindUnit(102);
    CHECK(formed_ != nullptr);
    if (formed_ != nullptr) {
        CHECK(formed_->m_Formation == Formation::Line);
        CHECK((formed_->m_Hex != Hex{2, 8}));
    }
    CHECK(EventsHave(session_.GetBattle(), EventKind::FormationChanged));
    CHECK(TimelineHas(session_, "changed formation"));

    i32 guard_ = 0;
    while (session_.GetBattle().GetPhase() == BattlePhase::Planning && guard_ < 8 &&
           !EventsHave(session_.GetBattle(), EventKind::VolleyFired) &&
           !EventsHave(session_.GetBattle(), EventKind::Casualties) &&
           !EventsHave(session_.GetBattle(), EventKind::ChargeResolved)) {
        CHECK(session_.CommitPlanning(true, error_));
        session_.ResolveImmediately();
        guard_ += 1;
    }
    CHECK(EventsHave(session_.GetBattle(), EventKind::VolleyFired) ||
          EventsHave(session_.GetBattle(), EventKind::Casualties) ||
          EventsHave(session_.GetBattle(), EventKind::ChargeResolved));
    CHECK(TimelineHas(session_, "fired") || TimelineHas(session_, "lost") ||
          TimelineHas(session_, "Charge"));

    const BattleLoadResult loaded_ = LoadSyntheticBattlefield();
    CHECK(loaded_.m_Ok);
    Battle headless_(loaded_.m_State);
    for (const CommittedTurn& turn_ : session_.GetBattle().GetCommittedTurns())
        CHECK(ApplyCommittedTurn(headless_, turn_, error_));
    CHECK(session_.Hash() == headless_.CanonicalHash());
}

TEST(M5_LimberThenMoveExecutesFromPredictedFormation)
{
    BattleSession session_;
    SessionLoadOptions options_;
    options_.m_Fixture = SessionFixture::Synthetic;
    options_.m_ContentRoot = DefaultContentRoot();
    options_.m_PlayerSide = 1;
    std::string error_;
    CHECK(session_.Load(options_, error_));
    if (!session_.IsLoaded())
        return;

    CHECK(session_.QueueUnitOrder(MakeForm(105, Formation::Deployed)).m_Ok);
    CHECK(session_.CommitPlanning(true, error_));
    session_.ResolveImmediately();
    const UnitState* deployed_ = session_.GetBattle().State().FindUnit(105);
    CHECK(deployed_ != nullptr);
    if (deployed_ != nullptr)
        CHECK(deployed_->m_Formation == Formation::Deployed);

    const Hex start_ = deployed_ == nullptr ? Hex{} : deployed_->m_Hex;
    CHECK(!session_.QueueUnitOrder(MakeMove(105, Hex{start_.m_Q + 1, start_.m_R})).m_Ok);
    CHECK(session_.QueueUnitOrder(MakeForm(105, Formation::Limbered)).m_Ok);
    const OrderValidation move_ =
        session_.QueueUnitOrder(MakeMove(105, Hex{start_.m_Q + 1, start_.m_R}));
    CHECK(move_.m_Ok);
    CHECK(session_.UnitQueue(105).size() == 2);
    CHECK(session_.PredictedFormation(105) == Formation::Limbered);
    CHECK(session_.CommitPlanning(true, error_));
    session_.ResolveImmediately();
    const UnitState* moved_ = session_.GetBattle().State().FindUnit(105);
    CHECK(moved_ != nullptr);
    if (moved_ != nullptr) {
        CHECK(moved_->m_Formation == Formation::Limbered);
        CHECK((moved_->m_Hex != start_));
    }
}

TEST(M5_TwoConsecutiveMovesUsePredictedStart)
{
    BattleSession session_;
    SessionLoadOptions options_;
    options_.m_Fixture = SessionFixture::Synthetic;
    options_.m_ContentRoot = DefaultContentRoot();
    options_.m_PlayerSide = 1;
    std::string error_;
    CHECK(session_.Load(options_, error_));
    if (!session_.IsLoaded())
        return;

    CHECK(session_.QueueUnitOrder(MakeMove(102, Hex{4, 8})).m_Ok);
    CHECK((session_.PredictedHex(102) == Hex{4, 8}));
    const OrderValidation second_ = session_.QueueUnitOrder(MakeMove(102, Hex{6, 8}));
    CHECK(second_.m_Ok);
    const std::vector<UnitOrder> queue_ = session_.UnitQueue(102);
    CHECK(queue_.size() == 2);
    if (queue_.size() == 2) {
        CHECK(!queue_[1].m_Path.empty());
        CHECK((queue_[1].m_Path.front() == Hex{4, 8}));
        CHECK((queue_[1].m_Path.back() == Hex{6, 8}));
    }
    CHECK(session_.CommitPlanning(true, error_));
    session_.ResolveImmediately();
    const UnitState* moved_ = session_.GetBattle().State().FindUnit(102);
    CHECK(moved_ != nullptr);
    if (moved_ != nullptr)
        CHECK((moved_->m_Hex == Hex{6, 8}));
}

TEST(M5_MoveToOriginFollowedBySecondMoveExecutes)
{
    BattleSession session_;
    SessionLoadOptions options_;
    options_.m_Fixture = SessionFixture::Synthetic;
    options_.m_ContentRoot = DefaultContentRoot();
    options_.m_PlayerSide = 1;
    std::string error_;
    CHECK(session_.Load(options_, error_));
    if (!session_.IsLoaded())
        return;

    const UnitState* start_ = session_.GetBattle().State().FindUnit(102);
    CHECK(start_ != nullptr);
    const Hex origin_{0, 0};
    const Hex follow_{1, 0};
    CHECK(session_.GetBattle().State().GetScenario().Contains(origin_));
    CHECK(session_.QueueUnitOrder(MakeMove(102, origin_)).m_Ok);
    CHECK((session_.PredictedHex(102) == origin_));
    const std::vector<UnitOrder> firstQueue_ = session_.UnitQueue(102);
    CHECK(firstQueue_.size() == 1);
    if (firstQueue_.size() == 1) {
        CHECK(!firstQueue_.front().m_Path.empty());
        CHECK((firstQueue_.front().m_Path.back() == origin_));
    }

    const OrderValidation second_ = session_.QueueUnitOrder(MakeMove(102, follow_));
    CHECK(second_.m_Ok);
    const std::vector<UnitOrder> queue_ = session_.UnitQueue(102);
    CHECK(queue_.size() == 2);
    if (queue_.size() == 2) {
        CHECK(!queue_[1].m_Path.empty());
        CHECK((queue_[1].m_Path.front() == origin_));
        CHECK((queue_[1].m_Path.back() == follow_));
    }
    CHECK((session_.PredictedHex(102) == follow_));

    CHECK(session_.CommitPlanning(true, error_));
    bool visitedOrigin_ = false;
    bool reachedFollowAfterOrigin_ = false;
    i32 guard_ = 0;
    while (guard_ < 240) {
        const UnitState* live_ = session_.GetBattle().State().FindUnit(102);
        if (live_ != nullptr && live_->m_Hex == origin_)
            visitedOrigin_ = true;
        if (visitedOrigin_ && live_ != nullptr && live_->m_Hex == follow_) {
            reachedFollowAfterOrigin_ = true;
            break;
        }
        if (session_.GetBattle().GetPhase() == BattlePhase::Resolving) {
            CHECK(session_.StepResolutionTick(error_));
        } else if (session_.GetBattle().GetPhase() == BattlePhase::Planning) {
            if (live_ != nullptr && live_->m_Hex == follow_)
                break;
            if (session_.UnitQueue(102).empty()) {
                if (!visitedOrigin_)
                    CHECK(session_.QueueUnitOrder(MakeMove(102, origin_)).m_Ok);
                CHECK(session_.QueueUnitOrder(MakeMove(102, follow_)).m_Ok);
            }
            CHECK(session_.CommitPlanning(true, error_));
        } else {
            break;
        }
        guard_ += 1;
    }
    CHECK(visitedOrigin_);
    CHECK(reachedFollowAfterOrigin_);
    CHECK(EventsMovedTo(session_.GetBattle(), 102, origin_));
    CHECK(EventsMovedTo(session_.GetBattle(), 102, follow_));
    const UnitState* moved_ = session_.GetBattle().State().FindUnit(102);
    CHECK(moved_ != nullptr);
    if (moved_ != nullptr)
        CHECK((moved_->m_Hex == follow_));
}

TEST(M5_WithdrawWithoutDestinationKeepsPredictedHex)
{
    BattleSession session_;
    SessionLoadOptions options_;
    options_.m_Fixture = SessionFixture::Synthetic;
    options_.m_ContentRoot = DefaultContentRoot();
    options_.m_PlayerSide = 1;
    std::string error_;
    CHECK(session_.Load(options_, error_));
    if (!session_.IsLoaded())
        return;

    const UnitState* unit_ = session_.GetBattle().State().FindUnit(101);
    CHECK(unit_ != nullptr);
    const Hex start_ = unit_ == nullptr ? Hex{} : unit_->m_Hex;
    CHECK(session_.QueueUnitOrder(MakeWithdraw(101)).m_Ok);
    const std::vector<UnitOrder> queue_ = session_.UnitQueue(101);
    CHECK(queue_.size() == 1);
    if (queue_.size() == 1) {
        CHECK(queue_.front().m_Kind == OrderKind::Withdraw);
        CHECK((queue_.front().m_Destination == Hex{}));
        if (!queue_.front().m_Path.empty())
            CHECK((session_.PredictedHex(101) == queue_.front().m_Path.back()));
        else
            CHECK((session_.PredictedHex(101) == start_));
    }
}

TEST(M5_FriendlyMoraleBandsMatchSimulationAndStayOffEnemyViews)
{
    BattleSession session_;
    SessionLoadOptions options_;
    options_.m_Fixture = SessionFixture::Playtest;
    options_.m_ContentRoot = DefaultContentRoot();
    options_.m_PlayerSide = 1;
    std::string error_;
    CHECK(session_.Load(options_, error_));
    if (!session_.IsLoaded())
        return;

    const FactionView view_ = session_.PlayerView();
    CHECK(!view_.m_OwnUnits.empty());
    for (const OwnUnitView& unit_ : view_.m_OwnUnits) {
        const UnitState* live_ = session_.GetBattle().State().FindUnit(unit_.m_Id);
        CHECK(live_ != nullptr);
        if (live_ == nullptr)
            continue;
        CHECK(unit_.m_MoraleBand == ClassifyMoraleBand(session_.Rules(), live_->m_Morale,
                                                       live_->m_Cohesion, live_->m_Routed));
    }
    for (const VisibleEnemyView& enemy_ : view_.m_VisibleEnemies) {
        CHECK(enemy_.m_Id != 0);
        CHECK(view_.FindOwn(enemy_.m_Id) == nullptr);
    }

    i32 guard_ = 0;
    bool sawFriendlyShift_ = false;
    while (session_.GetBattle().GetPhase() == BattlePhase::Planning && guard_ < 8) {
        CHECK(session_.CommitPlanning(true, error_));
        session_.ResolveImmediately();
        guard_ += 1;
        if (TimelineHas(session_, "morale dropped to") ||
            TimelineHas(session_, "morale recovered to")) {
            sawFriendlyShift_ = true;
            break;
        }
    }
    CHECK(sawFriendlyShift_);
    const std::vector<std::string> immediateLines_ = MoraleTransitionLines(session_);
    CHECK(!immediateLines_.empty());
    for (const std::string& line_ : immediateLines_)
        CHECK(line_.find("Unit 20") == std::string::npos);

    BattleSession stepped_;
    CHECK(stepped_.Load(options_, error_));
    for (i32 turn_ = 0; turn_ < guard_; ++turn_) {
        CHECK(stepped_.CommitPlanning(true, error_));
        while (stepped_.GetBattle().GetPhase() == BattlePhase::Resolving)
            CHECK(stepped_.StepResolutionTick(error_));
    }
    CHECK(MoraleTransitionLines(stepped_) == immediateLines_);

    const std::string path_ = TempReplayPath();
    CHECK(session_.SaveReplay(path_, error_));
    BattleSession replayed_;
    CHECK(replayed_.Load(options_, error_));
    CHECK(replayed_.LoadReplay(path_, error_));
    CHECK(MoraleTransitionLines(replayed_) == immediateLines_);
    CHECK(replayed_.Hash() == session_.Hash());
}

TEST(M5_RejectedReplacementPreservesExistingOrders)
{
    BattleSession session_;
    SessionLoadOptions options_;
    options_.m_Fixture = SessionFixture::Synthetic;
    options_.m_ContentRoot = DefaultContentRoot();
    std::string error_;
    CHECK(session_.Load(options_, error_));
    if (!session_.IsLoaded())
        return;
    CHECK(session_.QueueUnitOrder(MakeMove(102, Hex{5, 8})).m_Ok);
    CHECK(session_.UnitQueue(102).size() == 1);
    UnitOrder bad_;
    bad_.m_UnitId = 102;
    bad_.m_Kind = OrderKind::Fire;
    bad_.m_TargetId = 201;
    const OrderValidation rejected_ = session_.QueueUnitOrder(bad_);
    CHECK(!rejected_.m_Ok);
    CHECK(session_.UnitQueue(102).size() == 1);
    CHECK(session_.UnitQueue(102).front().m_Kind == OrderKind::Move);
}

TEST(M5_MultiActionQueueAndCancel)
{
    BattleSession session_;
    SessionLoadOptions options_;
    options_.m_Fixture = SessionFixture::Synthetic;
    options_.m_ContentRoot = DefaultContentRoot();
    std::string error_;
    CHECK(session_.Load(options_, error_));
    if (!session_.IsLoaded())
        return;
    CHECK(session_.QueueUnitOrder(MakeMove(102, Hex{5, 8})).m_Ok);
    CHECK(session_.QueueUnitOrder(MakeForm(102, Formation::Line)).m_Ok);
    CHECK(session_.UnitQueue(102).size() == 2);
    session_.CancelLastUnitOrder(102);
    CHECK(session_.UnitQueue(102).size() == 1);
    CHECK(session_.UnitQueue(102).front().m_Kind == OrderKind::Move);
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
    CHECK(!session_.Timeline().empty());
    const ContentHash hash_ = session_.Hash();
    const std::string path_ = TempReplayPath();
    CHECK(session_.SaveReplay(path_, error_));

    BattleSession replayed_;
    CHECK(replayed_.Load(options_, error_));
    CHECK(replayed_.Rules().m_Objective.m_HoldTurns == 4);
    CHECK(replayed_.LoadReplay(path_, error_));
    CHECK(replayed_.Hash() == hash_);
    CHECK(!replayed_.Timeline().empty());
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
