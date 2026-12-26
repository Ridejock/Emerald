#include "Test.h"

#include "NationUnborn/Battle.h"
#include "NationUnborn/BattleState.h"
#include "NationUnborn/Events.h"

using namespace NationUnborn;

namespace {

bool StartSynthetic(Battle& battle)
{
    const BattleLoadResult loaded_ = LoadSyntheticBattlefield();
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return false;
    battle = Battle(loaded_.m_State);
    return true;
}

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

} // namespace

TEST(T05_PlanningDraftsDoNotMutateAndRejectIllegalOrders)
{
    Battle battle_(BattleState{});
    if (!StartSynthetic(battle_))
        return;

    const UnitState* before_ = battle_.State().FindUnit(101);
    CHECK(before_ != nullptr);
    if (before_ == nullptr)
        return;
    const Hex start_ = before_->m_Hex;
    const i32 facing_ = before_->m_Facing;
    const i32 strength_ = before_->m_Strength;

    OrderSet patriot_ = MakeSideOrders(1, 0, {MakeMove(101, Hex{3, 6})});
    const OrderValidation draft_ = battle_.SetDraftOrders(patriot_);
    CHECK(draft_.m_Ok);

    const UnitState* afterDraft_ = battle_.State().FindUnit(101);
    CHECK(afterDraft_ != nullptr);
    if (afterDraft_ != nullptr) {
        CHECK(afterDraft_->m_Hex == start_);
        CHECK(afterDraft_->m_Facing == facing_);
        CHECK(afterDraft_->m_Strength == strength_);
    }
    CHECK(battle_.GetPhase() == BattlePhase::Planning);
    CHECK(battle_.GetTick() == 0);

    OrderSet foreign_ = MakeSideOrders(1, 0, {MakeHold(201)});
    const OrderValidation foreignCheck_ = battle_.ValidateOrders(1, foreign_);
    CHECK(!foreignCheck_.m_Ok);
    CHECK(foreignCheck_.HasCode("foreign_unit"));
    const OrderValidation foreignDraft_ = battle_.SetDraftOrders(foreign_);
    CHECK(!foreignDraft_.m_Ok);
    CHECK(battle_.GetDraftOrders(1) != nullptr);
    if (battle_.GetDraftOrders(1) != nullptr)
        CHECK(battle_.GetDraftOrders(1)->m_Orders.front().m_UnitId == 101);

    OrderSet unknown_ = MakeSideOrders(1, 0, {MakeHold(999)});
    const OrderValidation unknownCheck_ = battle_.ValidateOrders(1, unknown_);
    CHECK(!unknownCheck_.m_Ok);
    CHECK(unknownCheck_.HasCode("unknown_unit"));

    UnitOrder badFace_ = MakeHold(101);
    badFace_.m_Kind = OrderKind::Face;
    badFace_.m_Facing = 9;
    const OrderValidation faceCheck_ = battle_.ValidateOrders(1, MakeSideOrders(1, 0, {badFace_}));
    CHECK(!faceCheck_.m_Ok);
    CHECK(faceCheck_.HasCode("invalid_facing"));

    UnitOrder badForm_;
    badForm_.m_UnitId = 101;
    badForm_.m_Kind = OrderKind::Form;
    badForm_.m_Formation = Formation::Deployed;
    const OrderValidation formCheck_ = battle_.ValidateOrders(1, MakeSideOrders(1, 0, {badForm_}));
    CHECK(!formCheck_.m_Ok);
    CHECK(formCheck_.HasCode("invalid_formation"));

    std::vector<UnitOrder> tooMany_;
    tooMany_.push_back(MakeHold(101));
    tooMany_.push_back(MakeHold(101));
    tooMany_.push_back(MakeHold(101));
    tooMany_.push_back(MakeHold(101));
    const OrderValidation manyCheck_ = battle_.ValidateOrders(1, MakeSideOrders(1, 0, tooMany_));
    CHECK(!manyCheck_.m_Ok);
    CHECK(manyCheck_.HasCode("too_many_actions"));

    const UnitState* still_ = battle_.State().FindUnit(101);
    CHECK(still_ != nullptr);
    if (still_ != nullptr)
        CHECK(still_->m_Hex == start_);
}

TEST(T06_ResolutionWaitsForBothCommitsAndRunsThirtyTicks)
{
    Battle battle_(BattleState{});
    if (!StartSynthetic(battle_))
        return;

    CHECK(battle_.GetPhase() == BattlePhase::Planning);
    CHECK(battle_.StepTick().empty());
    CHECK(battle_.SetDraftOrders(MakeSideOrders(1, 0, {MakeHold(101)})).m_Ok);
    CHECK(battle_.SetDraftOrders(MakeSideOrders(2, 0, {MakeHold(201)})).m_Ok);

    CHECK(battle_.CommitSide(1));
    CHECK(battle_.State().SideCommitted(1));
    CHECK(!battle_.BothCommitted());
    CHECK(battle_.GetPhase() == BattlePhase::Planning);
    CHECK(battle_.StepTick().empty());
    CHECK(battle_.GetTick() == 0);
    CHECK(battle_.GetTurn() == 0);

    const UnitState* held_ = battle_.State().FindUnit(101);
    CHECK(held_ != nullptr);
    const Hex start_ = held_ != nullptr ? held_->m_Hex : Hex{};

    CHECK(battle_.CommitSide(2));
    CHECK(battle_.BothCommitted());
    CHECK(battle_.GetPhase() == BattlePhase::Resolving);

    for (i32 i_ = 0; i_ < 29; ++i_) {
        const std::vector<BattleEvent> events_ = battle_.StepTick();
        CHECK(!events_.empty());
        CHECK(battle_.GetPhase() == BattlePhase::Resolving);
        CHECK(battle_.GetTick() == i_ + 1);
        CHECK(battle_.GetTurn() == 0);
    }
    CHECK(battle_.GetPhase() == BattlePhase::Resolving);
    const std::vector<BattleEvent> lastTick_ = battle_.StepTick();
    (void)lastTick_;
    CHECK(battle_.GetPhase() == BattlePhase::Planning);
    CHECK(battle_.GetTurn() == 1);
    CHECK(battle_.GetTick() == 0);
    CHECK(!battle_.State().SideCommitted(1));
    CHECK(!battle_.State().SideCommitted(2));

    const UnitState* after_ = battle_.State().FindUnit(101);
    CHECK(after_ != nullptr);
    if (after_ != nullptr)
        CHECK(after_->m_Hex == start_);

    Battle again_(BattleState{});
    if (!StartSynthetic(again_))
        return;
    CHECK(again_.SetDraftOrders(MakeSideOrders(1, 0, {MakeHold(101)})).m_Ok);
    CHECK(again_.SetDraftOrders(MakeSideOrders(2, 0, {MakeHold(201)})).m_Ok);
    CHECK(again_.CommitSide(1));
    CHECK(again_.CommitSide(2));
    again_.RunUntilPlanningOrEnd();
    CHECK(again_.GetPhase() == BattlePhase::Planning);
    CHECK(again_.GetTurn() == 1);

    Battle copy_(BattleState{});
    if (!StartSynthetic(copy_))
        return;
    CHECK(copy_.SetDraftOrders(MakeSideOrders(1, 0, {MakeHold(101)})).m_Ok);
    CHECK(copy_.SetDraftOrders(MakeSideOrders(2, 0, {MakeHold(201)})).m_Ok);
    CHECK(copy_.CommitSide(1));
    CHECK(copy_.CommitSide(2));
    copy_.RunUntilPlanningOrEnd();
    CHECK(copy_.CanonicalHash() == again_.CanonicalHash());
}
