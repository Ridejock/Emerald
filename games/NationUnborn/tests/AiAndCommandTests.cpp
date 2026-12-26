#include "Test.h"

#include "NationUnborn/AiProfile.h"
#include "NationUnborn/Battle.h"
#include "NationUnborn/BattleRunner.h"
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
    CHECK(!OrdersMentionHidden(patriotOrders_, battle_.GetView(1)));
    CHECK(!OrdersMentionHidden(crownOrders_, battle_.GetView(2)));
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
    CHECK(!OrdersMentionHidden(delegated_, battle_.GetView(1)));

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
