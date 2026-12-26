#include "Test.h"

#include "NationUnborn/Battle.h"
#include "NationUnborn/BattleState.h"
#include "NationUnborn/Combat.h"
#include "NationUnborn/Events.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Report.h"
#include "NationUnborn/Rng.h"

#include <algorithm>
#include <set>
#include <utility>

using namespace NationUnborn;

namespace {

UnitDef MakeUnit(i32 id, i32 side, i32 brigade, UnitType type, Hex hex, i32 facing,
                 Formation formation, i32 strength)
{
    UnitDef unit_;
    unit_.m_Id = id;
    unit_.m_Side = side;
    unit_.m_Brigade = brigade;
    unit_.m_Type = type;
    unit_.m_Hex = hex;
    unit_.m_Facing = facing;
    unit_.m_Formation = formation;
    unit_.m_Strength = strength;
    unit_.m_Morale = 75;
    unit_.m_Cohesion = 80;
    unit_.m_Fatigue = 0;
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

bool StartCustomRules(Battle& battle, RulesProfile rules, const std::vector<UnitDef>& units)
{
    rules.m_ContentHash = ComputeRulesHash(rules);
    const ScenarioLoadResult loaded_ = LoadScenarioFromFile(DefaultScenarioPath(), rules);
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return false;
    Scenario scenario_ = loaded_.m_Scenario;
    scenario_.m_Units = units;
    scenario_.m_ContentHash = ComputeScenarioHash(scenario_);
    const BattleLoadResult state_ = CreateInitialBattleState(rules, scenario_);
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

UnitOrder MakeRally(i32 unitId)
{
    UnitOrder order_;
    order_.m_UnitId = unitId;
    order_.m_Kind = OrderKind::Rally;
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

i32 CountKind(const BattleState& state, EventKind kind)
{
    i32 count_ = 0;
    for (const BattleEvent& event_ : state.GetEvents()) {
        if (event_.m_Kind == kind)
            count_ += 1;
    }
    return count_;
}

} // namespace

TEST(T10_FireRangeLosArcAndFormationRestrictions)
{
    Battle line_(BattleState{});
    if (!StartCustom(
            line_, {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
                    MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(Distance(Hex{5, 5}, Hex{8, 5}) == 3);
    CHECK(CommitBoth(line_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(line_, 1);
    const UnitState* hit_ = line_.State().FindUnit(201);
    CHECK(hit_ != nullptr);
    if (hit_ != nullptr)
        CHECK(hit_->m_Strength < 220);

    Battle far_(BattleState{});
    if (!StartCustom(
            far_, {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
                   MakeUnit(201, 2, 21, UnitType::Infantry, Hex{9, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(Distance(Hex{5, 5}, Hex{9, 5}) == 4);
    CHECK(CommitBoth(far_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(far_, 1);
    const UnitState* missed_ = far_.State().FindUnit(201);
    CHECK(missed_ != nullptr);
    if (missed_ != nullptr)
        CHECK(missed_->m_Strength == 220);

    Battle column_(BattleState{});
    if (!StartCustom(
            column_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Column, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(column_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(column_, 1);
    const UnitState* colTarget_ = column_.State().FindUnit(201);
    CHECK(colTarget_ != nullptr);
    if (colTarget_ != nullptr)
        CHECK(colTarget_->m_Strength == 220);

    Battle rear_(BattleState{});
    if (!StartCustom(
            rear_, {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 3, Formation::Line, 220),
                    MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(rear_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(rear_, 1);
    const UnitState* rearTarget_ = rear_.State().FindUnit(201);
    CHECK(rearTarget_ != nullptr);
    if (rearTarget_ != nullptr)
        CHECK(rearTarget_->m_Strength == 220);

    Battle woods_(BattleState{});
    if (!StartCustom(
            woods_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{13, 3}, 3, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{10, 3}, 0, Formation::Line, 220)}))
        return;
    CHECK(Distance(Hex{13, 3}, Hex{10, 3}) == 3);
    CHECK(woods_.State().GetScenario().TerrainAt(Hex{11, 3}) == Terrain::Woods);
    CHECK(!HasLineOfSight(woods_.State().GetScenario(), woods_.State().GetRules(), Hex{13, 3},
                          Hex{10, 3}));
    CHECK(CommitBoth(woods_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(woods_, 1);
    const UnitState* woodsTarget_ = woods_.State().FindUnit(201);
    CHECK(woodsTarget_ != nullptr);
    if (woodsTarget_ != nullptr)
        CHECK(woodsTarget_->m_Strength == 220);

    Battle guns_(BattleState{});
    if (!StartCustom(
            guns_,
            {MakeUnit(105, 1, 12, UnitType::Artillery, Hex{5, 5}, 0, Formation::Limbered, 40),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(guns_, MakeSideOrders(1, 0, {MakeHold(105)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(guns_, 1);
    const UnitState* gunTarget_ = guns_.State().FindUnit(201);
    CHECK(gunTarget_ != nullptr);
    if (gunTarget_ != nullptr)
        CHECK(gunTarget_->m_Strength == 220);

    Battle deployed_(BattleState{});
    if (!StartCustom(
            deployed_,
            {MakeUnit(105, 1, 12, UnitType::Artillery, Hex{5, 5}, 0, Formation::Deployed, 40),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{10, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(Distance(Hex{5, 5}, Hex{10, 5}) == 5);
    CHECK(CommitBoth(deployed_, MakeSideOrders(1, 0, {MakeFire(105, 201)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(deployed_, 1);
    const UnitState* artyHit_ = deployed_.State().FindUnit(201);
    CHECK(artyHit_ != nullptr);
    if (artyHit_ != nullptr)
        CHECK(artyHit_->m_Strength < 220);
}

TEST(T11_AmmoReloadExactBoundaryAndNoDoubleFire)
{
    Battle battle_(BattleState{});
    if (!StartCustom(
            battle_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(battle_, 1);
    const UnitState* shooter_ = battle_.State().FindUnit(101);
    CHECK(shooter_ != nullptr);
    if (shooter_ != nullptr) {
        CHECK(shooter_->m_Ammo == 19);
        CHECK(shooter_->m_ReloadCooldown == 3);
    }
    const i32 afterFirst_ = battle_.State().FindUnit(201)->m_Strength;
    StepN(battle_, 1);
    shooter_ = battle_.State().FindUnit(101);
    CHECK(shooter_ != nullptr);
    if (shooter_ != nullptr) {
        CHECK(shooter_->m_Ammo == 19);
        CHECK(shooter_->m_ReloadCooldown == 2);
    }
    CHECK(battle_.State().FindUnit(201)->m_Strength == afterFirst_);
    StepN(battle_, 2);
    shooter_ = battle_.State().FindUnit(101);
    CHECK(shooter_ != nullptr);
    if (shooter_ != nullptr) {
        CHECK(shooter_->m_Ammo == 18);
        CHECK(shooter_->m_ReloadCooldown == 3);
    }

    Battle empty_(BattleState{});
    UnitDef dry_ = MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220);
    dry_.m_Ammo = 0;
    if (!StartCustom(empty_, {dry_, MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3,
                                             Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(empty_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(empty_, 1);
    CHECK(empty_.State().FindUnit(101)->m_Ammo == 0);
    CHECK(empty_.State().FindUnit(201)->m_Strength == 220);
}

TEST(T12_SeededVolleyNumbersAndClamps)
{
    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    CHECK(rules_.m_Ok);
    if (!rules_.m_Ok)
        return;
    VolleyQuery query_;
    query_.m_Strength = 220;
    query_.m_Discipline = 70;
    query_.m_Cohesion = 80;
    query_.m_Fatigue = 0;
    query_.m_CoefficientBp = 300;
    query_.m_Distance = 3;
    query_.m_Range = 3;
    query_.m_CoverBp = 10000;
    query_.m_TargetArc = Arc::Front;
    query_.m_RandomPercent = 100;
    const i32 expectedMid_ = ComputeVolleyLosses(rules_.m_Rules, query_);
    CHECK(expectedMid_ > 0);
    query_.m_RandomPercent = 85;
    const i32 low_ = ComputeVolleyLosses(rules_.m_Rules, query_);
    query_.m_RandomPercent = 115;
    const i32 high_ = ComputeVolleyLosses(rules_.m_Rules, query_);
    CHECK(low_ <= expectedMid_);
    CHECK(expectedMid_ <= high_);
    CHECK(VolleyCohesionLoss(rules_.m_Rules, 4) == 4);
    CHECK(VolleyMoraleLoss(rules_.m_Rules, 40, 220) <= rules_.m_Rules.m_Combat.m_MoraleLossCap);

    Battle battle_(BattleState{});
    if (!StartCustom(
            battle_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 220)}))
        return;
    u64 rng_ = battle_.State().GetSeed();
    const i32 drawn_ = DrawInclusive(rng_, rules_.m_Rules.m_Combat.m_RandomFactorMin,
                                     rules_.m_Rules.m_Combat.m_RandomFactorMax);
    query_.m_RandomPercent = drawn_;
    const i32 expected_ = ComputeVolleyLosses(rules_.m_Rules, query_);
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(battle_, 1);
    const UnitState* target_ = battle_.State().FindUnit(201);
    CHECK(target_ != nullptr);
    if (target_ != nullptr) {
        CHECK(target_->m_Strength == 220 - expected_);
        CHECK(target_->m_OutOfFight == expected_);
        CHECK(target_->m_Morale >= 0 && target_->m_Morale <= 100);
        CHECK(target_->m_Cohesion >= 0 && target_->m_Cohesion <= 100);
    }

    Battle tiny_(BattleState{});
    if (!StartCustom(tiny_,
                     {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
                      MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 1)}))
        return;
    CHECK(CommitBoth(tiny_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(tiny_, 1);
    const UnitState* wiped_ = tiny_.State().FindUnit(201);
    CHECK(wiped_ != nullptr);
    if (wiped_ != nullptr) {
        CHECK(wiped_->m_Strength == 0);
        CHECK(wiped_->m_OutOfFight == 1);
        CHECK(wiped_->m_Destroyed);
    }
}

TEST(T13_SimultaneousReciprocalVolleysAndOrderIndependence)
{
    const RulesLoadResult loadedRules_ = LoadRulesFromFile(DefaultRulesPath());
    CHECK(loadedRules_.m_Ok);
    if (!loadedRules_.m_Ok)
        return;
    RulesProfile lethal_ = loadedRules_.m_Rules;
    for (WeaponRules& weapon_ : lethal_.m_Weapons) {
        if (weapon_.m_Id == "infantry_line")
            weapon_.m_CoefficientBp = 20000;
    }
    Battle first_(BattleState{});
    if (!StartCustomRules(
            first_, lethal_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 8),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 8)}))
        return;
    CHECK(CommitBoth(first_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeFire(201, 101)})));
    StepN(first_, 1);
    CHECK(CountKind(first_.State(), EventKind::VolleyFired) == 2);
    const UnitState* a_ = first_.State().FindUnit(101);
    const UnitState* b_ = first_.State().FindUnit(201);
    CHECK(a_ != nullptr && b_ != nullptr);
    if (a_ != nullptr && b_ != nullptr) {
        CHECK(a_->m_Ammo == 19);
        CHECK(b_->m_Ammo == 19);
        CHECK(a_->m_OutOfFight > 0);
        CHECK(b_->m_OutOfFight > 0);
    }

    Battle reversedUnits_(BattleState{});
    if (!StartCustomRules(
            reversedUnits_, lethal_,
            {MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 8),
             MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 8)}))
        return;
    CHECK(CommitBoth(reversedUnits_, MakeSideOrders(2, 0, {MakeFire(201, 101)}),
                     MakeSideOrders(1, 0, {MakeFire(101, 201)})));
    StepN(reversedUnits_, 1);
    CHECK(reversedUnits_.CanonicalHash() == first_.CanonicalHash());
    CHECK(reversedUnits_.State().FindUnit(101)->m_Strength ==
          first_.State().FindUnit(101)->m_Strength);
    CHECK(reversedUnits_.State().FindUnit(201)->m_Strength ==
          first_.State().FindUnit(201)->m_Strength);

    Battle swappedOrders_(BattleState{});
    if (!StartCustomRules(
            swappedOrders_, lethal_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 8),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 8)}))
        return;
    CHECK(CommitBoth(swappedOrders_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeFire(201, 101)})));
    StepN(swappedOrders_, 1);
    CHECK(swappedOrders_.CanonicalHash() == first_.CanonicalHash());
}

TEST(T14_ChargeWindupEligibilityAndMutualDedup)
{
    Battle battle_(BattleState{});
    if (!StartCustom(
            battle_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{6, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(Distance(Hex{5, 5}, Hex{6, 5}) == 1);
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeCharge(101, 201)}),
                     MakeSideOrders(2, 0, {MakeCharge(201, 101)})));
    StepN(battle_, 1);
    CHECK((battle_.State().FindUnit(101)->m_Hex == Hex{5, 5}));
    CHECK((battle_.State().FindUnit(201)->m_Hex == Hex{6, 5}));
    CHECK(CountKind(battle_.State(), EventKind::ChargeResolved) == 0);
    StepN(battle_, 1);
    CHECK(CountKind(battle_.State(), EventKind::ChargeResolved) == 1);
    CHECK((battle_.State().FindUnit(101)->m_Hex == Hex{5, 5}));
    CHECK((battle_.State().FindUnit(201)->m_Hex == Hex{6, 5}));
    CHECK(battle_.State().FindUnit(101)->m_Strength < 220 ||
          battle_.State().FindUnit(201)->m_Strength < 220 ||
          battle_.State().FindUnit(101)->m_Cohesion < 80);

    Battle column_(BattleState{});
    if (!StartCustom(
            column_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Column, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{6, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(column_, MakeSideOrders(1, 0, {MakeCharge(101, 201)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(column_, 2);
    CHECK(CountKind(column_.State(), EventKind::ChargeResolved) == 0);
    CHECK(column_.State().FindUnit(201)->m_Strength == 220);
}

TEST(T15_MoraleBandsRoutOverrideRetreatAndWithdraw)
{
    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    CHECK(rules_.m_Ok);
    if (!rules_.m_Ok)
        return;
    CHECK(ClassifyMoraleBand(rules_.m_Rules, 75, 80, false) == MoraleBand::Steady);
    CHECK(ClassifyMoraleBand(rules_.m_Rules, 60, 80, false) == MoraleBand::Shaken);
    CHECK(ClassifyMoraleBand(rules_.m_Rules, 40, 80, false) == MoraleBand::Disordered);
    CHECK(ClassifyMoraleBand(rules_.m_Rules, 20, 80, false) == MoraleBand::Breaking);
    CHECK(ClassifyMoraleBand(rules_.m_Rules, 10, 80, false) == MoraleBand::Routed);
    CHECK(ClassifyMoraleBand(rules_.m_Rules, 75, 10, false) == MoraleBand::Routed);

    UnitDef broken_ = MakeUnit(101, 1, 11, UnitType::Infantry, Hex{4, 5}, 0, Formation::Line, 220);
    broken_.m_Morale = 10;
    Battle battle_(BattleState{});
    if (!StartCustom(battle_, {broken_, MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3,
                                                 Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeMove(101, Hex{8, 5})}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(battle_, 1);
    const UnitState* routed_ = battle_.State().FindUnit(101);
    CHECK(routed_ != nullptr);
    if (routed_ != nullptr) {
        CHECK(routed_->m_Routed);
        CHECK(routed_->m_Strength == 220);
        CHECK(routed_->m_Hex.m_Q <= 4);
    }
    CHECK(battle_.State().FindUnit(201)->m_Strength == 220);

    UnitDef edge_ = MakeUnit(102, 1, 11, UnitType::Infantry, Hex{0, 5}, 3, Formation::Line, 200);
    edge_.m_Morale = 10;
    Battle exit_(BattleState{});
    if (!StartCustom(exit_, {edge_, MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3,
                                             Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(exit_, MakeSideOrders(1, 0, {MakeHold(102)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(exit_, 1);
    const UnitState* gone_ = exit_.State().FindUnit(102);
    CHECK(gone_ != nullptr);
    if (gone_ != nullptr) {
        CHECK(gone_->m_Withdrawn);
        CHECK(gone_->m_Strength == 200);
        CHECK(!gone_->m_Destroyed);
    }
    const BattleReport report_ = exit_.GetReport();
    CHECK(LedgerReconciles(report_));
}

TEST(T16_FatigueRallyAndPressureRules)
{
    Battle move_(BattleState{});
    if (!StartCustom(
            move_, {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Column, 220),
                    MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(move_, MakeSideOrders(1, 0, {MakeMove(101, Hex{6, 5})}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(move_, 2);
    const UnitState* moved_ = move_.State().FindUnit(101);
    CHECK(moved_ != nullptr);
    if (moved_ != nullptr) {
        CHECK((moved_->m_Hex == Hex{6, 5}));
        CHECK(moved_->m_Fatigue == move_.State().GetRules().m_Recovery.m_FatiguePerMove);
    }

    Battle recover_(BattleState{});
    UnitDef tired_ = MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220);
    tired_.m_Fatigue = 4;
    if (!StartCustom(recover_, {tired_, MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3,
                                                 Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(recover_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(recover_, 1);
    CHECK(recover_.State().FindUnit(101)->m_Fatigue == 3);

    Battle rally_(BattleState{});
    UnitDef shaken_ = MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220);
    shaken_.m_Morale = 40;
    shaken_.m_Cohesion = 40;
    if (!StartCustom(rally_, {shaken_, MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3,
                                                Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(rally_, MakeSideOrders(1, 0, {MakeRally(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(rally_, 3);
    const UnitState* rallied_ = rally_.State().FindUnit(101);
    CHECK(rallied_ != nullptr);
    if (rallied_ != nullptr) {
        CHECK(rallied_->m_Morale == 45);
        CHECK(rallied_->m_Cohesion == 44);
    }

    Battle pressure_(BattleState{});
    UnitDef pressed_ = MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 3, Formation::Line, 220);
    pressed_.m_Morale = 40;
    pressed_.m_Cohesion = 40;
    pressed_.m_Fatigue = 4;
    UnitDef watcher_ = MakeUnit(201, 2, 21, UnitType::Infantry, Hex{6, 5}, 0, Formation::Line, 220);
    if (!StartCustom(pressure_, {pressed_, watcher_}))
        return;
    CHECK(CommitBoth(pressure_, MakeSideOrders(1, 0, {MakeRally(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    StepN(pressure_, 3);
    const UnitState* stuck_ = pressure_.State().FindUnit(101);
    CHECK(stuck_ != nullptr);
    if (stuck_ != nullptr) {
        CHECK(stuck_->m_Morale == 40);
        CHECK(stuck_->m_Cohesion == 40);
        CHECK(stuck_->m_Fatigue == 4);
    }
}

TEST(T19_ObjectiveHoldRoutDefeatDrawAndTimeCap)
{
    const RulesLoadResult loadedRules_ = LoadRulesFromFile(DefaultRulesPath());
    CHECK(loadedRules_.m_Ok);
    if (!loadedRules_.m_Ok)
        return;

    Battle hold_(BattleState{});
    if (!StartCustom(
            hold_, {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{12, 9}, 0, Formation::Line, 220),
                    MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(hold_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    hold_.RunUntilPlanningOrEnd();
    CHECK(hold_.GetPhase() == BattlePhase::Planning);
    CHECK(hold_.State().GetObjectiveHoldTurns() == 1);
    CHECK(hold_.SetDraftOrders(MakeSideOrders(1, 1, {MakeHold(101)})).m_Ok);
    CHECK(hold_.SetDraftOrders(MakeSideOrders(2, 1, {MakeHold(201)})).m_Ok);
    CHECK(hold_.CommitSide(1));
    CHECK(hold_.CommitSide(2));
    hold_.RunUntilPlanningOrEnd();
    CHECK(hold_.GetPhase() == BattlePhase::Finished);
    CHECK(hold_.GetOutcome().m_Result == BattleResult::Win);
    CHECK(hold_.GetOutcome().m_WinnerSide == 1);
    CHECK(hold_.GetOutcome().m_Reason == "objective_held");

    UnitDef brokenA_ = MakeUnit(101, 1, 11, UnitType::Infantry, Hex{8, 5}, 0, Formation::Line, 220);
    brokenA_.m_Morale = 10;
    Battle rout_(BattleState{});
    if (!StartCustom(rout_, {brokenA_, MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3,
                                                Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(rout_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    rout_.RunUntilPlanningOrEnd();
    CHECK(rout_.GetPhase() == BattlePhase::Finished);
    CHECK(rout_.GetOutcome().m_Reason == "army_routed");
    CHECK(rout_.GetOutcome().m_WinnerSide == 2);
    CHECK(rout_.State().FindUnit(101)->m_Strength == 220);
    CHECK(rout_.State().FindUnit(101)->m_Routed || rout_.State().FindUnit(101)->m_Withdrawn);

    UnitDef brokenB_ =
        MakeUnit(201, 2, 21, UnitType::Infantry, Hex{16, 5}, 3, Formation::Line, 220);
    brokenB_.m_Morale = 10;
    Battle draw_(BattleState{});
    if (!StartCustom(draw_, {brokenA_, brokenB_}))
        return;
    CHECK(CommitBoth(draw_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    draw_.RunUntilPlanningOrEnd();
    CHECK(draw_.GetPhase() == BattlePhase::Finished);
    CHECK(draw_.GetOutcome().m_Result == BattleResult::Draw);

    RulesProfile capRules_ = loadedRules_.m_Rules;
    capRules_.m_Objective.m_TimeCapTurns = 1;
    capRules_.m_Objective.m_HoldTurns = 2;
    Battle cap_(BattleState{});
    if (!StartCustomRules(
            cap_, capRules_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 200)}))
        return;
    CHECK(CommitBoth(cap_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    cap_.RunUntilPlanningOrEnd();
    CHECK(cap_.GetPhase() == BattlePhase::Finished);
    CHECK(cap_.GetOutcome().m_Reason == "time_cap_strength");
    CHECK(cap_.GetOutcome().m_WinnerSide == 1);
}

TEST(T26_LedgerAmmoAndLiveEventIds)
{
    Battle battle_(BattleState{});
    if (!StartCustom(
            battle_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeFire(101, 201)}),
                     MakeSideOrders(2, 0, {MakeFire(201, 101)})));
    battle_.RunUntilPlanningOrEnd();
    const BattleReport report_ = battle_.GetReport();
    CHECK(report_.m_Reconciled);
    CHECK(LedgerReconciles(report_));
    CHECK(report_.m_AmmoNonNegative);
    CHECK(report_.m_EventsUseLiveIds);
    CHECK(report_.m_UnitSummariesMatchState);
    CHECK(report_.m_Units.size() == 2);
    for (const UnitState& unit_ : battle_.State().GetUnits()) {
        CHECK(unit_.m_Ammo >= 0);
        CHECK(unit_.m_Strength >= 0);
        CHECK(unit_.m_InitialStrength == unit_.m_Strength + unit_.m_OutOfFight);
        const UnitBattleSummary* summary_ = nullptr;
        for (const UnitBattleSummary& row_ : report_.m_Units) {
            if (row_.m_Id == unit_.m_Id)
                summary_ = &row_;
        }
        CHECK(summary_ != nullptr);
        if (summary_ != nullptr) {
            CHECK(summary_->m_RemainingStrength == unit_.m_Strength);
            CHECK(summary_->m_Casualties == unit_.m_OutOfFight);
            CHECK(summary_->m_AmmoRemaining == unit_.m_Ammo);
            CHECK(summary_->m_Fatigue == unit_.m_Fatigue);
            CHECK(summary_->m_Cohesion == unit_.m_Cohesion);
            CHECK(summary_->m_Morale == unit_.m_Morale);
        }
    }
    for (const BattleEvent& event_ : battle_.State().GetEvents()) {
        if (event_.m_UnitId != 0)
            CHECK(battle_.State().FindUnit(event_.m_UnitId) != nullptr);
        if (event_.m_OtherId != 0)
            CHECK(battle_.State().FindUnit(event_.m_OtherId) != nullptr);
    }
}

TEST(M3_FactionFilteredLogsAndTurnBoundaryProgress)
{
    Battle hidden_(BattleState{});
    if (!StartCustom(
            hidden_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{2, 5}, 0, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 220)}))
        return;
    const FactionView hiddenView_ = hidden_.GetView(1);
    CHECK(hiddenView_.FindVisibleEnemy(201) == nullptr);
    CHECK(CommitBoth(hidden_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    hidden_.RunUntilPlanningOrEnd();
    for (const BattleEvent& event_ : hidden_.GetViewEvents(1)) {
        if (event_.m_UnitId == 201 || event_.m_OtherId == 201)
            CHECK(false);
    }

    Battle span_(BattleState{});
    if (!StartCustom(
            span_, {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{2, 5}, 0, Formation::Line, 220),
                    MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(span_, MakeSideOrders(1, 0, {MakeMove(101, Hex{12, 5})}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    span_.RunUntilPlanningOrEnd();
    CHECK(span_.GetPhase() == BattlePhase::Planning);
    const UnitState* mid_ = span_.State().FindUnit(101);
    CHECK(mid_ != nullptr);
    Hex afterTurn_{};
    i32 progress_ = 0;
    if (mid_ != nullptr) {
        afterTurn_ = mid_->m_Hex;
        progress_ = mid_->m_PathIndex;
        CHECK((afterTurn_ != Hex{2, 5}));
        CHECK((afterTurn_ != Hex{12, 5}));
        CHECK(progress_ > 0);
        CHECK(mid_->m_Action == ActionKind::Move || mid_->m_Action == ActionKind::Rotate);
    }
    CHECK(span_.SetDraftOrders(MakeSideOrders(1, 1, {MakeMove(101, Hex{12, 5})})).m_Ok);
    CHECK(span_.SetDraftOrders(MakeSideOrders(2, 1, {MakeHold(201)})).m_Ok);
    CHECK(span_.CommitSide(1));
    CHECK(span_.CommitSide(2));
    const UnitState* continued_ = span_.State().FindUnit(101);
    CHECK(continued_ != nullptr);
    if (continued_ != nullptr) {
        CHECK(continued_->m_Hex == afterTurn_);
        CHECK(continued_->m_PathIndex == progress_);
    }
}

TEST(M3_MoraleBreakDecidesBeforeAttritionAndHandoffKeepsExactState)
{
    UnitDef broken_ = MakeUnit(101, 1, 11, UnitType::Infantry, Hex{8, 5}, 0, Formation::Line, 220);
    broken_.m_Cohesion = 10;
    Battle battle_(BattleState{});
    if (!StartCustom(battle_, {broken_, MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3,
                                                 Formation::Line, 180)}))
        return;
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    battle_.RunUntilPlanningOrEnd();
    CHECK(battle_.GetPhase() == BattlePhase::Finished);
    CHECK(battle_.GetOutcome().m_Reason == "army_routed");
    CHECK(battle_.State().FindUnit(101)->m_Strength == 220);
    CHECK(battle_.State().FindUnit(201)->m_Strength == 180);

    const i32 strength_ = battle_.State().FindUnit(101)->m_Strength;
    const i32 ammo_ = battle_.State().FindUnit(101)->m_Ammo;
    const i32 fatigue_ = battle_.State().FindUnit(101)->m_Fatigue;
    const i32 cohesion_ = battle_.State().FindUnit(101)->m_Cohesion;
    const i32 morale_ = battle_.State().FindUnit(101)->m_Morale;
    const BattleReport report_ = battle_.GetReport();
    CHECK(report_.m_Outcome.m_Reason == "army_routed");
    CHECK(report_.m_Units.size() == 2);
    bool found_ = false;
    for (const UnitBattleSummary& row_ : report_.m_Units) {
        if (row_.m_Id != 101)
            continue;
        found_ = true;
        CHECK(row_.m_RemainingStrength == strength_);
        CHECK(row_.m_AmmoRemaining == ammo_);
        CHECK(row_.m_Fatigue == fatigue_);
        CHECK(row_.m_Cohesion == cohesion_);
        CHECK(row_.m_Morale == morale_);
        CHECK(row_.m_Casualties == 0);
    }
    CHECK(found_);
    CHECK(battle_.State().FindUnit(101)->m_Strength == strength_);
    CHECK(battle_.State().FindUnit(101)->m_Ammo == ammo_);
    CHECK(battle_.State().FindUnit(101)->m_Fatigue == fatigue_);
    CHECK(battle_.State().FindUnit(101)->m_Cohesion == cohesion_);
}

TEST(M3_01_WithdrawnCasualtiesRemainInLedger)
{
    UnitDef wounded_ = MakeUnit(102, 1, 11, UnitType::Infantry, Hex{3, 5}, 0, Formation::Line, 220);
    wounded_.m_Morale = 16;
    Battle battle_(BattleState{});
    if (!StartCustom(battle_, {wounded_, MakeUnit(201, 2, 21, UnitType::Infantry, Hex{5, 5}, 3,
                                                  Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeHold(102)}),
                     MakeSideOrders(2, 0, {MakeFire(201, 102)})));
    bool withdrew_ = false;
    for (i32 turn_ = 0; turn_ < 4 && battle_.GetPhase() != BattlePhase::Finished; ++turn_) {
        if (battle_.GetPhase() == BattlePhase::Planning) {
            CHECK(
                battle_.SetDraftOrders(MakeSideOrders(1, battle_.GetTurn(), {MakeHold(102)})).m_Ok);
            CHECK(
                battle_.SetDraftOrders(MakeSideOrders(2, battle_.GetTurn(), {MakeHold(201)})).m_Ok);
            CHECK(battle_.CommitSide(1));
            CHECK(battle_.CommitSide(2));
        }
        battle_.RunUntilPlanningOrEnd();
        const UnitState* unit_ = battle_.State().FindUnit(102);
        if (unit_ != nullptr && unit_->m_Withdrawn) {
            withdrew_ = true;
            break;
        }
    }
    const UnitState* unit_ = battle_.State().FindUnit(102);
    CHECK(unit_ != nullptr);
    CHECK(withdrew_);
    if (unit_ == nullptr)
        return;
    CHECK(unit_->m_Withdrawn);
    CHECK(unit_->m_OutOfFight > 0);
    CHECK(unit_->m_Strength + unit_->m_OutOfFight == unit_->m_InitialStrength);

    const BattleReport report_ = battle_.GetReport();
    CHECK(report_.m_Reconciled);
    CHECK(LedgerReconciles(report_));
    const SideLedger* patriot_ = nullptr;
    for (const SideLedger& side_ : report_.m_Sides) {
        if (side_.m_Side == 1)
            patriot_ = &side_;
        CHECK(side_.m_InitialStrength ==
              side_.m_FitActive + side_.m_FitRouted + side_.m_WithdrawnAlive + side_.m_OutOfFight);
    }
    CHECK(patriot_ != nullptr);
    if (patriot_ != nullptr) {
        CHECK(patriot_->m_InitialStrength == 220);
        CHECK(patriot_->m_WithdrawnAlive == unit_->m_Strength);
        CHECK(patriot_->m_OutOfFight == unit_->m_OutOfFight);
        CHECK(patriot_->m_FitActive == 0);
        CHECK(patriot_->m_FitRouted == 0);
    }
    bool found_ = false;
    for (const UnitBattleSummary& row_ : report_.m_Units) {
        if (row_.m_Id != 102)
            continue;
        found_ = true;
        CHECK(row_.m_Withdrawn);
        CHECK(row_.m_InitialStrength == 220);
        CHECK(row_.m_RemainingStrength == unit_->m_Strength);
        CHECK(row_.m_Casualties == unit_->m_OutOfFight);
    }
    CHECK(found_);
}

TEST(M3_02_UnobservedEnemyActionDoesNotRetroactivelyAppear)
{
    Battle battle_(BattleState{});
    if (!StartCustom(
            battle_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{2, 5}, 0, Formation::Column, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Column, 220)}))
        return;
    const FactionView startHidden_ = battle_.GetView(1);
    CHECK(startHidden_.FindVisibleEnemy(201) == nullptr);
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeMove(201, Hex{19, 5})})));
    battle_.RunUntilPlanningOrEnd();
    i32 hiddenMoves_ = 0;
    for (const BattleEvent& event_ : battle_.State().GetEvents()) {
        if (event_.m_UnitId == 201 && event_.m_Kind == EventKind::MoveAccepted)
            hiddenMoves_ += 1;
    }
    CHECK(hiddenMoves_ > 0);
    for (const BattleEvent& event_ : battle_.GetViewEvents(1)) {
        CHECK(event_.m_UnitId != 201);
        CHECK(event_.m_OtherId != 201);
    }

    CHECK(battle_.SetDraftOrders(MakeSideOrders(1, 1, {MakeMove(101, Hex{14, 5})})).m_Ok);
    CHECK(battle_.SetDraftOrders(MakeSideOrders(2, 1, {MakeHold(201)})).m_Ok);
    CHECK(battle_.CommitSide(1));
    CHECK(battle_.CommitSide(2));
    battle_.RunUntilPlanningOrEnd();
    const FactionView laterVisible_ = battle_.GetView(1);
    CHECK(laterVisible_.FindVisibleEnemy(201) != nullptr);
    for (const BattleEvent& event_ : battle_.GetViewEvents(1)) {
        if (event_.m_Turn == 0 && (event_.m_UnitId == 201 || event_.m_OtherId == 201))
            CHECK(false);
    }
    CHECK(laterVisible_.m_Events.size() == battle_.GetViewEvents(1).size());
}

TEST(M3_02_ObservedEnemyActionRemainsAfterLeavingSight)
{
    Battle battle_(BattleState{});
    if (!StartCustom(
            battle_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 0, Formation::Column, 220)}))
        return;
    const FactionView observedStart_ = battle_.GetView(1);
    CHECK(observedStart_.FindVisibleEnemy(201) != nullptr);
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeMove(201, Hex{14, 5})})));
    battle_.RunUntilPlanningOrEnd();
    const FactionView observedLater_ = battle_.GetView(1);
    CHECK(observedLater_.FindVisibleEnemy(201) == nullptr);
    bool keptMove_ = false;
    for (const BattleEvent& event_ : battle_.GetViewEvents(1)) {
        if (event_.m_UnitId == 201 && event_.m_Kind == EventKind::MoveAccepted)
            keptMove_ = true;
    }
    CHECK(keptMove_);
    CHECK(observedLater_.m_Events.size() == battle_.GetViewEvents(1).size());
}

TEST(M3_02_HiddenAttackerFireDoesNotLeakIdentityOrHex)
{
    const RulesLoadResult loaded_ = LoadRulesFromFile(DefaultRulesPath());
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return;
    RulesProfile rules_ = loaded_.m_Rules;
    rules_.m_ObservationRadius = 4;
    Battle battle_(BattleState{});
    if (!StartCustomRules(
            battle_, rules_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{7, 5}, 3, Formation::Line, 220),
             MakeUnit(205, 2, 22, UnitType::Artillery, Hex{10, 5}, 3, Formation::Deployed, 40)}))
        return;
    CHECK(Distance(Hex{5, 5}, Hex{10, 5}) == 5);
    const FactionView patriotHiddenGun_ = battle_.GetView(1);
    const FactionView crownSeesGunTarget_ = battle_.GetView(2);
    CHECK(patriotHiddenGun_.FindVisibleEnemy(205) == nullptr);
    CHECK(crownSeesGunTarget_.FindVisibleEnemy(101) != nullptr);
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201), MakeFire(205, 101)})));
    StepN(battle_, 1);
    CHECK(battle_.State().FindUnit(101)->m_OutOfFight > 0);
    bool sawOwnCasualties_ = false;
    for (const BattleEvent& event_ : battle_.GetViewEvents(1)) {
        CHECK(event_.m_UnitId != 205);
        CHECK(event_.m_OtherId != 205);
        CHECK(!(event_.m_Hex == Hex{10, 5}));
        if (event_.m_Kind == EventKind::Casualties && event_.m_UnitId == 101) {
            sawOwnCasualties_ = true;
            CHECK(event_.m_Amount > 0);
            CHECK((event_.m_Hex == Hex{5, 5}));
        }
        if (event_.m_Kind == EventKind::VolleyFired)
            CHECK(event_.m_UnitId != 205);
    }
    CHECK(sawOwnCasualties_);
    CHECK(battle_.GetReport().m_EventsUseLiveIds);
    const ContentHash hashA_ = battle_.CanonicalHash();
    const ContentHash hashB_ = battle_.CanonicalHash();
    CHECK(hashA_ == hashB_);
}

TEST(M3_03_ObjectiveVictoryProducesReconciledReport)
{
    Battle hold_(BattleState{});
    if (!StartCustom(
            hold_, {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{12, 9}, 0, Formation::Line, 220),
                    MakeUnit(201, 2, 21, UnitType::Infantry, Hex{20, 5}, 3, Formation::Line, 220)}))
        return;
    CHECK(CommitBoth(hold_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    hold_.RunUntilPlanningOrEnd();
    CHECK(hold_.GetPhase() == BattlePhase::Planning);
    CHECK(hold_.SetDraftOrders(MakeSideOrders(1, 1, {MakeHold(101)})).m_Ok);
    CHECK(hold_.SetDraftOrders(MakeSideOrders(2, 1, {MakeHold(201)})).m_Ok);
    CHECK(hold_.CommitSide(1));
    CHECK(hold_.CommitSide(2));
    hold_.RunUntilPlanningOrEnd();
    CHECK(hold_.GetPhase() == BattlePhase::Finished);
    CHECK(hold_.GetOutcome().m_Reason == "objective_held");
    bool sawObjective_ = false;
    for (const BattleEvent& event_ : hold_.State().GetEvents()) {
        if (event_.m_Kind == EventKind::ObjectiveHeld) {
            sawObjective_ = true;
            CHECK(event_.m_UnitId == 101);
            CHECK(event_.m_OtherId == 1);
        }
    }
    CHECK(sawObjective_);
    const BattleReport report_ = hold_.GetReport();
    CHECK(report_.m_Reconciled);
    CHECK(report_.m_AmmoNonNegative);
    CHECK(report_.m_UnitSummariesMatchState);
    CHECK(report_.m_EventsUseLiveIds);
    CHECK(LedgerReconciles(report_));
}

TEST(M3_04_ObservedEnemyMoveStartHidesDestination)
{
    Battle battle_(BattleState{});
    if (!StartCustom(
            battle_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{5, 5}, 0, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{8, 5}, 0, Formation::Column, 220)}))
        return;
    const FactionView observedMove_ = battle_.GetView(1);
    CHECK(observedMove_.FindVisibleEnemy(201) != nullptr);
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeMove(201, Hex{10, 5})})));
    StepN(battle_, 1);
    bool authDest_ = false;
    for (const BattleEvent& event_ : battle_.State().GetEvents()) {
        if (event_.m_Kind == EventKind::ActionStarted && event_.m_UnitId == 201 &&
            event_.m_Code == "move") {
            CHECK((event_.m_Hex == Hex{10, 5}));
            authDest_ = true;
        }
    }
    CHECK(authDest_);
    bool ownDest_ = false;
    for (const BattleEvent& event_ : battle_.GetViewEvents(2)) {
        if (event_.m_Kind == EventKind::ActionStarted && event_.m_UnitId == 201 &&
            event_.m_Code == "move") {
            CHECK((event_.m_Hex == Hex{10, 5}));
            ownDest_ = true;
        }
    }
    CHECK(ownDest_);
    bool observed_ = false;
    for (const BattleEvent& event_ : battle_.GetViewEvents(1)) {
        if (event_.m_Kind == EventKind::ActionStarted && event_.m_UnitId == 201 &&
            event_.m_Code == "move") {
            CHECK((event_.m_Hex != Hex{10, 5}));
            CHECK((event_.m_Hex == Hex{8, 5}));
            observed_ = true;
        }
    }
    CHECK(observed_);
    const FactionView afterObservedMove_ = battle_.GetView(1);
    CHECK(afterObservedMove_.m_Events.size() == battle_.GetViewEvents(1).size());
}

TEST(M3_04_ObjectiveHeldHidesUnseenEnemyUnitId)
{
    Battle battle_(BattleState{});
    if (!StartCustom(
            battle_,
            {MakeUnit(101, 1, 11, UnitType::Infantry, Hex{2, 5}, 0, Formation::Line, 220),
             MakeUnit(201, 2, 21, UnitType::Infantry, Hex{12, 9}, 3, Formation::Line, 220)}))
        return;
    const FactionView objectiveHidden_ = battle_.GetView(1);
    CHECK(objectiveHidden_.FindVisibleEnemy(201) == nullptr);
    CHECK(CommitBoth(battle_, MakeSideOrders(1, 0, {MakeHold(101)}),
                     MakeSideOrders(2, 0, {MakeHold(201)})));
    battle_.RunUntilPlanningOrEnd();
    bool authHeld_ = false;
    for (const BattleEvent& event_ : battle_.State().GetEvents()) {
        if (event_.m_Kind == EventKind::ObjectiveHeld) {
            CHECK(event_.m_UnitId == 201);
            CHECK(event_.m_OtherId == 2);
            authHeld_ = true;
        }
    }
    CHECK(authHeld_);
    bool factionHeld_ = false;
    for (const BattleEvent& event_ : battle_.GetViewEvents(1)) {
        if (event_.m_Kind == EventKind::ObjectiveHeld) {
            CHECK(event_.m_UnitId == 0);
            CHECK(event_.m_OtherId == 2);
            factionHeld_ = true;
        }
        CHECK(event_.m_UnitId != 201);
    }
    CHECK(factionHeld_);
    bool ownerHeld_ = false;
    for (const BattleEvent& event_ : battle_.GetViewEvents(2)) {
        if (event_.m_Kind == EventKind::ObjectiveHeld) {
            CHECK(event_.m_UnitId == 201);
            ownerHeld_ = true;
        }
    }
    CHECK(ownerHeld_);
    CHECK(battle_.GetReport().m_EventsUseLiveIds);
}
