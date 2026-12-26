#include "Test.h"

#include "NationUnborn/Battle.h"
#include "NationUnborn/BattleState.h"
#include "NationUnborn/Events.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Movement.h"
#include "NationUnborn/Pathfinding.h"

#include <set>
#include <utility>

using namespace NationUnborn;

namespace {

UnitDef MakeUnit(i32 id, i32 side, i32 brigade, UnitType type, Hex hex, i32 facing,
                 Formation formation, i32 fatigue)
{
    UnitDef unit_;
    unit_.m_Id = id;
    unit_.m_Side = side;
    unit_.m_Brigade = brigade;
    unit_.m_Type = type;
    unit_.m_Hex = hex;
    unit_.m_Facing = facing;
    unit_.m_Formation = formation;
    unit_.m_Strength = type == UnitType::Artillery ? 40 : 220;
    unit_.m_Morale = 75;
    unit_.m_Cohesion = 80;
    unit_.m_Fatigue = fatigue;
    unit_.m_Experience = 40;
    unit_.m_Discipline = 70;
    unit_.m_Ammo = 20;
    unit_.m_Leadership = 60;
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

UnitOrder MakeMovePath(i32 unitId, Hex dest, const std::vector<Hex>& path)
{
    UnitOrder order_ = MakeMove(unitId, dest);
    order_.m_Path = path;
    return order_;
}

UnitOrder MakeFace(i32 unitId, i32 facing)
{
    UnitOrder order_;
    order_.m_UnitId = unitId;
    order_.m_Kind = OrderKind::Face;
    order_.m_Facing = facing;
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

UnitOrder MakeFire(i32 unitId, i32 targetId)
{
    UnitOrder order_;
    order_.m_UnitId = unitId;
    order_.m_Kind = OrderKind::Fire;
    order_.m_TargetId = targetId;
    return order_;
}

OrderSet MakeSideOrders(i32 side, const std::vector<UnitOrder>& orders)
{
    OrderSet set_;
    set_.m_Side = side;
    set_.m_Turn = 0;
    set_.m_Revision = 1;
    set_.m_Orders = orders;
    return set_;
}

bool CommitBoth(Battle& battle, const OrderSet& a, const OrderSet& b)
{
    CHECK(battle.SetDraftOrders(a).m_Ok);
    CHECK(battle.SetDraftOrders(b).m_Ok);
    CHECK(battle.CommitSide(a.m_Side));
    CHECK(battle.CommitSide(b.m_Side));
    return battle.GetPhase() == BattlePhase::Resolving;
}

void StepN(Battle& battle, i32 ticks)
{
    for (i32 i_ = 0; i_ < ticks; ++i_) {
        const std::vector<BattleEvent> ignored_ = battle.StepTick();
        (void)ignored_;
    }
}

bool UniqueOccupancy(const BattleState& state)
{
    std::set<std::pair<i32, i32>> seen_;
    for (const UnitState& unit_ : state.GetUnits()) {
        if (unit_.m_Withdrawn || unit_.m_Destroyed)
            continue;
        const std::pair<i32, i32> key_{unit_.m_Hex.m_Q, unit_.m_Hex.m_R};
        if (!seen_.insert(key_).second)
            return false;
    }
    return true;
}

} // namespace

TEST(T07_MoveDurationMatchesFormationTerrainAndFatigue)
{
    Battle line_(BattleState{});
    if (!StartCustom(line_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(MoveDurationTicks(line_.State().GetRules(), Formation::Line, Terrain::Open, 0) == 4);
    CHECK(MoveDurationTicks(line_.State().GetRules(), Formation::Column, Terrain::Open, 0) == 2);
    CHECK(MoveDurationTicks(line_.State().GetRules(), Formation::Line, Terrain::Woods, 0) == 8);
    CHECK(MoveDurationTicks(line_.State().GetRules(), Formation::Line, Terrain::Open, 50) == 6);
    CHECK(CommitBoth(line_, MakeSideOrders(1, {MakeMove(101, Hex{6, 5})}),
                     MakeSideOrders(2, {MakeHold(201)})));
    StepN(line_, 3);
    const UnitState* moving_ = line_.State().FindUnit(101);
    CHECK(moving_ != nullptr);
    if (moving_ != nullptr)
        CHECK((moving_->m_Hex == Hex{5, 5}));
    const std::vector<BattleEvent> lineTick_ = line_.StepTick();
    (void)lineTick_;
    moving_ = line_.State().FindUnit(101);
    CHECK(moving_ != nullptr);
    if (moving_ != nullptr)
        CHECK((moving_->m_Hex == Hex{6, 5}));

    Battle column_(BattleState{});
    if (!StartCustom(column_,
                     {MakeUnit(102, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Column, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(CommitBoth(column_, MakeSideOrders(1, {MakeMove(102, Hex{6, 5})}),
                     MakeSideOrders(2, {MakeHold(201)})));
    StepN(column_, 1);
    const UnitState* col_ = column_.State().FindUnit(102);
    CHECK(col_ != nullptr);
    if (col_ != nullptr)
        CHECK((col_->m_Hex == Hex{5, 5}));
    const std::vector<BattleEvent> columnTick_ = column_.StepTick();
    (void)columnTick_;
    col_ = column_.State().FindUnit(102);
    CHECK(col_ != nullptr);
    if (col_ != nullptr)
        CHECK((col_->m_Hex == Hex{6, 5}));

    Battle tired_(BattleState{});
    if (!StartCustom(tired_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 50),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(CommitBoth(tired_, MakeSideOrders(1, {MakeMove(101, Hex{6, 5})}),
                     MakeSideOrders(2, {MakeHold(201)})));
    StepN(tired_, 5);
    const UnitState* slow_ = tired_.State().FindUnit(101);
    CHECK(slow_ != nullptr);
    if (slow_ != nullptr)
        CHECK((slow_->m_Hex == Hex{5, 5}));
    const std::vector<BattleEvent> tiredTick_ = tired_.StepTick();
    (void)tiredTick_;
    slow_ = tired_.State().FindUnit(101);
    CHECK(slow_ != nullptr);
    if (slow_ != nullptr)
        CHECK((slow_->m_Hex == Hex{6, 5}));

    Battle woods_(BattleState{});
    if (!StartCustom(woods_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{9, 4}, 0, Formation::Line, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(woods_.State().GetScenario().TerrainAt(Hex{10, 4}) == Terrain::Woods);
    CHECK(CommitBoth(woods_, MakeSideOrders(1, {MakeMove(101, Hex{10, 4})}),
                     MakeSideOrders(2, {MakeHold(201)})));
    StepN(woods_, 7);
    const UnitState* woodUnit_ = woods_.State().FindUnit(101);
    CHECK(woodUnit_ != nullptr);
    if (woodUnit_ != nullptr)
        CHECK((woodUnit_->m_Hex == Hex{9, 4}));
    const std::vector<BattleEvent> woodsTick_ = woods_.StepTick();
    (void)woodsTick_;
    woodUnit_ = woods_.State().FindUnit(101);
    CHECK(woodUnit_ != nullptr);
    if (woodUnit_ != nullptr)
        CHECK((woodUnit_->m_Hex == Hex{10, 4}));

    Battle jump_(BattleState{});
    if (!StartCustom(jump_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 0)}))
        return;
    const OrderValidation badPath_ = jump_.ValidateOrders(
        1, MakeSideOrders(1, {MakeMovePath(101, Hex{7, 5}, {Hex{5, 5}, Hex{7, 5}})}));
    CHECK(!badPath_.m_Ok);
    CHECK(badPath_.HasCode("invalid_path"));
    CHECK(jump_.State().FindUnit(101) != nullptr);
    if (jump_.State().FindUnit(101) != nullptr)
        CHECK((jump_.State().FindUnit(101)->m_Hex == Hex{5, 5}));
}

TEST(T08_MovementConflictsWaitAndNeverDoubleOccupy)
{
    Battle oppose_(BattleState{});
    if (!StartCustom(
            oppose_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Column, 0),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{7, 5}, 3, Formation::Column, 0)}))
        return;
    CHECK(CommitBoth(oppose_, MakeSideOrders(1, {MakeMove(101, Hex{6, 5})}),
                     MakeSideOrders(2, {MakeMove(201, Hex{6, 5})})));
    StepN(oppose_, 2);
    const UnitState* a_ = oppose_.State().FindUnit(101);
    const UnitState* b_ = oppose_.State().FindUnit(201);
    CHECK(a_ != nullptr && b_ != nullptr);
    if (a_ != nullptr)
        CHECK((a_->m_Hex == Hex{5, 5}));
    if (b_ != nullptr)
        CHECK((b_->m_Hex == Hex{7, 5}));
    CHECK(UniqueOccupancy(oppose_.State()));
    bool sawConflict_ = false;
    for (const BattleEvent& event_ : oppose_.State().GetEvents()) {
        if (event_.m_Kind == EventKind::Conflict)
            sawConflict_ = true;
    }
    CHECK(sawConflict_);

    Battle friends_(BattleState{});
    if (!StartCustom(friends_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Column, 0),
                      MakeUnit(102, 1, 11, UnitType::Infantry, Hex{5, 6}, 1, Formation::Column, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(CommitBoth(friends_,
                     MakeSideOrders(1, {MakeMove(101, Hex{6, 5}), MakeMove(102, Hex{6, 5})}),
                     MakeSideOrders(2, {MakeHold(201)})));
    StepN(friends_, 2);
    const UnitState* f1_ = friends_.State().FindUnit(101);
    const UnitState* f2_ = friends_.State().FindUnit(102);
    CHECK(f1_ != nullptr && f2_ != nullptr);
    if (f1_ != nullptr)
        CHECK((f1_->m_Hex == Hex{5, 5}));
    if (f2_ != nullptr)
        CHECK((f2_->m_Hex == Hex{5, 6}));
    CHECK(UniqueOccupancy(friends_.State()));

    Battle swap_(BattleState{});
    if (!StartCustom(
            swap_, {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Column, 0),
                    MakeUnit(201, 2, 21, UnitType::Infantry, Hex{6, 5}, 3, Formation::Column, 0)}))
        return;
    CHECK(CommitBoth(swap_, MakeSideOrders(1, {MakeMove(101, Hex{6, 5})}),
                     MakeSideOrders(2, {MakeMove(201, Hex{5, 5})})));
    StepN(swap_, 2);
    const UnitState* s1_ = swap_.State().FindUnit(101);
    const UnitState* s2_ = swap_.State().FindUnit(201);
    CHECK(s1_ != nullptr && s2_ != nullptr);
    if (s1_ != nullptr)
        CHECK((s1_->m_Hex == Hex{5, 5}));
    if (s2_ != nullptr)
        CHECK((s2_->m_Hex == Hex{6, 5}));
    CHECK(UniqueOccupancy(swap_.State()));

    Battle occupied_(BattleState{});
    if (!StartCustom(occupied_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Column, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{6, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(CommitBoth(occupied_, MakeSideOrders(1, {MakeMove(101, Hex{6, 5})}),
                     MakeSideOrders(2, {MakeHold(201)})));
    StepN(occupied_, 2);
    const UnitState* blocked_ = occupied_.State().FindUnit(101);
    CHECK(blocked_ != nullptr);
    if (blocked_ != nullptr) {
        CHECK((blocked_->m_Hex == Hex{5, 5}));
        CHECK(blocked_->m_ConsecutiveBlocks >= 1);
    }
    StepN(occupied_, 2);
    blocked_ = occupied_.State().FindUnit(101);
    CHECK(blocked_ != nullptr);
    if (blocked_ != nullptr)
        CHECK(blocked_->m_Stalled);
    CHECK(UniqueOccupancy(occupied_.State()));
}

TEST(T09_FormationFacingConsumeTicksAndBlockIncompatibleActions)
{
    Battle face_(BattleState{});
    if (!StartCustom(face_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(RotateDurationTicks(face_.State().GetRules(), Formation::Line, 0, 3) == 3);
    CHECK(CommitBoth(face_, MakeSideOrders(1, {MakeFace(101, 3)}),
                     MakeSideOrders(2, {MakeHold(201)})));
    StepN(face_, 2);
    const UnitState* turning_ = face_.State().FindUnit(101);
    CHECK(turning_ != nullptr);
    if (turning_ != nullptr)
        CHECK(turning_->m_Facing == 0);
    const std::vector<BattleEvent> faceTick_ = face_.StepTick();
    (void)faceTick_;
    turning_ = face_.State().FindUnit(101);
    CHECK(turning_ != nullptr);
    if (turning_ != nullptr)
        CHECK(turning_->m_Facing == 3);

    Battle form_(BattleState{});
    if (!StartCustom(form_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(ReformDurationTicks(form_.State().GetRules(), Formation::Line) == 6);
    CHECK(CommitBoth(
        form_, MakeSideOrders(1, {MakeForm(101, Formation::Column), MakeMove(101, Hex{6, 5})}),
        MakeSideOrders(2, {MakeHold(201)})));
    StepN(form_, 5);
    const UnitState* reforming_ = form_.State().FindUnit(101);
    CHECK(reforming_ != nullptr);
    if (reforming_ != nullptr) {
        CHECK(reforming_->m_Formation == Formation::Line);
        CHECK((reforming_->m_Hex == Hex{5, 5}));
        CHECK(reforming_->m_Action == ActionKind::Form);
    }
    const std::vector<BattleEvent> formTick_ = form_.StepTick();
    (void)formTick_;
    reforming_ = form_.State().FindUnit(101);
    CHECK(reforming_ != nullptr);
    if (reforming_ != nullptr) {
        CHECK(reforming_->m_Formation == Formation::Column);
        CHECK((reforming_->m_Hex == Hex{5, 5}));
    }
    StepN(form_, 2);
    reforming_ = form_.State().FindUnit(101);
    CHECK(reforming_ != nullptr);
    if (reforming_ != nullptr)
        CHECK((reforming_->m_Hex == Hex{6, 5}));

    Battle guns_(BattleState{});
    if (!StartCustom(
            guns_, {MakeUnit(105, 1, 12, UnitType::Artillery, Hex{5, 5}, 0, Formation::Limbered, 0),
                    MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(ReformDurationTicks(guns_.State().GetRules(), Formation::Limbered) == 8);
    const OrderValidation fireWhileHidden_ =
        guns_.ValidateOrders(1, MakeSideOrders(1, {MakeFire(105, 201)}));
    CHECK(!fireWhileHidden_.m_Ok);
    CHECK(fireWhileHidden_.HasCode("hidden_target"));

    Battle deploy_(BattleState{});
    if (!StartCustom(
            deploy_,
            {MakeUnit(105, 1, 12, UnitType::Artillery, Hex{5, 5}, 0, Formation::Deployed, 0),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 0)}))
        return;
    const OrderValidation deployedMove_ =
        deploy_.ValidateOrders(1, MakeSideOrders(1, {MakeMove(105, Hex{6, 5})}));
    CHECK(!deployedMove_.m_Ok);
    CHECK(deployedMove_.HasCode("cannot_move"));

    Battle fireMove_(BattleState{});
    if (!StartCustom(fireMove_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(Distance(Hex{5, 5}, Hex{8, 5}) == 3);
    const FactionView fireMoveView_ = fireMove_.GetView(1);
    CHECK(fireMoveView_.FindVisibleEnemy(201) != nullptr);
    CHECK(CommitBoth(fireMove_, MakeSideOrders(1, {MakeMove(101, Hex{6, 5}), MakeFire(101, 201)}),
                     MakeSideOrders(2, {MakeHold(201)})));
    const std::vector<BattleEvent> fireTick_ = fireMove_.StepTick();
    (void)fireTick_;
    const UnitState* busy_ = fireMove_.State().FindUnit(101);
    CHECK(busy_ != nullptr);
    if (busy_ != nullptr) {
        CHECK(busy_->m_Action == ActionKind::Move || busy_->m_Action == ActionKind::Rotate);
        CHECK(busy_->m_Action != ActionKind::Fire);
        CHECK(busy_->m_Ammo == 20);
    }
    const UnitState* target_ = fireMove_.State().FindUnit(201);
    CHECK(target_ != nullptr);
    if (target_ != nullptr)
        CHECK(target_->m_Strength == 220);
}

TEST(T18_FogViewOmitsHiddenEnemiesAndDoesNotLeakPaths)
{
    Battle battle_(BattleState{});
    const BattleLoadResult loaded_ = LoadSyntheticBattlefield();
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return;
    battle_ = Battle(loaded_.m_State);

    const FactionView patriot_ = battle_.GetView(1);
    CHECK(patriot_.FindOwn(101) != nullptr);
    CHECK(patriot_.FindVisibleEnemy(201) == nullptr);
    CHECK(patriot_.FindRemembered(201) == nullptr);
    CHECK(!patriot_.KnowsEnemy(201));
    for (const VisibleEnemyView& enemy_ : patriot_.m_VisibleEnemies)
        CHECK(enemy_.m_Side != 1);
    const FactionView crown_ = battle_.GetView(2);
    CHECK(crown_.FindVisibleEnemy(101) == nullptr);

    const PathResult preview_ = battle_.PreviewPath(1, 101, Hex{4, 6});
    CHECK(preview_.m_Found);

    Battle hidden_(BattleState{});
    if (!StartCustom(hidden_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Column, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{7, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(Distance(Hex{5, 5}, Hex{7, 5}) == 2);
    const FactionView hiddenView_ = hidden_.GetView(1);
    CHECK(hiddenView_.FindVisibleEnemy(201) != nullptr);

    Battle far_(BattleState{});
    if (!StartCustom(far_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{2, 5}, 0, Formation::Column, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{12, 5}, 3, Formation::Line, 0)}))
        return;
    const FactionView farView_ = far_.GetView(1);
    CHECK(farView_.FindVisibleEnemy(201) == nullptr);
    const PathResult clearPreview_ = far_.PreviewPath(1, 101, Hex{6, 5});
    CHECK(clearPreview_.m_Found);

    Battle blockedPreview_(BattleState{});
    if (!StartCustom(blockedPreview_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{2, 5}, 0, Formation::Column, 0),
                      MakeUnit(102, 1, 11, UnitType::Infantry, Hex{4, 5}, 0, Formation::Line, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{12, 5}, 3, Formation::Line, 0)}))
        return;
    const PathResult openPreview_ = far_.PreviewPath(1, 101, Hex{6, 5});
    const PathResult friendPreview_ = blockedPreview_.PreviewPath(1, 101, Hex{6, 5});
    CHECK(openPreview_.m_Found && friendPreview_.m_Found);
    CHECK(friendPreview_.m_Cost >= openPreview_.m_Cost);

    Battle leak_(BattleState{});
    if (!StartCustom(leak_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{2, 5}, 0, Formation::Column, 0),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{9, 5}, 3, Formation::Line, 0)}))
        return;
    CHECK(Distance(Hex{2, 5}, Hex{9, 5}) > leak_.State().GetRules().m_ObservationRadius);
    const FactionView leakView_ = leak_.GetView(1);
    CHECK(leakView_.FindVisibleEnemy(201) == nullptr);
    const PathResult leakPath_ = leak_.PreviewPath(1, 101, Hex{10, 5});
    const PathResult clearLong_ = far_.PreviewPath(1, 101, Hex{10, 5});
    CHECK(leakPath_.m_Found && clearLong_.m_Found);
    CHECK(leakPath_.m_Cost == clearLong_.m_Cost);
    bool steppedOnHidden_ = false;
    for (const Hex hex_ : leakPath_.m_Hexes) {
        if (hex_ == Hex{9, 5})
            steppedOnHidden_ = true;
    }
    CHECK(steppedOnHidden_);

    Battle memory_(BattleState{});
    if (!StartCustom(
            memory_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 0),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{11, 5}, 0, Formation::Column, 0)}))
        return;
    const FactionView memoryStart_ = memory_.GetView(1);
    CHECK(memoryStart_.FindVisibleEnemy(201) != nullptr);
    CHECK(CommitBoth(memory_, MakeSideOrders(1, {MakeHold(101)}),
                     MakeSideOrders(2, {MakeMove(201, Hex{14, 5})})));
    memory_.RunUntilPlanningOrEnd();
    const FactionView aged_ = memory_.GetView(1);
    CHECK(aged_.FindVisibleEnemy(201) == nullptr);
    const RememberedContact* report_ = aged_.FindRemembered(201);
    CHECK(report_ != nullptr);
    if (report_ != nullptr) {
        CHECK(report_->m_AgeTurns >= 1);
        CHECK((report_->m_LastHex == Hex{14, 5} || report_->m_LastHex == Hex{11, 5} ||
               Distance(Hex{5, 5}, report_->m_LastHex) <= 6));
    }
    CHECK(aged_.FindVisibleEnemy(201) == nullptr);
    const FactionView memoryOwn_ = memory_.GetView(1);
    CHECK(memoryOwn_.FindOwn(101) != nullptr);
}
