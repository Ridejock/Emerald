#include "Test.h"

#include "NationUnborn/AiProfile.h"
#include "NationUnborn/Battle.h"
#include "NationUnborn/BattleRunner.h"
#include "NationUnborn/BattleState.h"
#include "NationUnborn/Controller.h"
#include "NationUnborn/PlanningContext.h"
#include "NationUnborn/TacticalAi.h"

#include <set>
#include <string>
#include <utility>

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

UnitOrder MakeFire(i32 unitId, i32 targetId)
{
    UnitOrder order_;
    order_.m_UnitId = unitId;
    order_.m_Kind = OrderKind::Fire;
    order_.m_TargetId = targetId;
    return order_;
}

UnitOrder MakeCharge(i32 unitId, i32 targetId)
{
    UnitOrder order_;
    order_.m_UnitId = unitId;
    order_.m_Kind = OrderKind::Charge;
    order_.m_TargetId = targetId;
    return order_;
}

UnitDef MakeUnit(i32 id, i32 side, i32 brigade, Hex hex, i32 facing)
{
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
}

UnitDef MakeArtillery(i32 id, i32 side, i32 brigade, Hex hex, i32 facing, Formation formation)
{
    UnitDef unit_ = MakeUnit(id, side, brigade, hex, facing);
    unit_.m_Type = UnitType::Artillery;
    unit_.m_Formation = formation;
    unit_.m_Strength = 40;
    return unit_;
}

bool StartCustom(Battle& battle, const std::vector<UnitDef>& units)
{
    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    CHECK(rules_.m_Ok);
    if (!rules_.m_Ok)
        return false;
    const ScenarioLoadResult loaded_ = LoadScenarioFromFile(DefaultScenarioPath(), rules_.m_Rules);
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return false;
    Scenario scenario_ = loaded_.m_Scenario;
    scenario_.m_Units = units;
    scenario_.m_ContentHash = ComputeScenarioHash(scenario_);
    const BattleLoadResult state_ = CreateInitialBattleState(rules_.m_Rules, scenario_);
    CHECK(state_.m_Ok);
    if (!state_.m_Ok)
        return false;
    battle = Battle(state_.m_State);
    return true;
}

BrigadeOrder MakeBrigade(i32 brigadeId, BrigadeOrderKind kind, Hex objective)
{
    BrigadeOrder order_;
    order_.m_BrigadeId = brigadeId;
    order_.m_Kind = kind;
    order_.m_Objective = objective;
    return order_;
}

bool HasKind(const OrderSet& orders, i32 unitId, OrderKind kind)
{
    for (const UnitOrder& order_ : orders.m_Orders) {
        if (order_.m_UnitId == unitId && order_.m_Kind == kind)
            return true;
    }
    return false;
}

i32 CountUnitOrders(const OrderSet& orders, i32 unitId)
{
    i32 count_ = 0;
    for (const UnitOrder& order_ : orders.m_Orders) {
        if (order_.m_UnitId == unitId)
            count_ += 1;
    }
    return count_;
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

bool LoadPresets(AiProfile& profile)
{
    const AiLoadResult loaded_ = LoadAiFromFile(DefaultAiPath());
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return false;
    profile = loaded_.m_Profile;
    return true;
}

bool OrdersMentionHidden(const OrderSet& orders, const FactionView& view)
{
    for (const UnitOrder& order_ : orders.m_Orders) {
        if ((order_.m_Kind == OrderKind::Fire || order_.m_Kind == OrderKind::Charge) &&
            order_.m_TargetId != 0 && view.FindVisibleEnemy(order_.m_TargetId) == nullptr)
            return true;
        if (view.FindOwn(order_.m_UnitId) == nullptr)
            return true;
    }
    return false;
}

} // namespace

TEST(T17_DelegationOverrideAndRoutedCommandScope)
{
    Battle battle_(BattleState{});
    if (!StartSynthetic(battle_))
        return;
    AiProfile profile_;
    if (!LoadPresets(profile_))
        return;

    OrderSet foreign_ = MakeSideOrders(1, 0, {MakeHold(201)});
    CHECK(!battle_.ValidateOrders(1, foreign_).m_Ok);
    CHECK(battle_.ValidateOrders(1, foreign_).HasCode("foreign_unit"));

    TacticalAi ai_(profile_.m_Coordinated);
    ManualController manual_(1, ai_);
    const OrderSet delegated_ = ImmediateController(1, ai_).Plan(battle_);
    CHECK(!delegated_.m_Orders.empty());
    manual_.SetManualOrders(MakeSideOrders(1, 0, {MakeMove(101, Hex{3, 6})}));
    const OrderSet merged_ = manual_.Plan(battle_);
    i32 moveCount_ = 0;
    i32 hold101_ = 0;
    for (const UnitOrder& order_ : merged_.m_Orders) {
        if (order_.m_UnitId == 101 && order_.m_Kind == OrderKind::Move)
            moveCount_ += 1;
        if (order_.m_UnitId == 101 && order_.m_Kind != OrderKind::Move)
            hold101_ += 1;
    }
    CHECK(moveCount_ == 1);
    CHECK(hold101_ == 0);
    CHECK(battle_.ValidateOrders(1, merged_).m_Ok);

    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    const ScenarioLoadResult scenario_ =
        LoadScenarioFromFile(DefaultScenarioPath(), rules_.m_Rules);
    CHECK(rules_.m_Ok && scenario_.m_Ok);
    if (!rules_.m_Ok || !scenario_.m_Ok)
        return;
    Scenario custom_ = scenario_.m_Scenario;
    custom_.m_Units.clear();
    UnitDef broken_;
    broken_.m_Id = 101;
    broken_.m_Side = 1;
    broken_.m_Brigade = 11;
    broken_.m_Type = UnitType::Infantry;
    broken_.m_Hex = Hex{4, 5};
    broken_.m_Facing = 0;
    broken_.m_Formation = Formation::Line;
    broken_.m_Strength = 220;
    broken_.m_Morale = 10;
    broken_.m_Cohesion = 10;
    broken_.m_Discipline = 70;
    broken_.m_Experience = 40;
    broken_.m_Ammo = 20;
    broken_.m_Leadership = 60;
    UnitDef enemy_ = broken_;
    enemy_.m_Id = 201;
    enemy_.m_Side = 2;
    enemy_.m_Brigade = 21;
    enemy_.m_Hex = Hex{20, 5};
    enemy_.m_Facing = 3;
    enemy_.m_Morale = 75;
    enemy_.m_Cohesion = 80;
    custom_.m_Units = {broken_, enemy_};
    custom_.m_ContentHash = ComputeScenarioHash(custom_);
    const BattleLoadResult loaded_ = CreateInitialBattleState(rules_.m_Rules, custom_);
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return;
    Battle routed_(loaded_.m_State);
    CHECK(routed_.SetDraftOrders(MakeSideOrders(1, 0, {MakeMove(101, Hex{6, 5})})).m_Ok);
    CHECK(routed_.SetDraftOrders(MakeSideOrders(2, 0, {MakeHold(201)})).m_Ok);
    CHECK(routed_.CommitSide(1));
    CHECK(routed_.CommitSide(2));
    const std::vector<BattleEvent> routedEvents_ = routed_.StepTick();
    CHECK(!routedEvents_.empty());
    const UnitState* unit_ = routed_.State().FindUnit(101);
    CHECK(unit_ != nullptr);
    if (unit_ != nullptr) {
        CHECK(unit_->m_Routed);
        CHECK(unit_->m_Hex.m_Q <= 4);
    }
}

TEST(T18_AiUsesOnlyAllowedFactionView)
{
    Battle battle_(BattleState{});
    if (!StartSynthetic(battle_))
        return;
    AiProfile profile_;
    if (!LoadPresets(profile_))
        return;

    const PlanningContext context_ = MakePlanningContext(battle_, 1);
    CHECK(context_.m_View.FindVisibleEnemy(201) == nullptr);
    CHECK(context_.m_View.FindOwn(101) != nullptr);
    CHECK(context_.MapScenario().m_Units.empty());

    TacticalAi basic_(profile_.m_Basic);
    TacticalAi coordinated_(profile_.m_Coordinated);
    const AiPlan basicPlan_ = basic_.Plan(context_);
    const AiPlan coordinatedPlan_ = coordinated_.Plan(context_);
    CHECK(!OrdersMentionHidden(basicPlan_.m_Orders, context_.m_View));
    CHECK(!OrdersMentionHidden(coordinatedPlan_.m_Orders, context_.m_View));
    CHECK(battle_.ValidateOrders(1, basicPlan_.m_Orders).m_Ok);
    CHECK(battle_.ValidateOrders(1, coordinatedPlan_.m_Orders).m_Ok);

    for (const AiDecision& decision_ : basicPlan_.m_Log) {
        CHECK(decision_.m_Reason.find("201") == std::string::npos);
        CHECK(decision_.m_Reason.find("hidden") == std::string::npos);
    }

    ImmediateController patriot_(1, basic_);
    ImmediateController crown_(2, coordinated_);
    const OrderSet patriotOrders_ = patriot_.Plan(battle_);
    const OrderSet crownOrders_ = crown_.Plan(battle_);
    CHECK(patriotOrders_.m_Side == 1);
    CHECK(crownOrders_.m_Side == 2);
    const FactionView patriotView_ = battle_.GetView(1);
    const FactionView crownView_ = battle_.GetView(2);
    CHECK(!OrdersMentionHidden(patriotOrders_, patriotView_));
    CHECK(!OrdersMentionHidden(crownOrders_, crownView_));
}

TEST(T25_DelegationRejectsHiddenTargetsAndDoesNotDuplicateOverrides)
{
    Battle battle_(BattleState{});
    if (!StartSynthetic(battle_))
        return;
    AiProfile profile_;
    if (!LoadPresets(profile_))
        return;

    OrderSet hiddenFire_ = MakeSideOrders(1, 0, {MakeFire(101, 201)});
    const OrderValidation hidden_ = battle_.ValidateOrders(1, hiddenFire_);
    CHECK(!hidden_.m_Ok);
    CHECK(hidden_.HasCode("hidden_target"));

    TacticalAi ai_(profile_.m_Basic);
    const OrderSet delegated_ = ImmediateController(1, ai_).Plan(battle_);
    CHECK(battle_.ValidateOrders(1, delegated_).m_Ok);
    const FactionView delegatedView_ = battle_.GetView(1);
    CHECK(!OrdersMentionHidden(delegated_, delegatedView_));

    const OrderSet merged_ =
        MergeManualOverrides(delegated_, MakeSideOrders(1, 0, {MakeHold(101), MakeHold(102)}));
    std::set<i32> seen_;
    i32 orders101_ = 0;
    for (const UnitOrder& order_ : merged_.m_Orders) {
        if (order_.m_UnitId == 101)
            orders101_ += 1;
        if (order_.m_UnitId == 102)
            CHECK(order_.m_Kind == OrderKind::Hold);
    }
    CHECK(orders101_ == 1);
    CHECK(battle_.ValidateOrders(1, merged_).m_Ok);

    DelegatedController delegatedController_(1, ai_);
    delegatedController_.SetOverrideOrders(MakeSideOrders(1, 0, {MakeMove(101, Hex{3, 6})}));
    const OrderSet overridden_ = delegatedController_.Plan(battle_);
    i32 moves_ = 0;
    for (const UnitOrder& order_ : overridden_.m_Orders) {
        if (order_.m_UnitId == 101 && order_.m_Kind == OrderKind::Move)
            moves_ += 1;
        if (order_.m_UnitId == 101)
            CHECK(order_.m_Kind == OrderKind::Move);
    }
    CHECK(moves_ == 1);
}

TEST(M4_01_DistinctDestinationsReserveAndStall)
{
    Battle battle_(BattleState{});
    if (!StartSynthetic(battle_))
        return;
    AiProfile profile_;
    const AiLoadResult loaded_ = LoadAiFromFile(DefaultAiPath());
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return;
    profile_ = loaded_.m_Profile;

    TacticalAi coordinated_(profile_.m_Coordinated);
    const AiPlan plan_ = coordinated_.Plan(MakePlanningContext(battle_, 1));
    const FactionView patriotView_ = battle_.GetView(1);
    std::set<std::pair<i32, i32>> dests_;
    i32 moveCount_ = 0;
    bool reserveHeld_ = true;
    for (const UnitOrder& order_ : plan_.m_Orders.m_Orders) {
        if (order_.m_Kind != OrderKind::Move)
            continue;
        moveCount_ += 1;
        dests_.insert({order_.m_Destination.m_Q, order_.m_Destination.m_R});
        const OwnUnitView* own_ = patriotView_.FindOwn(order_.m_UnitId);
        if (own_ != nullptr && own_->m_Brigade == 12)
            reserveHeld_ = false;
    }
    CHECK(moveCount_ >= 2);
    CHECK(static_cast<i32>(dests_.size()) == moveCount_);
    bool sawReserve_ = false;
    for (const BrigadeOrder& order_ : plan_.m_Orders.m_BrigadeOrders) {
        if (order_.m_BrigadeId == 12) {
            CHECK(order_.m_Kind == BrigadeOrderKind::HoldReserve);
            sawReserve_ = true;
        }
    }
    CHECK(sawReserve_);
    CHECK(reserveHeld_);

    Battle stall_(BattleState{});
    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    const ScenarioLoadResult scenario_ =
        LoadScenarioFromFile(DefaultScenarioPath(), rules_.m_Rules);
    CHECK(rules_.m_Ok && scenario_.m_Ok);
    if (!rules_.m_Ok || !scenario_.m_Ok)
        return;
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
        unit_.m_Formation = Formation::Column;
        unit_.m_Strength = 220;
        unit_.m_Morale = 75;
        unit_.m_Cohesion = 80;
        unit_.m_Discipline = 70;
        unit_.m_Experience = 40;
        unit_.m_Ammo = 20;
        unit_.m_Leadership = 60;
        return unit_;
    };
    custom_.m_Units = {make_(101, 1, 11, Hex{5, 5}, 0), make_(102, 1, 11, Hex{6, 5}, 0),
                       make_(201, 2, 21, Hex{20, 5}, 3)};
    custom_.m_ContentHash = ComputeScenarioHash(custom_);
    const BattleLoadResult state_ = CreateInitialBattleState(rules_.m_Rules, custom_);
    CHECK(state_.m_Ok);
    if (!state_.m_Ok)
        return;
    stall_ = Battle(state_.m_State);
    CHECK(stall_.SetDraftOrders(MakeSideOrders(1, 0, {MakeMove(101, Hex{6, 5}), MakeHold(102)}))
              .m_Ok);
    CHECK(stall_.SetDraftOrders(MakeSideOrders(2, 0, {MakeHold(201)})).m_Ok);
    CHECK(stall_.CommitSide(1));
    CHECK(stall_.CommitSide(2));
    stall_.RunUntilPlanningOrEnd();
    const UnitState* stalled_ = stall_.State().FindUnit(101);
    CHECK(stalled_ != nullptr);
    if (stalled_ != nullptr)
        CHECK(stalled_->m_Stalled);
    const FactionView view_ = stall_.GetView(1);
    CHECK(view_.FindOwn(101) != nullptr);
    if (view_.FindOwn(101) != nullptr)
        CHECK(view_.FindOwn(101)->m_Stalled);
}

TEST(M4_02_BrigadeAuthorityOverrideAndUnfinishedOrderChange)
{
    Battle battle_(BattleState{});
    if (!StartSynthetic(battle_))
        return;
    AiProfile profile_;
    const AiLoadResult loaded_ = LoadAiFromFile(DefaultAiPath());
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return;

    ManualController manual_(1, TacticalAi(loaded_.m_Profile.m_Basic));
    OrderSet brigadeOnly_;
    brigadeOnly_.m_Side = 1;
    brigadeOnly_.m_Turn = 0;
    brigadeOnly_.m_Revision = 1;
    BrigadeOrder brigade_;
    brigade_.m_BrigadeId = 11;
    brigade_.m_Kind = BrigadeOrderKind::Advance;
    brigade_.m_Objective = Hex{8, 4};
    brigadeOnly_.m_BrigadeOrders.push_back(brigade_);
    manual_.SetManualOrders(brigadeOnly_);
    const OrderSet planned_ = manual_.Plan(battle_);
    const FactionView brigadeView_ = battle_.GetView(1);
    bool sawNewObjective_ = false;
    for (const UnitOrder& order_ : planned_.m_Orders) {
        const OwnUnitView* own_ = brigadeView_.FindOwn(order_.m_UnitId);
        if (own_ == nullptr || own_->m_Brigade != 11 || order_.m_Kind != OrderKind::Move)
            continue;
        if (order_.m_Destination.m_R <= 6)
            sawNewObjective_ = true;
    }
    CHECK(sawNewObjective_);

    OrderSet mixed_ = brigadeOnly_;
    mixed_.m_Orders.push_back(MakeMove(101, Hex{3, 6}));
    manual_.SetManualOrders(mixed_);
    const OrderSet overridden_ = manual_.Plan(battle_);
    i32 move101_ = 0;
    for (const UnitOrder& order_ : overridden_.m_Orders) {
        if (order_.m_UnitId == 101) {
            CHECK(order_.m_Kind == OrderKind::Move);
            CHECK((order_.m_Destination == Hex{3, 6}));
            move101_ += 1;
        }
    }
    CHECK(move101_ == 1);

    Battle moving_(BattleState{});
    if (!StartSynthetic(moving_))
        return;
    CHECK(moving_.SetDraftOrders(MakeSideOrders(1, 0, {MakeMove(101, Hex{12, 6})})).m_Ok);
    CHECK(moving_.SetDraftOrders(MakeSideOrders(2, 0, {MakeHold(201)})).m_Ok);
    CHECK(moving_.CommitSide(1));
    CHECK(moving_.CommitSide(2));
    moving_.RunUntilPlanningOrEnd();
    const UnitState* before_ = moving_.State().FindUnit(101);
    CHECK(before_ != nullptr);
    if (before_ == nullptr)
        return;
    CHECK((before_->m_Hex != Hex{12, 6}));
    CHECK(moving_.SetDraftOrders(MakeSideOrders(1, 1, {MakeMove(101, Hex{4, 10})})).m_Ok);
    CHECK(moving_.SetDraftOrders(MakeSideOrders(2, 1, {MakeHold(201)})).m_Ok);
    CHECK(moving_.CommitSide(1));
    CHECK(moving_.CommitSide(2));
    const UnitState* afterCommit_ = moving_.State().FindUnit(101);
    CHECK(afterCommit_ != nullptr);
    if (afterCommit_ != nullptr) {
        CHECK(!afterCommit_->m_Orders.empty());
        if (!afterCommit_->m_Orders.empty()) {
            CHECK(afterCommit_->m_Orders.front().m_Kind == OrderKind::Move);
            CHECK((afterCommit_->m_Orders.front().m_Destination == Hex{4, 10}));
        }
        if (!afterCommit_->m_Path.empty())
            CHECK((afterCommit_->m_Path.back() != Hex{12, 6}));
    }
}

TEST(M4_06_BrigadeWithdrawReserveAndOverridePriority)
{
    AiProfile profile_;
    if (!LoadPresets(profile_))
        return;
    TacticalAi coordinated_(profile_.m_Coordinated);

    Battle adjacent_(BattleState{});
    if (!StartCustom(adjacent_,
                     {MakeUnit(101, 1, 11, Hex{5, 5}, 0), MakeUnit(201, 2, 21, Hex{6, 5}, 3)}))
        return;
    const FactionView adjacentView_ = adjacent_.GetView(1);
    CHECK(adjacentView_.FindVisibleEnemy(201) != nullptr);
    const AiPlan chargePlan_ = coordinated_.Plan(MakePlanningContext(adjacent_, 1));
    CHECK(HasKind(chargePlan_.m_Orders, 101, OrderKind::Charge));

    ManualController withdraw_(1, coordinated_);
    OrderSet withdrawOrders_;
    withdrawOrders_.m_Side = 1;
    withdrawOrders_.m_Turn = 0;
    withdrawOrders_.m_Revision = 1;
    withdrawOrders_.m_BrigadeOrders.push_back(
        MakeBrigade(11, BrigadeOrderKind::Withdraw, Hex{0, 5}));
    withdraw_.SetManualOrders(withdrawOrders_);
    const OrderSet withdrawn_ = withdraw_.Plan(adjacent_);
    CHECK(HasKind(withdrawn_, 101, OrderKind::Withdraw));
    CHECK(!HasKind(withdrawn_, 101, OrderKind::Move));
    CHECK(!HasKind(withdrawn_, 101, OrderKind::Charge));
    CHECK(!HasKind(withdrawn_, 101, OrderKind::Fire));
    CHECK(adjacent_.ValidateOrders(1, withdrawn_).m_Ok);

    OrderSet overrideWithdraw_ = withdrawOrders_;
    overrideWithdraw_.m_Orders.push_back(MakeHold(101));
    withdraw_.SetManualOrders(overrideWithdraw_);
    const OrderSet overridden_ = withdraw_.Plan(adjacent_);
    CHECK(HasKind(overridden_, 101, OrderKind::Hold));
    CHECK(!HasKind(overridden_, 101, OrderKind::Withdraw));
    CHECK(CountUnitOrders(overridden_, 101) == 1);
    CHECK(adjacent_.ValidateOrders(1, overridden_).m_Ok);

    ManualController reserve_(1, coordinated_);
    OrderSet reserveOrders_;
    reserveOrders_.m_Side = 1;
    reserveOrders_.m_Turn = 0;
    reserveOrders_.m_Revision = 1;
    reserveOrders_.m_BrigadeOrders.push_back(
        MakeBrigade(11, BrigadeOrderKind::HoldReserve, Hex{5, 5}));
    reserve_.SetManualOrders(reserveOrders_);
    const OrderSet reserved_ = reserve_.Plan(adjacent_);
    CHECK(!HasKind(reserved_, 101, OrderKind::Charge));
    CHECK(HasKind(reserved_, 101, OrderKind::Fire) || HasKind(reserved_, 101, OrderKind::Face) ||
          HasKind(reserved_, 101, OrderKind::Form));
    CHECK(adjacent_.ValidateOrders(1, reserved_).m_Ok);

    OrderSet overrideReserve_ = reserveOrders_;
    overrideReserve_.m_Orders.push_back(MakeCharge(101, 201));
    reserve_.SetManualOrders(overrideReserve_);
    const OrderSet charged_ = reserve_.Plan(adjacent_);
    CHECK(HasKind(charged_, 101, OrderKind::Charge));
    CHECK(!HasKind(charged_, 101, OrderKind::Fire));
    CHECK(adjacent_.ValidateOrders(1, charged_).m_Ok);

    Battle ranged_(BattleState{});
    if (!StartCustom(ranged_,
                     {MakeUnit(101, 1, 11, Hex{5, 5}, 0), MakeUnit(201, 2, 21, Hex{8, 5}, 3)}))
        return;
    const FactionView rangedView_ = ranged_.GetView(1);
    CHECK(rangedView_.FindVisibleEnemy(201) != nullptr);
    reserve_.SetManualOrders(reserveOrders_);
    const OrderSet rangedReserve_ = reserve_.Plan(ranged_);
    CHECK(!HasKind(rangedReserve_, 101, OrderKind::Charge));
    CHECK(HasKind(rangedReserve_, 101, OrderKind::Fire));
    CHECK(ranged_.ValidateOrders(1, rangedReserve_).m_Ok);

    Battle routed_(BattleState{});
    UnitDef broken_ = MakeUnit(101, 1, 11, Hex{4, 5}, 0);
    broken_.m_Morale = 10;
    broken_.m_Cohesion = 10;
    broken_.m_Hex = Hex{10, 5};
    if (!StartCustom(routed_, {broken_, MakeUnit(102, 1, 11, Hex{12, 5}, 0),
                               MakeUnit(201, 2, 21, Hex{20, 5}, 3)}))
        return;
    CHECK(routed_.SetDraftOrders(MakeSideOrders(1, 0, {MakeHold(101), MakeHold(102)})).m_Ok);
    CHECK(routed_.SetDraftOrders(MakeSideOrders(2, 0, {MakeHold(201)})).m_Ok);
    CHECK(routed_.CommitSide(1));
    CHECK(routed_.CommitSide(2));
    const std::vector<BattleEvent> routedTick_ = routed_.StepTick();
    CHECK(!routedTick_.empty());
    const UnitState* routedUnit_ = routed_.State().FindUnit(101);
    CHECK(routedUnit_ != nullptr);
    if (routedUnit_ == nullptr)
        return;
    CHECK(routedUnit_->m_Routed);
    routed_.RunUntilPlanningOrEnd();
    const FactionView routedView_ = routed_.GetView(1);
    const OwnUnitView* ownRouted_ = routedView_.FindOwn(101);
    CHECK(ownRouted_ != nullptr);
    if (ownRouted_ != nullptr)
        CHECK(ownRouted_->m_Routed);

    ManualController routedManual_(1, coordinated_);
    OrderSet routedOrders_;
    routedOrders_.m_Side = 1;
    routedOrders_.m_Turn = routed_.GetTurn();
    routedOrders_.m_Revision = 1;
    routedOrders_.m_BrigadeOrders.push_back(MakeBrigade(11, BrigadeOrderKind::Withdraw, Hex{0, 5}));
    routedOrders_.m_Orders.push_back(MakeMove(101, Hex{6, 5}));
    routedManual_.SetManualOrders(routedOrders_);
    const OrderSet routedPlan_ = routedManual_.Plan(routed_);
    CHECK(!HasKind(routedPlan_, 101, OrderKind::Charge));
    CHECK(!HasKind(routedPlan_, 101, OrderKind::Fire));
    const Hex beforeRetreat_ = routed_.State().FindUnit(101)->m_Hex;
    CHECK(routed_.SetDraftOrders(routedPlan_).m_Ok);
    CHECK(routed_.SetDraftOrders(MakeSideOrders(2, routed_.GetTurn(), {MakeHold(201)})).m_Ok);
    CHECK(routed_.CommitSide(1));
    CHECK(routed_.CommitSide(2));
    const std::vector<BattleEvent> retreatTick_ = routed_.StepTick();
    CHECK(!retreatTick_.empty());
    const UnitState* afterRetreat_ = routed_.State().FindUnit(101);
    CHECK(afterRetreat_ != nullptr);
    if (afterRetreat_ != nullptr) {
        CHECK(afterRetreat_->m_Routed);
        CHECK(afterRetreat_->m_Hex.m_Q <= beforeRetreat_.m_Q);
    }
}

TEST(M4_06_DeployedArtilleryLimbersThenWithdraws)
{
    AiProfile profile_;
    if (!LoadPresets(profile_))
        return;

    Battle guns_(BattleState{});
    if (!StartCustom(guns_,
                     {MakeArtillery(105, 1, 12, Hex{8, 5}, 0, Formation::Deployed),
                      MakeUnit(101, 1, 11, Hex{10, 5}, 0), MakeUnit(201, 2, 21, Hex{20, 5}, 3)}))
        return;
    const UnitState* start_ = guns_.State().FindUnit(105);
    CHECK(start_ != nullptr);
    if (start_ == nullptr)
        return;
    CHECK(start_->m_Formation == Formation::Deployed);
    CHECK((start_->m_Hex == Hex{8, 5}));

    ManualController withdraw_(1, TacticalAi(profile_.m_Basic));
    OrderSet brigadeWithdraw_;
    brigadeWithdraw_.m_Side = 1;
    brigadeWithdraw_.m_Turn = 0;
    brigadeWithdraw_.m_Revision = 1;
    brigadeWithdraw_.m_BrigadeOrders.push_back(
        MakeBrigade(12, BrigadeOrderKind::Withdraw, Hex{0, 5}));
    withdraw_.SetManualOrders(brigadeWithdraw_);
    const OrderSet planned_ = withdraw_.Plan(guns_);
    CHECK(guns_.ValidateOrders(1, planned_).m_Ok);
    CHECK(CountUnitOrders(planned_, 105) <= guns_.State().GetRules().m_MaxActionsPerUnit);

    i32 formIndex_ = -1;
    i32 withdrawIndex_ = -1;
    i32 orderIndex_ = 0;
    for (const UnitOrder& order_ : planned_.m_Orders) {
        if (order_.m_UnitId != 105) {
            orderIndex_ += 1;
            continue;
        }
        if (order_.m_Kind == OrderKind::Form && order_.m_Formation == Formation::Limbered &&
            formIndex_ < 0)
            formIndex_ = orderIndex_;
        if (order_.m_Kind == OrderKind::Withdraw && withdrawIndex_ < 0)
            withdrawIndex_ = orderIndex_;
        CHECK(order_.m_Kind != OrderKind::Fire);
        CHECK(order_.m_Kind != OrderKind::Charge);
        orderIndex_ += 1;
    }
    CHECK(formIndex_ >= 0);
    CHECK(withdrawIndex_ > formIndex_);

    CHECK(guns_.SetDraftOrders(planned_).m_Ok);
    CHECK(guns_.SetDraftOrders(MakeSideOrders(2, 0, {MakeHold(201)})).m_Ok);
    CHECK(guns_.CommitSide(1));
    CHECK(guns_.CommitSide(2));

    bool sawCannotMove_ = false;
    bool limbered_ = false;
    bool withdrewAfterLimber_ = false;
    Hex hexAfterLimber_ = Hex{8, 5};
    for (i32 tick_ = 0; tick_ < guns_.State().GetRules().m_TicksPerTurn; ++tick_) {
        const std::vector<BattleEvent> events_ = guns_.StepTick();
        for (const BattleEvent& event_ : events_) {
            if (event_.m_UnitId == 105 && event_.m_Kind == EventKind::OrderRejected &&
                event_.m_Code == "cannot_move")
                sawCannotMove_ = true;
        }
        const UnitState* gun_ = guns_.State().FindUnit(105);
        CHECK(gun_ != nullptr);
        if (gun_ == nullptr)
            return;
        if (!limbered_ && gun_->m_Formation == Formation::Limbered) {
            limbered_ = true;
            hexAfterLimber_ = gun_->m_Hex;
            CHECK((hexAfterLimber_ == Hex{8, 5}));
        }
        if (limbered_ && gun_->m_Hex != hexAfterLimber_)
            withdrewAfterLimber_ = true;
    }
    CHECK(!sawCannotMove_);
    CHECK(limbered_);
    CHECK(withdrewAfterLimber_);
    const UnitState* after_ = guns_.State().FindUnit(105);
    CHECK(after_ != nullptr);
    if (after_ != nullptr) {
        CHECK(after_->m_Formation == Formation::Limbered);
        CHECK(after_->m_Hex.m_Q < 8);
        CHECK(!after_->m_Withdrawn);
    }
}
