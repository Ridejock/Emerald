#include "NationUnborn/Battle.h"

#include "BattleStateAccess.h"
#include "NationUnborn/Combat.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Movement.h"
#include "NationUnborn/Report.h"
#include "NationUnborn/Rng.h"

#include <algorithm>
#include <map>
#include <utility>

namespace NationUnborn {

namespace {

struct HexKey {
    i32 m_Q = 0;
    i32 m_R = 0;

    bool operator<(const HexKey& other) const
    {
        if (m_Q != other.m_Q)
            return m_Q < other.m_Q;
        return m_R < other.m_R;
    }
};

HexKey KeyOf(Hex hex)
{
    return HexKey{hex.m_Q, hex.m_R};
}

bool IsActive(const UnitState& unit)
{
    return !unit.m_Withdrawn && !unit.m_Destroyed && !unit.m_Surrendered;
}

std::vector<i32> SortedFactionIds(const BattleState& state)
{
    std::vector<i32> ids_;
    for (const FactionDef& faction_ : state.GetScenario().m_Factions)
        ids_.push_back(faction_.m_Id);
    std::sort(ids_.begin(), ids_.end());
    return ids_;
}

i32 FactionSlot(const BattleState& state, i32 side)
{
    const std::vector<i32> ids_ = SortedFactionIds(state);
    if (!ids_.empty() && side == ids_[0])
        return 0;
    if (ids_.size() > 1 && side == ids_[1])
        return 1;
    return -1;
}

UnitState* FindMutable(BattleState& state, i32 id)
{
    for (UnitState& unit_ : BattleStateAccess::Units(state)) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

BrigadeState* FindBrigadeMutable(BattleState& state, i32 id)
{
    for (BrigadeState& brigade_ : BattleStateAccess::Brigades(state)) {
        if (brigade_.m_Id == id)
            return &brigade_;
    }
    return nullptr;
}

const BrigadeState* FindBrigade(const BattleState& state, i32 id)
{
    for (const BrigadeState& brigade_ : state.GetBrigades()) {
        if (brigade_.m_Id == id)
            return &brigade_;
    }
    return nullptr;
}

std::map<HexKey, i32> TickStartOccupancy(const BattleState& state)
{
    std::map<HexKey, i32> occupied_;
    for (const UnitState& unit_ : state.GetUnits()) {
        if (!IsActive(unit_))
            continue;
        occupied_[KeyOf(unit_.m_Hex)] = unit_.m_Id;
    }
    return occupied_;
}

bool FactionSeesHex(const BattleState& state, i32 side, Hex hex)
{
    if (!state.GetScenario().Contains(hex))
        return false;
    for (const UnitState& unit_ : state.GetUnits()) {
        if (!IsActive(unit_) || unit_.m_Side != side)
            continue;
        if (HasVisibility(state.GetScenario(), state.GetRules(), unit_.m_Hex, hex))
            return true;
    }
    return false;
}

bool FactionSeesUnit(const BattleState& state, i32 side, const UnitState& unit)
{
    if (unit.m_Side == side)
        return true;
    if (!IsActive(unit))
        return FactionSeesHex(state, side, unit.m_Hex);
    return FactionSeesHex(state, side, unit.m_Hex);
}

bool IsGlobalEvent(const BattleEvent& event)
{
    if (event.m_Kind == EventKind::BattleEnded)
        return true;
    return event.m_UnitId == 0 && event.m_OtherId == 0;
}

bool IsMovementStart(const BattleEvent& event)
{
    if (event.m_Kind != EventKind::ActionStarted)
        return false;
    return event.m_Code == "move" || event.m_Code == "withdraw" || event.m_Code == "rout";
}

bool RecordFactionEvent(const BattleState& state, i32 side, const BattleEvent& event,
                        BattleEvent& recorded)
{
    recorded = event;
    if (IsGlobalEvent(event))
        return true;

    const UnitState* unit_ = event.m_UnitId == 0 ? nullptr : state.FindUnit(event.m_UnitId);
    const bool unitOwn_ = unit_ != nullptr && unit_->m_Side == side;
    const bool unitVisible_ = unit_ != nullptr && FactionSeesUnit(state, side, *unit_);

    if (event.m_Kind == EventKind::ObjectiveHeld) {
        if (unit_ != nullptr && !unitOwn_ && !unitVisible_)
            recorded.m_UnitId = 0;
        return true;
    }

    const UnitState* other_ = event.m_OtherId == 0 ? nullptr : state.FindUnit(event.m_OtherId);
    const bool otherOwn_ = other_ != nullptr && other_->m_Side == side;
    const bool otherVisible_ = other_ != nullptr && FactionSeesUnit(state, side, *other_);

    if (unit_ != nullptr && !unitOwn_ && !unitVisible_) {
        // Hidden enemy actions stay hidden. Own-side effects are logged on the
        // friendly unit instead of leaking the unspotted actor or hex.
        return false;
    }
    if (!unitOwn_ && !otherOwn_ && !unitVisible_ && !FactionSeesHex(state, side, event.m_Hex))
        return false;

    if (unit_ != nullptr && !unitOwn_) {
        if (event.m_Kind == EventKind::Casualties || event.m_Kind == EventKind::VolleyFired ||
            event.m_Kind == EventKind::MoraleChanged || event.m_Kind == EventKind::ChargeResolved)
            recorded.m_Amount = 0;
    }
    if (other_ != nullptr && !otherOwn_ && !otherVisible_)
        recorded.m_OtherId = 0;
    if (unit_ != nullptr && !unitOwn_ && !unitVisible_) {
        recorded.m_UnitId = 0;
        recorded.m_Hex = Hex{};
        recorded.m_Amount = 0;
    }
    if (unit_ != nullptr && !unitOwn_ && IsMovementStart(event))
        recorded.m_Hex = unit_->m_Hex;
    return true;
}

void AppendFactionEvents(BattleState& state, const BattleEvent& event)
{
    for (const i32 side_ : SortedFactionIds(state)) {
        BattleEvent recorded_;
        if (!RecordFactionEvent(state, side_, event, recorded_))
            continue;
        const i32 slot_ = FactionSlot(state, side_);
        if (slot_ == 0)
            BattleStateAccess::FactionEventsA(state).push_back(recorded_);
        else if (slot_ == 1)
            BattleStateAccess::FactionEventsB(state).push_back(recorded_);
    }
}

void Emit(BattleState& state, std::vector<BattleEvent>& tickEvents, EventKind kind, i32 unitId,
          i32 otherId, Hex hex, const std::string& code, i32 amount = 0)
{
    BattleEvent event_;
    event_.m_Kind = kind;
    event_.m_Turn = BattleStateAccess::Turn(state);
    event_.m_Tick = BattleStateAccess::Tick(state);
    event_.m_UnitId = unitId;
    event_.m_OtherId = otherId;
    event_.m_Hex = hex;
    event_.m_Code = code;
    event_.m_Amount = amount;
    BattleStateAccess::Events(state).push_back(event_);
    tickEvents.push_back(event_);
    AppendFactionEvents(state, event_);
}

std::vector<Hex> CollectVisibleHexes(const BattleState& state, i32 side)
{
    std::map<HexKey, Hex> seen_;
    const Scenario& scenario_ = state.GetScenario();
    for (i32 r_ = 0; r_ < scenario_.m_Height; ++r_) {
        for (i32 q_ = 0; q_ < scenario_.m_Width; ++q_) {
            const Hex hex_{q_, r_};
            if (FactionSeesHex(state, side, hex_))
                seen_[KeyOf(hex_)] = hex_;
        }
    }
    std::vector<Hex> out_;
    out_.reserve(seen_.size());
    for (const auto& row_ : seen_)
        out_.push_back(row_.second);
    return out_;
}

std::vector<RememberedContact>& MemoryFor(BattleState& state, i32 slot)
{
    return slot == 0 ? BattleStateAccess::MemoryA(state) : BattleStateAccess::MemoryB(state);
}

const std::vector<RememberedContact>& MemoryFor(const BattleState& state, i32 slot)
{
    return slot == 0 ? BattleStateAccess::MemoryA(state) : BattleStateAccess::MemoryB(state);
}

OrderSet& DraftFor(BattleState& state, i32 slot)
{
    return slot == 0 ? BattleStateAccess::DraftA(state) : BattleStateAccess::DraftB(state);
}

const OrderSet& DraftFor(const BattleState& state, i32 slot)
{
    return slot == 0 ? BattleStateAccess::DraftA(state) : BattleStateAccess::DraftB(state);
}

bool& HasDraftFor(BattleState& state, i32 slot)
{
    return slot == 0 ? BattleStateAccess::HasDraftA(state) : BattleStateAccess::HasDraftB(state);
}

bool HasDraftFor(const BattleState& state, i32 slot)
{
    return slot == 0 ? BattleStateAccess::HasDraftA(state) : BattleStateAccess::HasDraftB(state);
}

bool& CommittedFor(BattleState& state, i32 slot)
{
    return slot == 0 ? BattleStateAccess::CommittedA(state) : BattleStateAccess::CommittedB(state);
}

bool CommittedFor(const BattleState& state, i32 slot)
{
    return slot == 0 ? BattleStateAccess::CommittedA(state) : BattleStateAccess::CommittedB(state);
}

void UpsertMemory(std::vector<RememberedContact>& memory, const UnitState& enemy)
{
    for (RememberedContact& contact_ : memory) {
        if (contact_.m_Id == enemy.m_Id) {
            contact_.m_Side = enemy.m_Side;
            contact_.m_Type = enemy.m_Type;
            contact_.m_LastHex = enemy.m_Hex;
            contact_.m_AgeTurns = 0;
            return;
        }
    }
    RememberedContact contact_;
    contact_.m_Id = enemy.m_Id;
    contact_.m_Side = enemy.m_Side;
    contact_.m_Type = enemy.m_Type;
    contact_.m_LastHex = enemy.m_Hex;
    contact_.m_AgeTurns = 0;
    memory.push_back(contact_);
    std::sort(
        memory.begin(), memory.end(),
        [](const RememberedContact& a, const RememberedContact& b) { return a.m_Id < b.m_Id; });
}

void RefreshFactionMemory(BattleState& state, i32 side, bool ageHidden)
{
    const i32 slot_ = FactionSlot(state, side);
    if (slot_ < 0)
        return;
    std::vector<RememberedContact>& memory_ = MemoryFor(state, slot_);
    if (ageHidden) {
        for (RememberedContact& contact_ : memory_) {
            const UnitState* enemy_ = state.FindUnit(contact_.m_Id);
            const bool visible_ = enemy_ != nullptr && IsActive(*enemy_) &&
                                  FactionSeesHex(state, side, enemy_->m_Hex);
            if (!visible_)
                contact_.m_AgeTurns += 1;
        }
    }
    for (const UnitState& enemy_ : state.GetUnits()) {
        if (!IsActive(enemy_) || enemy_.m_Side == side)
            continue;
        if (FactionSeesHex(state, side, enemy_.m_Hex))
            UpsertMemory(memory_, enemy_);
    }
}

void RefreshAllMemory(BattleState& state, bool ageHidden)
{
    for (const i32 side_ : SortedFactionIds(state))
        RefreshFactionMemory(state, side_, ageHidden);
}

FactionView BuildView(const BattleState& state, i32 side)
{
    FactionView view_;
    view_.m_Side = side;
    view_.m_Turn = state.GetTurn();
    view_.m_Tick = state.GetTick();
    view_.m_Phase = state.GetPhase();
    view_.m_VisibleHexes = CollectVisibleHexes(state, side);

    for (const UnitState& unit_ : state.GetUnits()) {
        if (!IsActive(unit_))
            continue;
        if (unit_.m_Side == side) {
            OwnUnitView own_;
            own_.m_Id = unit_.m_Id;
            own_.m_Side = unit_.m_Side;
            own_.m_Brigade = unit_.m_Brigade;
            own_.m_Type = unit_.m_Type;
            own_.m_Hex = unit_.m_Hex;
            own_.m_Facing = unit_.m_Facing;
            own_.m_Formation = unit_.m_Formation;
            own_.m_Action = unit_.m_Action;
            own_.m_ActionProgress = unit_.m_ActionProgress;
            own_.m_Strength = unit_.m_Strength;
            own_.m_Morale = unit_.m_Morale;
            own_.m_Cohesion = unit_.m_Cohesion;
            own_.m_Fatigue = unit_.m_Fatigue;
            own_.m_Ammo = unit_.m_Ammo;
            own_.m_ReloadCooldown = unit_.m_ReloadCooldown;
            own_.m_Stalled = unit_.m_Stalled;
            own_.m_Routed = unit_.m_Routed;
            own_.m_MoraleBand = ClassifyMoraleBand(state.GetRules(), unit_.m_Morale,
                                                   unit_.m_Cohesion, unit_.m_Routed);
            own_.m_Orders = unit_.m_Orders;
            if (own_.m_Orders.empty())
                own_.m_Orders = unit_.m_Standing;
            view_.m_OwnUnits.push_back(own_);
            continue;
        }
        if (!FactionSeesHex(state, side, unit_.m_Hex))
            continue;
        VisibleEnemyView enemy_;
        enemy_.m_Id = unit_.m_Id;
        enemy_.m_Side = unit_.m_Side;
        enemy_.m_Type = unit_.m_Type;
        enemy_.m_Hex = unit_.m_Hex;
        enemy_.m_Facing = unit_.m_Facing;
        enemy_.m_Formation = unit_.m_Formation;
        view_.m_VisibleEnemies.push_back(enemy_);
    }

    const i32 slot_ = FactionSlot(state, side);
    if (slot_ >= 0) {
        for (const RememberedContact& contact_ : MemoryFor(state, slot_)) {
            bool visible_ = false;
            for (const VisibleEnemyView& enemy_ : view_.m_VisibleEnemies) {
                if (enemy_.m_Id == contact_.m_Id)
                    visible_ = true;
            }
            if (!visible_)
                view_.m_Remembered.push_back(contact_);
        }
    }
    return view_;
}

bool PathIsContiguous(const Scenario& scenario, const RulesProfile& rules, Hex start, Hex dest,
                      const std::vector<Hex>& path)
{
    if (path.empty())
        return true;
    if (path.front() != start || path.back() != dest)
        return false;
    for (std::size_t i_ = 0; i_ < path.size(); ++i_) {
        if (!scenario.Contains(path[i_]))
            return false;
        if (!rules.IsPassable(scenario.TerrainAt(path[i_])))
            return false;
        if (i_ > 0 && Distance(path[i_ - 1], path[i_]) != 1)
            return false;
    }
    return true;
}

std::vector<Hex> VisibleBlocked(const BattleState& state, i32 side, i32 moverId)
{
    std::vector<Hex> blocked_;
    for (const UnitState& unit_ : state.GetUnits()) {
        if (!IsActive(unit_) || unit_.m_Id == moverId)
            continue;
        if (unit_.m_Side == side || FactionSeesHex(state, side, unit_.m_Hex))
            blocked_.push_back(unit_.m_Hex);
    }
    std::sort(blocked_.begin(), blocked_.end(), [](Hex a, Hex b) {
        if (a.m_Q != b.m_Q)
            return a.m_Q < b.m_Q;
        return a.m_R < b.m_R;
    });
    return blocked_;
}

PathResult PlanPath(const BattleState& state, i32 side, const UnitState& unit, Hex dest)
{
    PathQuery query_;
    query_.m_Start = unit.m_Hex;
    query_.m_Goal = dest;
    query_.m_Blocked = VisibleBlocked(state, side, unit.m_Id);
    return FindPath(state.GetScenario(), state.GetRules(), query_);
}

PathResult PlanTerrainPath(const BattleState& state, const UnitState& unit, Hex dest)
{
    PathQuery query_;
    query_.m_Start = unit.m_Hex;
    query_.m_Goal = dest;
    return FindPath(state.GetScenario(), state.GetRules(), query_);
}

bool OnRetreatEdge(const Scenario& scenario, i32 side, Hex hex)
{
    const FactionDef* faction_ = nullptr;
    for (const FactionDef& row_ : scenario.m_Factions) {
        if (row_.m_Id == side)
            faction_ = &row_;
    }
    if (faction_ == nullptr || !scenario.Contains(hex))
        return false;
    switch (faction_->m_RetreatEdge) {
    case MapEdge::West:
        return hex.m_Q == 0;
    case MapEdge::East:
        return hex.m_Q == scenario.m_Width - 1;
    case MapEdge::North:
        return hex.m_R == 0;
    case MapEdge::South:
        return hex.m_R == scenario.m_Height - 1;
    }
    return false;
}

Hex NearestRetreatHex(const BattleState& state, const UnitState& unit)
{
    Hex best_ = unit.m_Hex;
    i32 bestDist_ = 1 << 20;
    const Scenario& scenario_ = state.GetScenario();
    for (i32 r_ = 0; r_ < scenario_.m_Height; ++r_) {
        for (i32 q_ = 0; q_ < scenario_.m_Width; ++q_) {
            const Hex hex_{q_, r_};
            if (!OnRetreatEdge(scenario_, unit.m_Side, hex_))
                continue;
            if (!state.GetRules().IsPassable(scenario_.TerrainAt(hex_)))
                continue;
            const i32 dist_ = Distance(unit.m_Hex, hex_);
            const bool betterTie_ =
                hex_.m_Q < best_.m_Q || (hex_.m_Q == best_.m_Q && hex_.m_R < best_.m_R);
            if (dist_ < bestDist_ || (dist_ == bestDist_ && betterTie_)) {
                bestDist_ = dist_;
                best_ = hex_;
            }
        }
    }
    return best_;
}

void AddIssue(OrderValidation& result, const std::string& code, const std::string& message,
              i32 unitId, i32 brigadeId)
{
    OrderIssue issue_;
    issue_.m_Code = code;
    issue_.m_Message = message;
    issue_.m_UnitId = unitId;
    issue_.m_BrigadeId = brigadeId;
    result.m_Issues.push_back(issue_);
}

void ClearAction(UnitState& unit)
{
    unit.m_Action = ActionKind::None;
    unit.m_ActionProgress = 0;
    unit.m_ActionDuration = 0;
}

void StartHold(UnitState& unit)
{
    unit.m_Action = ActionKind::Hold;
    unit.m_ActionProgress = 0;
    unit.m_ActionDuration = 0;
}

void BeginRotate(UnitState& unit, i32 target, const RulesProfile& rules)
{
    unit.m_FaceTarget = target;
    unit.m_Action = ActionKind::Rotate;
    unit.m_ActionProgress = 0;
    unit.m_ActionDuration = RotateDurationTicks(rules, unit.m_Formation, unit.m_Facing, target);
    if (unit.m_ActionDuration <= 0) {
        unit.m_Facing = target;
        ClearAction(unit);
    }
}

bool NextPathHex(const UnitState& unit, Hex& next)
{
    if (unit.m_PathIndex + 1 >= static_cast<i32>(unit.m_Path.size()))
        return false;
    next = unit.m_Path[static_cast<std::size_t>(unit.m_PathIndex) + 1u];
    return true;
}

void StartHexMove(UnitState& unit, const BattleState& state)
{
    Hex next_{};
    if (!NextPathHex(unit, next_)) {
        ClearAction(unit);
        return;
    }
    const std::optional<i32> dir_ = DirectionToNeighbor(unit.m_Hex, next_);
    if (!dir_.has_value()) {
        ClearAction(unit);
        return;
    }
    if (unit.m_Facing != *dir_) {
        BeginRotate(unit, *dir_, state.GetRules());
        return;
    }
    unit.m_Action = ActionKind::Move;
    unit.m_ActionProgress = 0;
    unit.m_ActionDuration = MoveDurationTicks(state.GetRules(), unit.m_Formation,
                                              state.GetScenario().TerrainAt(next_), unit.m_Fatigue);
    if (unit.m_ActionDuration <= 0)
        ClearAction(unit);
}

void AssignQueue(UnitState& unit, const OrderSet* draft)
{
    unit.m_Orders.clear();
    if (draft != nullptr) {
        for (const UnitOrder& order_ : draft->m_Orders) {
            if (order_.m_UnitId == unit.m_Id)
                unit.m_Orders.push_back(order_);
        }
    }
    if (unit.m_Orders.empty())
        unit.m_Orders = unit.m_Standing;
    if (unit.m_Orders.empty()) {
        UnitOrder hold_;
        hold_.m_UnitId = unit.m_Id;
        hold_.m_Kind = OrderKind::Hold;
        unit.m_Orders.push_back(hold_);
    }
}

bool ActionContinuesAcrossTurns(ActionKind action)
{
    return action == ActionKind::Move || action == ActionKind::Rotate ||
           action == ActionKind::Form || action == ActionKind::Charge ||
           action == ActionKind::Rally;
}

void PersistStanding(UnitState& unit)
{
    unit.m_Standing.clear();
    for (const UnitOrder& order_ : unit.m_Orders) {
        if (order_.m_Kind == OrderKind::Move || order_.m_Kind == OrderKind::Withdraw ||
            order_.m_Kind == OrderKind::Charge || order_.m_Kind == OrderKind::Rally)
            unit.m_Standing.push_back(order_);
    }
    if (unit.m_Standing.empty()) {
        UnitOrder hold_;
        hold_.m_UnitId = unit.m_Id;
        hold_.m_Kind = OrderKind::Hold;
        unit.m_Standing.push_back(hold_);
    }
    unit.m_Orders.clear();
    if (!ActionContinuesAcrossTurns(unit.m_Action)) {
        ClearAction(unit);
        if (unit.m_Path.empty() || unit.m_PathIndex + 1 >= static_cast<i32>(unit.m_Path.size())) {
            unit.m_Path.clear();
            unit.m_PathIndex = 0;
            unit.m_FinalFacing.reset();
        }
    }
    unit.m_IncomingFire = false;
}

bool StartOrder(UnitState& unit, BattleState& state, std::vector<BattleEvent>& tickEvents)
{
    if (unit.m_Routed) {
        const Hex dest_ = NearestRetreatHex(state, unit);
        if (OnRetreatEdge(state.GetScenario(), unit.m_Side, unit.m_Hex)) {
            StartHold(unit);
            return true;
        }
        const PathResult planned_ = PlanTerrainPath(state, unit, dest_);
        if (!planned_.m_Found || planned_.m_Hexes.size() < 2) {
            StartHold(unit);
            return true;
        }
        unit.m_Path = planned_.m_Hexes;
        unit.m_PathIndex = 0;
        unit.m_FinalFacing.reset();
        Emit(state, tickEvents, EventKind::ActionStarted, unit.m_Id, 0, dest_, "rout");
        StartHexMove(unit, state);
        return true;
    }
    if (unit.m_Orders.empty()) {
        StartHold(unit);
        Emit(state, tickEvents, EventKind::ActionStarted, unit.m_Id, 0, unit.m_Hex, "hold");
        return true;
    }
    const UnitOrder order_ = unit.m_Orders.front();
    switch (order_.m_Kind) {
    case OrderKind::Hold:
        StartHold(unit);
        Emit(state, tickEvents, EventKind::ActionStarted, unit.m_Id, 0, unit.m_Hex, "hold");
        return true;
    case OrderKind::Face:
        if (unit.m_Facing == order_.m_Facing) {
            unit.m_Orders.erase(unit.m_Orders.begin());
            Emit(state, tickEvents, EventKind::ActionCompleted, unit.m_Id, 0, unit.m_Hex, "face");
            return StartOrder(unit, state, tickEvents);
        }
        BeginRotate(unit, order_.m_Facing, state.GetRules());
        Emit(state, tickEvents, EventKind::ActionStarted, unit.m_Id, 0, unit.m_Hex, "face");
        return true;
    case OrderKind::Form:
        if (!FormationAllowed(unit.m_Type, order_.m_Formation) ||
            unit.m_Formation == order_.m_Formation) {
            unit.m_Orders.erase(unit.m_Orders.begin());
            Emit(state, tickEvents, EventKind::ActionCompleted, unit.m_Id, 0, unit.m_Hex, "form");
            return StartOrder(unit, state, tickEvents);
        }
        unit.m_FormTarget = order_.m_Formation;
        unit.m_Action = ActionKind::Form;
        unit.m_ActionProgress = 0;
        unit.m_ActionDuration = ReformDurationTicks(state.GetRules(), unit.m_Formation);
        Emit(state, tickEvents, EventKind::ActionStarted, unit.m_Id, 0, unit.m_Hex, "form");
        return true;
    case OrderKind::Move:
    case OrderKind::Withdraw: {
        const FormationRules* form_ = state.GetRules().FindFormation(unit.m_Formation);
        if (form_ == nullptr || !form_->m_CanMove) {
            unit.m_Orders.erase(unit.m_Orders.begin());
            Emit(state, tickEvents, EventKind::OrderRejected, unit.m_Id, 0, unit.m_Hex,
                 "cannot_move");
            return StartOrder(unit, state, tickEvents);
        }
        Hex dest_ = order_.m_Destination;
        std::vector<Hex> path_ = order_.m_Path;
        if (order_.m_Kind == OrderKind::Withdraw && path_.empty() && dest_ == Hex{})
            dest_ = NearestRetreatHex(state, unit);
        if (path_.empty()) {
            const PathResult planned_ = PlanTerrainPath(state, unit, dest_);
            if (!planned_.m_Found) {
                unit.m_Orders.erase(unit.m_Orders.begin());
                Emit(state, tickEvents, EventKind::OrderRejected, unit.m_Id, 0, unit.m_Hex,
                     "no_path");
                return StartOrder(unit, state, tickEvents);
            }
            path_ = planned_.m_Hexes;
        }
        if (!PathIsContiguous(state.GetScenario(), state.GetRules(), unit.m_Hex, dest_, path_)) {
            unit.m_Orders.erase(unit.m_Orders.begin());
            Emit(state, tickEvents, EventKind::OrderRejected, unit.m_Id, 0, unit.m_Hex,
                 "invalid_path");
            return StartOrder(unit, state, tickEvents);
        }
        unit.m_Path = path_;
        unit.m_PathIndex = 0;
        unit.m_FinalFacing = order_.m_FinalFacing;
        if (unit.m_Hex == dest_ || unit.m_Path.size() < 2) {
            unit.m_Orders.erase(unit.m_Orders.begin());
            Emit(state, tickEvents, EventKind::ActionCompleted, unit.m_Id, 0, unit.m_Hex, "move");
            return StartOrder(unit, state, tickEvents);
        }
        Emit(state, tickEvents, EventKind::ActionStarted, unit.m_Id, 0, dest_,
             order_.m_Kind == OrderKind::Withdraw ? "withdraw" : "move");
        StartHexMove(unit, state);
        return true;
    }
    case OrderKind::Fire:
        unit.m_Action = ActionKind::Fire;
        unit.m_ActionProgress = 0;
        unit.m_ActionDuration = 0;
        Emit(state, tickEvents, EventKind::ActionStarted, unit.m_Id, order_.m_TargetId, unit.m_Hex,
             "fire");
        return true;
    case OrderKind::Charge:
        unit.m_Action = ActionKind::Charge;
        unit.m_ActionProgress = 0;
        unit.m_ActionDuration = state.GetRules().m_Combat.m_ChargeWindupTicks;
        unit.m_ChargeTarget = order_.m_TargetId;
        Emit(state, tickEvents, EventKind::ActionStarted, unit.m_Id, order_.m_TargetId, unit.m_Hex,
             "charge");
        return true;
    case OrderKind::Rally:
        unit.m_Action = ActionKind::Rally;
        unit.m_ActionProgress = 0;
        unit.m_ActionDuration = state.GetRules().m_Recovery.m_RallyTicks;
        Emit(state, tickEvents, EventKind::ActionStarted, unit.m_Id, 0, unit.m_Hex, "rally");
        return true;
    }
    StartHold(unit);
    return true;
}

void CompleteFrontOrder(UnitState& unit)
{
    if (!unit.m_Orders.empty())
        unit.m_Orders.erase(unit.m_Orders.begin());
    unit.m_Path.clear();
    unit.m_PathIndex = 0;
    unit.m_FinalFacing.reset();
    unit.m_ChargeTarget = 0;
    ClearAction(unit);
}

bool AdjacentEnemy(const BattleState& state, const UnitState& unit)
{
    for (const UnitState& other_ : state.GetUnits()) {
        if (!IsCombatActive(other_) || other_.m_Side == unit.m_Side)
            continue;
        if (Distance(unit.m_Hex, other_.m_Hex) == 1)
            return true;
    }
    return false;
}

bool UnderPressure(const BattleState& state, const UnitState& unit)
{
    return unit.m_IncomingFire || AdjacentEnemy(state, unit);
}

bool FactionSeesEnemy(const BattleState& state, i32 side, const UnitState& target)
{
    if (!IsCombatActive(target) || target.m_Side == side)
        return false;
    return FactionSeesHex(state, side, target.m_Hex);
}

bool TargetVisibleToShooter(const BattleState& state, const UnitState& shooter,
                            const UnitState& target)
{
    if (!IsCombatActive(target) || target.m_Side == shooter.m_Side)
        return false;
    if (!HasLineOfSight(state.GetScenario(), state.GetRules(), shooter.m_Hex, target.m_Hex))
        return false;
    return FactionSeesEnemy(state, shooter.m_Side, target);
}

bool FireLegal(const BattleState& state, const UnitState& shooter, const UnitState& target)
{
    if (!IsFightingUnit(shooter) || !IsCombatActive(target))
        return false;
    if (shooter.m_Action == ActionKind::Move || shooter.m_Action == ActionKind::Rotate ||
        shooter.m_Action == ActionKind::Form || shooter.m_Action == ActionKind::Charge)
        return false;
    const WeaponRules* weapon_ = FindWeapon(state.GetRules(), shooter.m_Type, shooter.m_Formation);
    if (weapon_ == nullptr || !CanFireWeapon(*weapon_))
        return false;
    if (shooter.m_Ammo < weapon_->m_AmmoCost || shooter.m_ReloadCooldown > 0)
        return false;
    const i32 dist_ = Distance(shooter.m_Hex, target.m_Hex);
    if (dist_ < 1 || dist_ > weapon_->m_Range)
        return false;
    if (!HasLineOfSight(state.GetScenario(), state.GetRules(), shooter.m_Hex, target.m_Hex))
        return false;
    if (weapon_->m_RequiresFrontArc) {
        const std::optional<Arc> arc_ = ArcFromTo(shooter.m_Hex, shooter.m_Facing, target.m_Hex);
        if (!arc_.has_value() || *arc_ != Arc::Front)
            return false;
    }
    return TargetVisibleToShooter(state, shooter, target);
}

const UnitState* ChooseReactionTarget(const BattleState& state, const UnitState& shooter)
{
    const UnitState* best_ = nullptr;
    i32 bestDist_ = 1 << 20;
    for (const UnitState& target_ : state.GetUnits()) {
        if (!FireLegal(state, shooter, target_))
            continue;
        const i32 dist_ = Distance(shooter.m_Hex, target_.m_Hex);
        if (best_ == nullptr || dist_ < bestDist_ ||
            (dist_ == bestDist_ && target_.m_Id < best_->m_Id)) {
            best_ = &target_;
            bestDist_ = dist_;
        }
    }
    return best_;
}

bool ChargeEligible(const BattleState& state, const UnitState& charger, const UnitState& target)
{
    if (!IsFightingUnit(charger) || !IsCombatActive(target) || target.m_Side == charger.m_Side)
        return false;
    if (charger.m_Type != UnitType::Infantry || charger.m_Formation != Formation::Line)
        return false;
    if (charger.m_Morale < state.GetRules().m_Combat.m_ChargeMoraleMin ||
        charger.m_Cohesion < state.GetRules().m_Combat.m_ChargeCohesionMin)
        return false;
    if (charger.m_Action == ActionKind::Move || charger.m_Action == ActionKind::Rotate ||
        charger.m_Action == ActionKind::Form)
        return false;
    if (Distance(charger.m_Hex, target.m_Hex) != 1)
        return false;
    const std::optional<Arc> arc_ = ArcFromTo(charger.m_Hex, charger.m_Facing, target.m_Hex);
    return arc_.has_value() && *arc_ == Arc::Front;
}

void ClampUnit(UnitState& unit)
{
    if (unit.m_Strength < 0)
        unit.m_Strength = 0;
    if (unit.m_Ammo < 0)
        unit.m_Ammo = 0;
    unit.m_Morale = ClampRating(unit.m_Morale);
    unit.m_Cohesion = ClampRating(unit.m_Cohesion);
    unit.m_Fatigue = ClampRating(unit.m_Fatigue);
}

void MarkDestroyedIfNeeded(BattleState& state, UnitState& unit,
                           std::vector<BattleEvent>& tickEvents)
{
    if (unit.m_Strength > 0 || unit.m_Destroyed || unit.m_Withdrawn)
        return;
    unit.m_Destroyed = true;
    unit.m_Routed = false;
    ClearAction(unit);
    Emit(state, tickEvents, EventKind::Destroyed, unit.m_Id, 0, unit.m_Hex, "destroyed");
}

void WithdrawUnit(BattleState& state, UnitState& unit, std::vector<BattleEvent>& tickEvents)
{
    if (unit.m_Withdrawn)
        return;
    unit.m_Withdrawn = true;
    unit.m_Routed = false;
    ClearAction(unit);
    Emit(state, tickEvents, EventKind::Withdrawn, unit.m_Id, 0, unit.m_Hex, "withdrawn",
         unit.m_Strength);
}

struct VolleyIntent {
    i32 m_SourceId = 0;
    i32 m_TargetId = 0;
};

struct PendingHit {
    i32 m_TargetId = 0;
    i32 m_SourceId = 0;
    i32 m_Losses = 0;
    i32 m_StartStrength = 0;
};

struct CombatSnapshot {
    i32 m_Id = 0;
    i32 m_Strength = 0;
    i32 m_Morale = 0;
    i32 m_Cohesion = 0;
    i32 m_Discipline = 0;
    i32 m_Fatigue = 0;
};

const CombatSnapshot* FindSnap(const std::vector<CombatSnapshot>& snaps, i32 id)
{
    for (const CombatSnapshot& snap_ : snaps) {
        if (snap_.m_Id == id)
            return &snap_;
    }
    return nullptr;
}

void ResolveCombat(BattleState& state, std::vector<BattleEvent>& tickEvents)
{
    for (UnitState& unit_ : BattleStateAccess::Units(state))
        unit_.m_IncomingFire = false;

    std::vector<CombatSnapshot> snaps_;
    for (const UnitState& unit_ : state.GetUnits()) {
        CombatSnapshot snap_;
        snap_.m_Id = unit_.m_Id;
        snap_.m_Strength = unit_.m_Strength;
        snap_.m_Morale = unit_.m_Morale;
        snap_.m_Cohesion = unit_.m_Cohesion;
        snap_.m_Discipline = unit_.m_Discipline;
        snap_.m_Fatigue = unit_.m_Fatigue;
        snaps_.push_back(snap_);
    }

    std::vector<VolleyIntent> volleys_;
    for (const UnitState& unit_ : state.GetUnits()) {
        if (!IsFightingUnit(unit_))
            continue;
        const UnitOrder* order_ = unit_.m_Orders.empty() ? nullptr : &unit_.m_Orders.front();
        const UnitState* target_ = nullptr;
        if (order_ != nullptr && order_->m_Kind == OrderKind::Fire && !order_->m_HoldFire) {
            target_ = state.FindUnit(order_->m_TargetId);
        } else if (unit_.m_Action == ActionKind::Hold || unit_.m_Action == ActionKind::Fire ||
                   unit_.m_Action == ActionKind::Rally ||
                   (order_ != nullptr && order_->m_Kind == OrderKind::Hold)) {
            target_ = ChooseReactionTarget(state, unit_);
        }
        if (target_ == nullptr || !FireLegal(state, unit_, *target_))
            continue;
        volleys_.push_back(VolleyIntent{unit_.m_Id, target_->m_Id});
    }
    std::sort(volleys_.begin(), volleys_.end(), [](const VolleyIntent& a, const VolleyIntent& b) {
        if (a.m_SourceId != b.m_SourceId)
            return a.m_SourceId < b.m_SourceId;
        return a.m_TargetId < b.m_TargetId;
    });

    std::vector<PendingHit> hits_;
    for (const VolleyIntent& volley_ : volleys_) {
        const UnitState* shooter_ = state.FindUnit(volley_.m_SourceId);
        const UnitState* target_ = state.FindUnit(volley_.m_TargetId);
        const CombatSnapshot* shooterSnap_ = FindSnap(snaps_, volley_.m_SourceId);
        const CombatSnapshot* targetSnap_ = FindSnap(snaps_, volley_.m_TargetId);
        if (shooter_ == nullptr || target_ == nullptr || shooterSnap_ == nullptr ||
            targetSnap_ == nullptr)
            continue;
        const WeaponRules* weapon_ =
            FindWeapon(state.GetRules(), shooter_->m_Type, shooter_->m_Formation);
        if (weapon_ == nullptr)
            continue;
        const i32 random_ = DrawInclusive(BattleStateAccess::RngState(state),
                                          state.GetRules().m_Combat.m_RandomFactorMin,
                                          state.GetRules().m_Combat.m_RandomFactorMax);
        VolleyQuery query_;
        query_.m_Strength = shooterSnap_->m_Strength;
        query_.m_Discipline = shooterSnap_->m_Discipline;
        query_.m_Cohesion = shooterSnap_->m_Cohesion;
        query_.m_Fatigue = shooterSnap_->m_Fatigue;
        query_.m_CoefficientBp = weapon_->m_CoefficientBp;
        query_.m_Distance = Distance(shooter_->m_Hex, target_->m_Hex);
        query_.m_Range = weapon_->m_Range;
        const TerrainRules* cover_ =
            state.GetRules().FindTerrain(state.GetScenario().TerrainAt(target_->m_Hex));
        query_.m_CoverBp = cover_ == nullptr ? 10000 : cover_->m_CoverBp;
        const std::optional<Arc> arc_ =
            ArcFromTo(target_->m_Hex, target_->m_Facing, shooter_->m_Hex);
        query_.m_TargetArc = arc_.has_value() ? *arc_ : Arc::Front;
        query_.m_RandomPercent = random_;
        const i32 losses_ = ComputeVolleyLosses(state.GetRules(), query_);
        hits_.push_back(
            PendingHit{target_->m_Id, shooter_->m_Id, losses_, targetSnap_->m_Strength});
        Emit(state, tickEvents, EventKind::VolleyFired, shooter_->m_Id, target_->m_Id,
             shooter_->m_Hex, "volley", losses_);
    }

    struct ChargeIntent {
        i32 m_ChargerId = 0;
        i32 m_TargetId = 0;
    };
    std::vector<ChargeIntent> charges_;
    for (UnitState& unit_ : BattleStateAccess::Units(state)) {
        if (!IsCombatActive(unit_) || unit_.m_Action != ActionKind::Charge)
            continue;
        if (unit_.m_ActionProgress < unit_.m_ActionDuration)
            continue;
        const UnitState* target_ = state.FindUnit(unit_.m_ChargeTarget);
        if (target_ == nullptr || !ChargeEligible(state, unit_, *target_)) {
            CompleteFrontOrder(unit_);
            Emit(state, tickEvents, EventKind::OrderRejected, unit_.m_Id, unit_.m_ChargeTarget,
                 unit_.m_Hex, "charge_failed");
            continue;
        }
        charges_.push_back(ChargeIntent{unit_.m_Id, target_->m_Id});
    }
    std::sort(charges_.begin(), charges_.end(), [](const ChargeIntent& a, const ChargeIntent& b) {
        if (a.m_ChargerId != b.m_ChargerId)
            return a.m_ChargerId < b.m_ChargerId;
        return a.m_TargetId < b.m_TargetId;
    });

    struct MeleePair {
        i32 m_A = 0;
        i32 m_B = 0;
    };
    std::vector<MeleePair> pairs_;
    for (const ChargeIntent& charge_ : charges_) {
        const i32 lo_ =
            charge_.m_ChargerId < charge_.m_TargetId ? charge_.m_ChargerId : charge_.m_TargetId;
        const i32 hi_ =
            charge_.m_ChargerId < charge_.m_TargetId ? charge_.m_TargetId : charge_.m_ChargerId;
        bool exists_ = false;
        for (const MeleePair& pair_ : pairs_) {
            if (pair_.m_A == lo_ && pair_.m_B == hi_)
                exists_ = true;
        }
        if (!exists_)
            pairs_.push_back(MeleePair{lo_, hi_});
    }
    std::sort(pairs_.begin(), pairs_.end(), [](const MeleePair& a, const MeleePair& b) {
        if (a.m_A != b.m_A)
            return a.m_A < b.m_A;
        return a.m_B < b.m_B;
    });

    std::map<i32, i32> pairCount_;
    for (const MeleePair& pair_ : pairs_) {
        pairCount_[pair_.m_A] += 1;
        pairCount_[pair_.m_B] += 1;
    }
    std::vector<MeleePair> resolved_;
    for (const MeleePair& pair_ : pairs_) {
        if (pairCount_[pair_.m_A] > 1 || pairCount_[pair_.m_B] > 1) {
            UnitState* a_ = FindMutable(state, pair_.m_A);
            UnitState* b_ = FindMutable(state, pair_.m_B);
            if (a_ != nullptr && a_->m_Action == ActionKind::Charge) {
                a_->m_Stalled = true;
                CompleteFrontOrder(*a_);
            }
            if (b_ != nullptr && b_->m_Action == ActionKind::Charge) {
                b_->m_Stalled = true;
                CompleteFrontOrder(*b_);
            }
            Emit(state, tickEvents, EventKind::Stalled, pair_.m_A, pair_.m_B, Hex{},
                 "charge_conflict");
            continue;
        }
        resolved_.push_back(pair_);
    }

    struct ChargeEffect {
        i32 m_UnitId = 0;
        i32 m_Losses = 0;
        i32 m_Morale = 0;
        i32 m_Cohesion = 0;
        i32 m_Fatigue = 0;
        bool m_Fought = false;
    };
    std::map<i32, ChargeEffect> chargeFx_;
    for (const MeleePair& pair_ : resolved_) {
        const CombatSnapshot* snapA_ = FindSnap(snaps_, pair_.m_A);
        const CombatSnapshot* snapB_ = FindSnap(snaps_, pair_.m_B);
        if (snapA_ == nullptr || snapB_ == nullptr)
            continue;
        const i32 var_ = state.GetRules().m_Combat.m_ChargeVariationBp;
        ChargeQuery qa_;
        qa_.m_Strength = snapA_->m_Strength;
        qa_.m_Morale = snapA_->m_Morale;
        qa_.m_Cohesion = snapA_->m_Cohesion;
        qa_.m_Discipline = snapA_->m_Discipline;
        qa_.m_VariationBp = 10000 + DrawInclusive(BattleStateAccess::RngState(state), -var_, var_);
        ChargeQuery qb_;
        qb_.m_Strength = snapB_->m_Strength;
        qb_.m_Morale = snapB_->m_Morale;
        qb_.m_Cohesion = snapB_->m_Cohesion;
        qb_.m_Discipline = snapB_->m_Discipline;
        qb_.m_VariationBp = 10000 + DrawInclusive(BattleStateAccess::RngState(state), -var_, var_);
        const i32 readyA_ = ComputeChargeReadiness(qa_);
        const i32 readyB_ = ComputeChargeReadiness(qb_);
        ChargeEffect& fxA_ = chargeFx_[pair_.m_A];
        ChargeEffect& fxB_ = chargeFx_[pair_.m_B];
        fxA_.m_UnitId = pair_.m_A;
        fxB_.m_UnitId = pair_.m_B;
        fxA_.m_Fought = true;
        fxB_.m_Fought = true;
        fxA_.m_Fatigue += state.GetRules().m_Recovery.m_FatiguePerCharge;
        fxB_.m_Fatigue += state.GetRules().m_Recovery.m_FatiguePerCharge;
        if (readyA_ == readyB_) {
            Emit(state, tickEvents, EventKind::ChargeResolved, pair_.m_A, pair_.m_B, Hex{},
                 "recoil");
        } else {
            const bool aWins_ = readyA_ > readyB_;
            ChargeEffect& winner_ = aWins_ ? fxA_ : fxB_;
            ChargeEffect& loser_ = aWins_ ? fxB_ : fxA_;
            const CombatSnapshot* winSnap_ = aWins_ ? snapA_ : snapB_;
            const CombatSnapshot* loseSnap_ = aWins_ ? snapB_ : snapA_;
            winner_.m_Losses += ComputeChargeLosses(winSnap_->m_Strength,
                                                    state.GetRules().m_Combat.m_ChargeWinnerLossBp);
            loser_.m_Losses += ComputeChargeLosses(loseSnap_->m_Strength,
                                                   state.GetRules().m_Combat.m_ChargeLoserLossBp);
            loser_.m_Morale += state.GetRules().m_Combat.m_ChargeLoserMorale;
            loser_.m_Cohesion += state.GetRules().m_Combat.m_ChargeLoserCohesion;
            winner_.m_Cohesion += state.GetRules().m_Combat.m_ChargeWinnerCohesion;
            Emit(state, tickEvents, EventKind::ChargeResolved, aWins_ ? pair_.m_A : pair_.m_B,
                 aWins_ ? pair_.m_B : pair_.m_A, Hex{}, "charge", loser_.m_Losses);
        }
    }

    for (const VolleyIntent& volley_ : volleys_) {
        UnitState* shooter_ = FindMutable(state, volley_.m_SourceId);
        if (shooter_ == nullptr)
            continue;
        const WeaponRules* weapon_ =
            FindWeapon(state.GetRules(), shooter_->m_Type, shooter_->m_Formation);
        if (weapon_ == nullptr)
            continue;
        shooter_->m_Ammo -= weapon_->m_AmmoCost;
        shooter_->m_AmmoSpent += weapon_->m_AmmoCost;
        shooter_->m_ReloadCooldown = weapon_->m_ReloadTicks;
        shooter_->m_Fatigue += state.GetRules().m_Recovery.m_FatiguePerVolley;
        ClampUnit(*shooter_);
    }

    std::map<i32, i32> accumulated_;
    for (const PendingHit& hit_ : hits_)
        accumulated_[hit_.m_TargetId] += hit_.m_Losses;
    for (const auto& row_ : chargeFx_)
        accumulated_[row_.first] += row_.second.m_Losses;
    for (auto& row_ : accumulated_) {
        UnitState* target_ = FindMutable(state, row_.first);
        if (target_ == nullptr)
            continue;
        i32 applied_ = row_.second;
        if (applied_ > target_->m_Strength)
            applied_ = target_->m_Strength;
        if (applied_ < 0)
            applied_ = 0;
        target_->m_Strength -= applied_;
        target_->m_OutOfFight += applied_;
        if (applied_ > 0)
            target_->m_IncomingFire = true;
        Emit(state, tickEvents, EventKind::Casualties, target_->m_Id, 0, target_->m_Hex,
             "combat_losses", applied_);
    }
    for (const PendingHit& hit_ : hits_) {
        UnitState* target_ = FindMutable(state, hit_.m_TargetId);
        if (target_ == nullptr)
            continue;
        target_->m_IncomingFire = true;
        target_->m_Cohesion -= VolleyCohesionLoss(state.GetRules(), hit_.m_Losses);
        target_->m_Morale -=
            VolleyMoraleLoss(state.GetRules(), hit_.m_Losses, hit_.m_StartStrength);
        ClampUnit(*target_);
        Emit(state, tickEvents, EventKind::MoraleChanged, target_->m_Id, hit_.m_SourceId,
             target_->m_Hex, "volley", hit_.m_Losses);
    }
    for (const auto& row_ : chargeFx_) {
        UnitState* unit_ = FindMutable(state, row_.first);
        if (unit_ == nullptr)
            continue;
        unit_->m_Fatigue += row_.second.m_Fatigue;
        unit_->m_Morale -= row_.second.m_Morale;
        unit_->m_Cohesion -= row_.second.m_Cohesion;
        ClampUnit(*unit_);
        if (unit_->m_Action == ActionKind::Charge)
            CompleteFrontOrder(*unit_);
    }
    for (UnitState& unit_ : BattleStateAccess::Units(state))
        MarkDestroyedIfNeeded(state, unit_, tickEvents);
}

void ResolveMoraleAndRecovery(BattleState& state, std::vector<BattleEvent>& tickEvents)
{
    for (UnitState& unit_ : BattleStateAccess::Units(state)) {
        if (!IsCombatActive(unit_))
            continue;
        if (unit_.m_Action == ActionKind::Rally) {
            if (UnderPressure(state, unit_)) {
                unit_.m_ActionProgress = 0;
            } else {
                unit_.m_ActionProgress += 1;
                Emit(state, tickEvents, EventKind::RallyProgress, unit_.m_Id, 0, unit_.m_Hex,
                     "rally", unit_.m_ActionProgress);
                if (unit_.m_ActionProgress >= state.GetRules().m_Recovery.m_RallyTicks) {
                    unit_.m_Morale += state.GetRules().m_Recovery.m_RallyMorale;
                    unit_.m_Cohesion += state.GetRules().m_Recovery.m_RallyCohesion;
                    ClampUnit(unit_);
                    unit_.m_ActionProgress = 0;
                    Emit(state, tickEvents, EventKind::Rallied, unit_.m_Id, 0, unit_.m_Hex,
                         "rally");
                }
            }
        }
        const bool recovering_ =
            (unit_.m_Action == ActionKind::Hold || unit_.m_Action == ActionKind::Rally) &&
            !UnderPressure(state, unit_);
        if (recovering_ && unit_.m_Fatigue > 0) {
            unit_.m_Fatigue -= state.GetRules().m_Recovery.m_FatigueRecoverPerTick;
            ClampUnit(unit_);
        }
        if (!unit_.m_Routed && ShouldRout(state.GetRules(), unit_.m_Morale, unit_.m_Cohesion)) {
            unit_.m_Routed = true;
            CompleteFrontOrder(unit_);
            Emit(state, tickEvents, EventKind::Routed, unit_.m_Id, 0, unit_.m_Hex, "routed");
        }
        if (unit_.m_Routed && OnRetreatEdge(state.GetScenario(), unit_.m_Side, unit_.m_Hex))
            WithdrawUnit(state, unit_, tickEvents);
        if (!unit_.m_Routed && !unit_.m_Orders.empty() &&
            unit_.m_Orders.front().m_Kind == OrderKind::Withdraw &&
            OnRetreatEdge(state.GetScenario(), unit_.m_Side, unit_.m_Hex))
            WithdrawUnit(state, unit_, tickEvents);
    }
}

i32 CountFighting(const BattleState& state, i32 side)
{
    i32 count_ = 0;
    for (const UnitState& unit_ : state.GetUnits()) {
        if (unit_.m_Side == side && IsFightingUnit(unit_))
            count_ += 1;
    }
    return count_;
}

i32 CountActive(const BattleState& state, i32 side)
{
    i32 count_ = 0;
    for (const UnitState& unit_ : state.GetUnits()) {
        if (unit_.m_Side == side && IsCombatActive(unit_))
            count_ += 1;
    }
    return count_;
}

i32 EffectiveStrength(const BattleState& state, i32 side)
{
    i32 total_ = 0;
    for (const UnitState& unit_ : state.GetUnits()) {
        if (unit_.m_Side == side && IsFightingUnit(unit_))
            total_ += unit_.m_Strength;
    }
    return total_;
}

void FinishBattle(BattleState& state, std::vector<BattleEvent>& tickEvents, BattleResult result,
                  i32 winner, const std::string& reason)
{
    // Outcome only. Remaining strength, casualties, ammo, fatigue, cohesion,
    // and morale stay exactly as resolved so campaign handoff can consume them.
    BattleOutcome& outcome_ = BattleStateAccess::Outcome(state);
    outcome_.m_Result = result;
    outcome_.m_WinnerSide = winner;
    outcome_.m_Reason = reason;
    BattleStateAccess::Phase(state) = BattlePhase::Finished;
    Emit(state, tickEvents, EventKind::BattleEnded, 0, winner, Hex{}, reason);
}

void EvaluateTurnBoundaryObjectives(BattleState& state, std::vector<BattleEvent>& tickEvents)
{
    const Hex objective_ = state.GetObjective().m_Hex;
    const UnitState* occupant_ = state.UnitAt(objective_);
    i32 holder_ = 0;
    if (occupant_ != nullptr && IsFightingUnit(*occupant_))
        holder_ = occupant_->m_Side;
    if (holder_ != 0 && holder_ == BattleStateAccess::ObjectiveHolder(state)) {
        BattleStateAccess::ObjectiveHoldTurns(state) += 1;
    } else {
        BattleStateAccess::ObjectiveHolder(state) = holder_;
        BattleStateAccess::ObjectiveHoldTurns(state) = holder_ == 0 ? 0 : 1;
    }
    if (holder_ != 0)
        Emit(state, tickEvents, EventKind::ObjectiveHeld,
             occupant_ == nullptr ? 0 : occupant_->m_Id, holder_, objective_, "hold",
             BattleStateAccess::ObjectiveHoldTurns(state));
}

void EvaluateBattleEnd(BattleState& state, std::vector<BattleEvent>& tickEvents, bool turnBoundary)
{
    if (state.GetPhase() == BattlePhase::Finished)
        return;
    const std::vector<i32> ids_ = SortedFactionIds(state);
    if (ids_.size() < 2)
        return;
    const i32 sideA_ = ids_[0];
    const i32 sideB_ = ids_[1];
    const bool goneA_ = CountActive(state, sideA_) == 0;
    const bool goneB_ = CountActive(state, sideB_) == 0;
    if (goneA_ && goneB_) {
        FinishBattle(state, tickEvents, BattleResult::Draw, 0, "mutual_destruction");
        return;
    }
    if (goneA_) {
        FinishBattle(state, tickEvents, BattleResult::Win, sideB_, "army_destroyed");
        return;
    }
    if (goneB_) {
        FinishBattle(state, tickEvents, BattleResult::Win, sideA_, "army_destroyed");
        return;
    }

    if (CountFighting(state, sideA_) == 0)
        BattleStateAccess::BrokenTicksA(state) += 1;
    else
        BattleStateAccess::BrokenTicksA(state) = 0;
    if (CountFighting(state, sideB_) == 0)
        BattleStateAccess::BrokenTicksB(state) += 1;
    else
        BattleStateAccess::BrokenTicksB(state) = 0;

    const bool routA_ = BattleStateAccess::BrokenTicksA(state) >= state.GetRules().m_TicksPerTurn;
    const bool routB_ = BattleStateAccess::BrokenTicksB(state) >= state.GetRules().m_TicksPerTurn;
    if (routA_ && routB_) {
        FinishBattle(state, tickEvents, BattleResult::Draw, 0, "mutual_rout");
        return;
    }
    if (routA_) {
        FinishBattle(state, tickEvents, BattleResult::Win, sideB_, "army_routed");
        return;
    }
    if (routB_) {
        FinishBattle(state, tickEvents, BattleResult::Win, sideA_, "army_routed");
        return;
    }

    if (!turnBoundary)
        return;

    EvaluateTurnBoundaryObjectives(state, tickEvents);
    const bool holdWin_ =
        BattleStateAccess::ObjectiveHoldTurns(state) >= state.GetRules().m_Objective.m_HoldTurns &&
        BattleStateAccess::ObjectiveHolder(state) != 0;
    const bool timeCap_ = state.GetTurn() + 1 >= state.GetRules().m_Objective.m_TimeCapTurns;
    if (holdWin_ && timeCap_) {
        FinishBattle(state, tickEvents, BattleResult::Draw, 0, "simultaneous_terminal");
        return;
    }
    if (holdWin_) {
        FinishBattle(state, tickEvents, BattleResult::Win,
                     BattleStateAccess::ObjectiveHolder(state), "objective_held");
        return;
    }
    if (!timeCap_)
        return;

    const i32 holder_ = BattleStateAccess::ObjectiveHolder(state);
    if (holder_ == sideA_ || holder_ == sideB_) {
        FinishBattle(state, tickEvents, BattleResult::Win, holder_, "time_cap_objective");
        return;
    }
    const i32 strA_ = EffectiveStrength(state, sideA_);
    const i32 strB_ = EffectiveStrength(state, sideB_);
    if (strA_ > strB_)
        FinishBattle(state, tickEvents, BattleResult::Win, sideA_, "time_cap_strength");
    else if (strB_ > strA_)
        FinishBattle(state, tickEvents, BattleResult::Win, sideB_, "time_cap_strength");
    else
        FinishBattle(state, tickEvents, BattleResult::Draw, 0, "time_cap_draw");
}

} // namespace

Battle::Battle(BattleState state) : m_State(std::move(state))
{
    RefreshAllMemory(m_State, false);
}

FactionView Battle::GetView(i32 side) const
{
    FactionView view_ = BuildView(m_State, side);
    view_.m_Events = GetViewEvents(side);
    return view_;
}

std::vector<BattleEvent> Battle::GetViewEvents(i32 side) const
{
    const i32 slot_ = FactionSlot(m_State, side);
    if (slot_ == 0)
        return BattleStateAccess::FactionEventsA(m_State);
    if (slot_ == 1)
        return BattleStateAccess::FactionEventsB(m_State);
    return {};
}

PathResult Battle::PreviewPath(i32 side, i32 unitId, Hex dest) const
{
    const UnitState* unit_ = m_State.FindUnit(unitId);
    if (unit_ == nullptr || unit_->m_Side != side)
        return PathResult{};
    return PreviewPathFrom(side, unitId, unit_->m_Hex, dest);
}

PathResult Battle::PreviewPathFrom(i32 side, i32 unitId, Hex start, Hex dest) const
{
    const UnitState* unit_ = m_State.FindUnit(unitId);
    if (unit_ == nullptr || unit_->m_Side != side)
        return PathResult{};
    UnitState predicted_ = *unit_;
    predicted_.m_Hex = start;
    return PlanPath(m_State, side, predicted_, dest);
}

OrderValidation Battle::ValidateOrders(i32 side, const OrderSet& orders) const
{
    OrderValidation result_;
    if (m_State.GetPhase() != BattlePhase::Planning)
        AddIssue(result_, "not_planning", "orders can be drafted only during planning", 0, 0);
    if (FactionSlot(m_State, side) < 0)
        AddIssue(result_, "unknown_side", "side is not a battle faction", 0, 0);
    if (orders.m_Side != side)
        AddIssue(result_, "wrong_side", "order set side does not match the submitting faction", 0,
                 0);
    if (orders.m_Turn != m_State.GetTurn())
        AddIssue(result_, "wrong_turn", "order set turn does not match the current turn", 0, 0);

    struct PredictedPose {
        Hex m_Hex{};
        Formation m_Formation = Formation::Line;
        i32 m_Facing = 0;
    };

    const FactionView view_ = BuildView(m_State, side);
    std::map<i32, i32> counts_;
    std::map<i32, PredictedPose> predicted_;
    for (const UnitOrder& order_ : orders.m_Orders) {
        const UnitState* unit_ = m_State.FindUnit(order_.m_UnitId);
        if (unit_ == nullptr) {
            AddIssue(result_, "unknown_unit", "order references an unknown unit", order_.m_UnitId,
                     0);
            continue;
        }
        if (unit_->m_Side != side) {
            AddIssue(result_, "foreign_unit", "cannot order a unit from another faction",
                     order_.m_UnitId, 0);
            continue;
        }
        counts_[order_.m_UnitId] += 1;
        if (counts_[order_.m_UnitId] > m_State.GetRules().m_MaxActionsPerUnit)
            AddIssue(result_, "too_many_actions", "unit exceeds max_actions_per_unit",
                     order_.m_UnitId, 0);

        PredictedPose& pose_ = predicted_[order_.m_UnitId];
        if (counts_[order_.m_UnitId] == 1) {
            pose_.m_Hex = unit_->m_Hex;
            pose_.m_Formation = unit_->m_Formation;
            pose_.m_Facing = unit_->m_Facing;
        }

        switch (order_.m_Kind) {
        case OrderKind::Hold:
        case OrderKind::Rally:
            break;
        case OrderKind::Face:
            if (!IsValidFacing(order_.m_Facing))
                AddIssue(result_, "invalid_facing", "facing must be 0..5", order_.m_UnitId, 0);
            else
                pose_.m_Facing = order_.m_Facing;
            break;
        case OrderKind::Form:
            if (!FormationAllowed(unit_->m_Type, order_.m_Formation))
                AddIssue(result_, "invalid_formation", "formation is not valid for this unit type",
                         order_.m_UnitId, 0);
            else
                pose_.m_Formation = order_.m_Formation;
            break;
        case OrderKind::Move: {
            const FormationRules* form_ = m_State.GetRules().FindFormation(pose_.m_Formation);
            if (form_ == nullptr || !form_->m_CanMove)
                AddIssue(result_, "cannot_move", "predicted formation cannot move", order_.m_UnitId,
                         0);
            if (!m_State.GetScenario().Contains(order_.m_Destination))
                AddIssue(result_, "invalid_hex", "move destination is outside the map",
                         order_.m_UnitId, 0);
            else if (!m_State.GetRules().IsPassable(
                         m_State.GetScenario().TerrainAt(order_.m_Destination)))
                AddIssue(result_, "impassable", "move destination is impassable", order_.m_UnitId,
                         0);
            if (!order_.m_Path.empty() &&
                !PathIsContiguous(m_State.GetScenario(), m_State.GetRules(), pose_.m_Hex,
                                  order_.m_Destination, order_.m_Path))
                AddIssue(result_, "invalid_path", "planned path is not a legal contiguous route",
                         order_.m_UnitId, 0);
            if (order_.m_FinalFacing.has_value() && !IsValidFacing(*order_.m_FinalFacing))
                AddIssue(result_, "invalid_facing", "final facing must be 0..5", order_.m_UnitId,
                         0);
            if (m_State.GetScenario().Contains(order_.m_Destination))
                pose_.m_Hex = order_.m_Destination;
            if (order_.m_FinalFacing.has_value() && IsValidFacing(*order_.m_FinalFacing))
                pose_.m_Facing = *order_.m_FinalFacing;
            break;
        }
        case OrderKind::Withdraw: {
            const FormationRules* form_ = m_State.GetRules().FindFormation(pose_.m_Formation);
            if (form_ == nullptr || !form_->m_CanMove)
                AddIssue(result_, "cannot_move", "predicted formation cannot move", order_.m_UnitId,
                         0);
            const Hex dest_ = order_.m_Destination == Hex{} && !order_.m_Path.empty()
                                  ? order_.m_Path.back()
                                  : order_.m_Destination;
            if (!order_.m_Path.empty() &&
                !PathIsContiguous(m_State.GetScenario(), m_State.GetRules(), pose_.m_Hex, dest_,
                                  order_.m_Path))
                AddIssue(result_, "invalid_path", "withdraw path is not a legal contiguous route",
                         order_.m_UnitId, 0);
            if (dest_ != Hex{})
                pose_.m_Hex = dest_;
            break;
        }
        case OrderKind::Fire:
            if (!order_.m_HoldFire) {
                const WeaponRules* weapon_ =
                    m_State.GetRules().FindWeapon(unit_->m_Type, pose_.m_Formation);
                if (weapon_ == nullptr || !CanFireWeapon(*weapon_))
                    AddIssue(result_, "cannot_fire", "predicted formation cannot fire",
                             order_.m_UnitId, 0);
                if (order_.m_TargetId == 0 || m_State.FindUnit(order_.m_TargetId) == nullptr)
                    AddIssue(result_, "unknown_target", "fire target is unknown", order_.m_UnitId,
                             0);
                else if (!view_.KnowsEnemy(order_.m_TargetId) ||
                         view_.FindVisibleEnemy(order_.m_TargetId) == nullptr)
                    AddIssue(result_, "hidden_target", "fire target is not currently visible",
                             order_.m_UnitId, 0);
            }
            break;
        case OrderKind::Charge:
            if (order_.m_TargetId == 0 || m_State.FindUnit(order_.m_TargetId) == nullptr)
                AddIssue(result_, "unknown_target", "charge target is unknown", order_.m_UnitId, 0);
            else if (!view_.KnowsEnemy(order_.m_TargetId))
                AddIssue(result_, "hidden_target", "charge target is not known to this faction",
                         order_.m_UnitId, 0);
            break;
        }
    }

    for (const BrigadeOrder& order_ : orders.m_BrigadeOrders) {
        const BrigadeState* brigade_ = FindBrigade(m_State, order_.m_BrigadeId);
        if (brigade_ == nullptr) {
            AddIssue(result_, "unknown_brigade", "order references an unknown brigade", 0,
                     order_.m_BrigadeId);
            continue;
        }
        if (brigade_->m_Side != side)
            AddIssue(result_, "foreign_brigade", "cannot order a brigade from another faction", 0,
                     order_.m_BrigadeId);
        if (!m_State.GetScenario().Contains(order_.m_Objective) &&
            order_.m_Kind != BrigadeOrderKind::HoldReserve)
            AddIssue(result_, "invalid_hex", "brigade objective is outside the map", 0,
                     order_.m_BrigadeId);
    }

    result_.m_Ok = result_.m_Issues.empty();
    return result_;
}

OrderValidation Battle::SetDraftOrders(const OrderSet& orders)
{
    OrderValidation result_ = ValidateOrders(orders.m_Side, orders);
    if (!result_.m_Ok)
        return result_;
    const i32 slot_ = FactionSlot(m_State, orders.m_Side);
    if (slot_ < 0) {
        AddIssue(result_, "unknown_side", "side is not a battle faction", 0, 0);
        result_.m_Ok = false;
        return result_;
    }
    if (CommittedFor(m_State, slot_)) {
        AddIssue(result_, "already_committed", "cannot edit orders after commit", 0, 0);
        result_.m_Ok = false;
        return result_;
    }
    DraftFor(m_State, slot_) = orders;
    HasDraftFor(m_State, slot_) = true;
    return result_;
}

const OrderSet* Battle::GetDraftOrders(i32 side) const
{
    const i32 slot_ = FactionSlot(m_State, side);
    if (slot_ < 0 || !HasDraftFor(m_State, slot_))
        return nullptr;
    return &DraftFor(m_State, slot_);
}

bool Battle::CommitSide(i32 side)
{
    if (m_State.GetPhase() != BattlePhase::Planning)
        return false;
    const i32 slot_ = FactionSlot(m_State, side);
    if (slot_ < 0 || CommittedFor(m_State, slot_))
        return false;
    if (HasDraftFor(m_State, slot_)) {
        const OrderValidation check_ = ValidateOrders(side, DraftFor(m_State, slot_));
        if (!check_.m_Ok)
            return false;
    }
    CommittedFor(m_State, slot_) = true;
    if (!BothCommitted())
        return true;

    const std::vector<i32> ids_ = SortedFactionIds(m_State);
    const OrderSet* draftA_ = HasDraftFor(m_State, 0) ? &DraftFor(m_State, 0) : nullptr;
    const OrderSet* draftB_ = HasDraftFor(m_State, 1) ? &DraftFor(m_State, 1) : nullptr;
    for (UnitState& unit_ : m_State.m_Units) {
        const OrderSet* draft_ = nullptr;
        if (!ids_.empty() && unit_.m_Side == ids_[0])
            draft_ = draftA_;
        else if (ids_.size() > 1 && unit_.m_Side == ids_[1])
            draft_ = draftB_;
        const ActionKind priorAction_ = unit_.m_Action;
        const i32 priorProgress_ = unit_.m_ActionProgress;
        const i32 priorDuration_ = unit_.m_ActionDuration;
        const std::vector<Hex> priorPath_ = unit_.m_Path;
        const i32 priorPathIndex_ = unit_.m_PathIndex;
        const std::optional<i32> priorFacing_ = unit_.m_FinalFacing;
        const i32 priorCharge_ = unit_.m_ChargeTarget;
        const Formation priorForm_ = unit_.m_FormTarget;
        const i32 priorFace_ = unit_.m_FaceTarget;
        AssignQueue(unit_, draft_);
        const Hex priorDest_ = priorPath_.empty() ? Hex{} : priorPath_.back();
        const bool sameMoveDest_ =
            !unit_.m_Orders.empty() && (unit_.m_Orders.front().m_Destination == priorDest_ ||
                                        (unit_.m_Orders.front().m_Kind == OrderKind::Withdraw &&
                                         unit_.m_Orders.front().m_Destination == Hex{}));
        const bool continueMove_ =
            (priorAction_ == ActionKind::Move || priorAction_ == ActionKind::Rotate) &&
            !unit_.m_Orders.empty() &&
            (unit_.m_Orders.front().m_Kind == OrderKind::Move ||
             unit_.m_Orders.front().m_Kind == OrderKind::Withdraw) &&
            !priorPath_.empty() && sameMoveDest_;
        const bool continueForm_ = priorAction_ == ActionKind::Form && !unit_.m_Orders.empty() &&
                                   unit_.m_Orders.front().m_Kind == OrderKind::Form &&
                                   unit_.m_Orders.front().m_Formation == priorForm_;
        const bool continueCharge_ = priorAction_ == ActionKind::Charge &&
                                     !unit_.m_Orders.empty() &&
                                     unit_.m_Orders.front().m_Kind == OrderKind::Charge &&
                                     unit_.m_Orders.front().m_TargetId == priorCharge_;
        const bool continueRally_ = priorAction_ == ActionKind::Rally && !unit_.m_Orders.empty() &&
                                    unit_.m_Orders.front().m_Kind == OrderKind::Rally;
        if (continueMove_ || continueForm_ || continueCharge_ || continueRally_ || unit_.m_Routed) {
            unit_.m_Action = priorAction_;
            unit_.m_ActionProgress = priorProgress_;
            unit_.m_ActionDuration = priorDuration_;
            unit_.m_Path = priorPath_;
            unit_.m_PathIndex = priorPathIndex_;
            unit_.m_FinalFacing = priorFacing_;
            unit_.m_ChargeTarget = priorCharge_;
            unit_.m_FormTarget = priorForm_;
            unit_.m_FaceTarget = priorFace_;
        } else {
            ClearAction(unit_);
            unit_.m_Path.clear();
            unit_.m_PathIndex = 0;
        }
    }
    if (draftA_ != nullptr) {
        for (const BrigadeOrder& order_ : draftA_->m_BrigadeOrders) {
            BrigadeState* brigade_ = FindBrigadeMutable(m_State, order_.m_BrigadeId);
            if (brigade_ != nullptr)
                brigade_->m_Order = order_;
        }
    }
    if (draftB_ != nullptr) {
        for (const BrigadeOrder& order_ : draftB_->m_BrigadeOrders) {
            BrigadeState* brigade_ = FindBrigadeMutable(m_State, order_.m_BrigadeId);
            if (brigade_ != nullptr)
                brigade_->m_Order = order_;
        }
    }

    CommittedTurn recorded_;
    recorded_.m_Turn = m_State.m_Turn;
    for (const i32 factionId_ : ids_) {
        const i32 factionSlot_ = FactionSlot(m_State, factionId_);
        OrderSet frozen_;
        frozen_.m_Side = factionId_;
        frozen_.m_Turn = m_State.m_Turn;
        if (factionSlot_ >= 0 && HasDraftFor(m_State, factionSlot_))
            frozen_ = DraftFor(m_State, factionSlot_);
        std::stable_sort(
            frozen_.m_Orders.begin(), frozen_.m_Orders.end(),
            [](const UnitOrder& a, const UnitOrder& b) { return a.m_UnitId < b.m_UnitId; });
        std::stable_sort(frozen_.m_BrigadeOrders.begin(), frozen_.m_BrigadeOrders.end(),
                         [](const BrigadeOrder& a, const BrigadeOrder& b) {
                             return a.m_BrigadeId < b.m_BrigadeId;
                         });
        recorded_.m_Sides.push_back(frozen_);
    }
    m_State.m_CommittedTurns.push_back(recorded_);

    m_State.m_Phase = BattlePhase::Resolving;
    m_State.m_Tick = 0;
    std::vector<BattleEvent> started_;
    Emit(m_State, started_, EventKind::OrdersCommitted, 0, 0, Hex{}, "both_committed");
    return true;
}

bool Battle::BothCommitted() const
{
    const std::vector<i32> ids_ = SortedFactionIds(m_State);
    if (ids_.size() < 2)
        return CommittedFor(m_State, 0);
    return CommittedFor(m_State, 0) && CommittedFor(m_State, 1);
}

std::vector<BattleEvent> Battle::StepTick()
{
    std::vector<BattleEvent> tickEvents_;
    if (m_State.m_Phase != BattlePhase::Resolving)
        return tickEvents_;

    m_State.m_Tick += 1;
    Emit(m_State, tickEvents_, EventKind::TickStarted, 0, 0, Hex{}, "");

    const std::map<HexKey, i32> occupancy_ = TickStartOccupancy(m_State);

    for (UnitState& unit_ : m_State.m_Units) {
        if (!IsActive(unit_))
            continue;
        if (unit_.m_ReloadCooldown > 0)
            unit_.m_ReloadCooldown -= 1;
        if (unit_.m_Routed && unit_.m_Action != ActionKind::Move &&
            unit_.m_Action != ActionKind::Rotate)
            ClearAction(unit_);
        if (unit_.m_Action == ActionKind::None)
            StartOrder(unit_, m_State, tickEvents_);
        if (unit_.m_Action == ActionKind::Move || unit_.m_Action == ActionKind::Rotate ||
            unit_.m_Action == ActionKind::Form || unit_.m_Action == ActionKind::Charge)
            unit_.m_ActionProgress += 1;
    }

    struct Intent {
        i32 m_UnitId = 0;
        Hex m_Dest{};
    };
    std::vector<Intent> intents_;
    for (const UnitState& unit_ : m_State.GetUnits()) {
        if (!IsActive(unit_) || unit_.m_Action != ActionKind::Move)
            continue;
        if (unit_.m_ActionProgress < unit_.m_ActionDuration)
            continue;
        Hex next_{};
        if (!NextPathHex(unit_, next_))
            continue;
        intents_.push_back(Intent{unit_.m_Id, next_});
    }
    std::sort(intents_.begin(), intents_.end(), [](const Intent& a, const Intent& b) {
        if (a.m_Dest.m_Q != b.m_Dest.m_Q)
            return a.m_Dest.m_Q < b.m_Dest.m_Q;
        if (a.m_Dest.m_R != b.m_Dest.m_R)
            return a.m_Dest.m_R < b.m_Dest.m_R;
        return a.m_UnitId < b.m_UnitId;
    });

    std::map<HexKey, std::vector<i32>> groups_;
    for (const Intent& intent_ : intents_)
        groups_[KeyOf(intent_.m_Dest)].push_back(intent_.m_UnitId);

    std::vector<i32> accepted_;
    std::vector<i32> blocked_;
    for (const auto& group_ : groups_) {
        const Hex dest_{group_.first.m_Q, group_.first.m_R};
        const bool occupied_ = occupancy_.find(group_.first) != occupancy_.end();
        const bool conflict_ = group_.second.size() > 1;
        if (conflict_)
            Emit(m_State, tickEvents_, EventKind::Conflict, group_.second.front(),
                 group_.second.back(), dest_, "same_destination");
        if (occupied_ || conflict_) {
            for (const i32 id_ : group_.second)
                blocked_.push_back(id_);
        } else {
            accepted_.push_back(group_.second.front());
        }
    }
    std::sort(accepted_.begin(), accepted_.end());
    std::sort(blocked_.begin(), blocked_.end());

    for (const i32 id_ : accepted_) {
        UnitState* unit_ = FindMutable(m_State, id_);
        if (unit_ == nullptr)
            continue;
        Hex next_{};
        if (!NextPathHex(*unit_, next_))
            continue;
        const std::optional<i32> dir_ = DirectionToNeighbor(unit_->m_Hex, next_);
        unit_->m_Hex = next_;
        unit_->m_PathIndex += 1;
        if (dir_.has_value())
            unit_->m_Facing = *dir_;
        unit_->m_Fatigue += m_State.GetRules().m_Recovery.m_FatiguePerMove;
        if (unit_->m_Fatigue > 100)
            unit_->m_Fatigue = 100;
        unit_->m_ConsecutiveBlocks = 0;
        unit_->m_Stalled = false;
        Emit(m_State, tickEvents_, EventKind::MoveAccepted, unit_->m_Id, 0, unit_->m_Hex, "");
        if (unit_->m_PathIndex + 1 >= static_cast<i32>(unit_->m_Path.size())) {
            if (unit_->m_FinalFacing.has_value() && unit_->m_Facing != *unit_->m_FinalFacing) {
                const i32 face_ = *unit_->m_FinalFacing;
                CompleteFrontOrder(*unit_);
                BeginRotate(*unit_, face_, m_State.GetRules());
            } else {
                CompleteFrontOrder(*unit_);
                Emit(m_State, tickEvents_, EventKind::ActionCompleted, unit_->m_Id, 0, unit_->m_Hex,
                     "move");
            }
        } else {
            StartHexMove(*unit_, m_State);
        }
    }

    for (const i32 id_ : blocked_) {
        UnitState* unit_ = FindMutable(m_State, id_);
        if (unit_ == nullptr)
            continue;
        unit_->m_ConsecutiveBlocks += 1;
        Emit(m_State, tickEvents_, EventKind::MoveBlocked, unit_->m_Id, 0, unit_->m_Hex, "blocked");
        if (unit_->m_ConsecutiveBlocks >= m_State.GetRules().m_StallAfterBlocks &&
            !unit_->m_Stalled) {
            unit_->m_Stalled = true;
            Emit(m_State, tickEvents_, EventKind::Stalled, unit_->m_Id, 0, unit_->m_Hex, "stalled");
        }
    }

    for (UnitState& unit_ : m_State.m_Units) {
        if (!IsActive(unit_))
            continue;
        if (unit_.m_Action == ActionKind::Rotate &&
            unit_.m_ActionProgress >= unit_.m_ActionDuration) {
            unit_.m_Facing = unit_.m_FaceTarget;
            Emit(m_State, tickEvents_, EventKind::FacingChanged, unit_.m_Id, 0, unit_.m_Hex, "");
            const bool continuingMove_ = !unit_.m_Path.empty();
            const bool faceOrder_ =
                !unit_.m_Orders.empty() && unit_.m_Orders.front().m_Kind == OrderKind::Face;
            ClearAction(unit_);
            if (faceOrder_ && !continuingMove_) {
                CompleteFrontOrder(unit_);
                Emit(m_State, tickEvents_, EventKind::ActionCompleted, unit_.m_Id, 0, unit_.m_Hex,
                     "face");
            } else if (continuingMove_) {
                StartHexMove(unit_, m_State);
            }
        }
        if (unit_.m_Action == ActionKind::Form &&
            unit_.m_ActionProgress >= unit_.m_ActionDuration) {
            unit_.m_Formation = unit_.m_FormTarget;
            Emit(m_State, tickEvents_, EventKind::FormationChanged, unit_.m_Id, 0, unit_.m_Hex,
                 FormationName(unit_.m_Formation));
            CompleteFrontOrder(unit_);
            Emit(m_State, tickEvents_, EventKind::ActionCompleted, unit_.m_Id, 0, unit_.m_Hex,
                 "form");
        }
    }

    RefreshAllMemory(m_State, false);
    Emit(m_State, tickEvents_, EventKind::VisibilityUpdated, 0, 0, Hex{}, "");

    ResolveCombat(m_State, tickEvents_);
    ResolveMoraleAndRecovery(m_State, tickEvents_);
    RefreshAllMemory(m_State, false);

    Emit(m_State, tickEvents_, EventKind::TickEnded, 0, 0, Hex{}, "");

    const bool turnBoundary_ = m_State.m_Tick >= m_State.GetRules().m_TicksPerTurn;
    EvaluateBattleEnd(m_State, tickEvents_, turnBoundary_);
    if (m_State.m_Phase == BattlePhase::Finished)
        return tickEvents_;

    if (turnBoundary_) {
        for (UnitState& unit_ : m_State.m_Units) {
            if (unit_.m_Routed &&
                unit_.m_Morale >= m_State.GetRules().m_Recovery.m_RallyReturnMin &&
                unit_.m_Cohesion >= m_State.GetRules().m_Recovery.m_RallyReturnMin) {
                unit_.m_Routed = false;
                Emit(m_State, tickEvents_, EventKind::Rallied, unit_.m_Id, 0, unit_.m_Hex,
                     "returned");
            }
            PersistStanding(unit_);
        }
        m_State.m_Phase = BattlePhase::Planning;
        m_State.m_Turn += 1;
        m_State.m_Tick = 0;
        m_State.m_HasDraftA = false;
        m_State.m_HasDraftB = false;
        m_State.m_CommittedA = false;
        m_State.m_CommittedB = false;
        m_State.m_DraftA = OrderSet{};
        m_State.m_DraftB = OrderSet{};
        RefreshAllMemory(m_State, true);
        Emit(m_State, tickEvents_, EventKind::PlanningStarted, 0, 0, Hex{}, "");
    }
    return tickEvents_;
}

void Battle::RunUntilPlanningOrEnd()
{
    while (m_State.m_Phase == BattlePhase::Resolving) {
        const std::vector<BattleEvent> ignored_ = StepTick();
        (void)ignored_;
    }
}

void HashOrder(HashWriter& writer, const UnitOrder& order)
{
    writer.I32(order.m_UnitId);
    writer.I32(static_cast<i32>(order.m_Kind));
    writer.I32(order.m_Destination.m_Q);
    writer.I32(order.m_Destination.m_R);
    writer.I32(static_cast<i32>(order.m_Path.size()));
    for (const Hex hex_ : order.m_Path) {
        writer.I32(hex_.m_Q);
        writer.I32(hex_.m_R);
    }
    writer.Bool(order.m_FinalFacing.has_value());
    writer.I32(order.m_FinalFacing.value_or(0));
    writer.I32(order.m_Facing);
    writer.I32(static_cast<i32>(order.m_Formation));
    writer.I32(order.m_TargetId);
    writer.Bool(order.m_HoldFire);
}

void HashOrderSet(HashWriter& writer, const OrderSet& orders)
{
    writer.I32(orders.m_Side);
    writer.I32(orders.m_Turn);
    writer.I32(orders.m_Revision);
    std::vector<UnitOrder> unitOrders_ = orders.m_Orders;
    std::stable_sort(
        unitOrders_.begin(), unitOrders_.end(),
        [](const UnitOrder& a, const UnitOrder& b) { return a.m_UnitId < b.m_UnitId; });
    writer.I32(static_cast<i32>(unitOrders_.size()));
    for (const UnitOrder& order_ : unitOrders_)
        HashOrder(writer, order_);
    std::vector<BrigadeOrder> brigadeOrders_ = orders.m_BrigadeOrders;
    std::stable_sort(
        brigadeOrders_.begin(), brigadeOrders_.end(),
        [](const BrigadeOrder& a, const BrigadeOrder& b) { return a.m_BrigadeId < b.m_BrigadeId; });
    writer.I32(static_cast<i32>(brigadeOrders_.size()));
    for (const BrigadeOrder& order_ : brigadeOrders_) {
        writer.I32(order_.m_BrigadeId);
        writer.I32(static_cast<i32>(order_.m_Kind));
        writer.I32(order_.m_Objective.m_Q);
        writer.I32(order_.m_Objective.m_R);
    }
}

void HashHexList(HashWriter& writer, const std::vector<Hex>& hexes)
{
    writer.I32(static_cast<i32>(hexes.size()));
    for (const Hex hex_ : hexes) {
        writer.I32(hex_.m_Q);
        writer.I32(hex_.m_R);
    }
    writer.Text("end_hexes");
}

void HashEvents(HashWriter& writer, const std::vector<BattleEvent>& events)
{
    writer.I32(static_cast<i32>(events.size()));
    for (const BattleEvent& event_ : events) {
        writer.I32(static_cast<i32>(event_.m_Kind));
        writer.I32(event_.m_Turn);
        writer.I32(event_.m_Tick);
        writer.I32(event_.m_UnitId);
        writer.I32(event_.m_OtherId);
        writer.I32(event_.m_Hex.m_Q);
        writer.I32(event_.m_Hex.m_R);
        writer.Text(event_.m_Code);
        writer.I32(event_.m_Amount);
    }
    writer.Text("end_events");
}

void HashMemory(HashWriter& writer, const std::vector<RememberedContact>& memory)
{
    std::vector<RememberedContact> rows_ = memory;
    std::sort(
        rows_.begin(), rows_.end(),
        [](const RememberedContact& a, const RememberedContact& b) { return a.m_Id < b.m_Id; });
    writer.I32(static_cast<i32>(rows_.size()));
    for (const RememberedContact& contact_ : rows_) {
        writer.I32(contact_.m_Id);
        writer.I32(contact_.m_Side);
        writer.I32(static_cast<i32>(contact_.m_Type));
        writer.I32(contact_.m_LastHex.m_Q);
        writer.I32(contact_.m_LastHex.m_R);
        writer.I32(contact_.m_AgeTurns);
    }
    writer.Text("end_memory");
}

ContentHash Battle::CanonicalHash() const
{
    HashWriter writer_;
    writer_.Text("battle");
    writer_.I32(m_State.m_Turn);
    writer_.I32(m_State.m_Tick);
    writer_.I32(static_cast<i32>(m_State.m_Phase));
    writer_.U64(m_State.m_Seed);
    writer_.U64(m_State.m_RngState);
    writer_.Text(m_State.m_RulesId);
    writer_.Text(m_State.m_ScenarioId);
    writer_.U64(m_State.m_RulesHash);
    writer_.U64(m_State.m_ScenarioHash);
    writer_.I32(m_State.m_Objective.m_Hex.m_Q);
    writer_.I32(m_State.m_Objective.m_Hex.m_R);
    writer_.I32(m_State.m_Objective.m_HoldTurns);
    HashOrderSet(writer_, m_State.m_DraftA);
    HashOrderSet(writer_, m_State.m_DraftB);
    writer_.Bool(m_State.m_HasDraftA);
    writer_.Bool(m_State.m_HasDraftB);
    writer_.Bool(m_State.m_CommittedA);
    writer_.Bool(m_State.m_CommittedB);
    writer_.I32(static_cast<i32>(m_State.m_CommittedTurns.size()));
    for (const CommittedTurn& turn_ : m_State.m_CommittedTurns) {
        writer_.I32(turn_.m_Turn);
        writer_.I32(static_cast<i32>(turn_.m_Sides.size()));
        for (const OrderSet& orders_ : turn_.m_Sides)
            HashOrderSet(writer_, orders_);
        writer_.Text("end_turn");
    }
    writer_.Text("end_committed");
    std::vector<UnitState> units_ = m_State.m_Units;
    std::sort(units_.begin(), units_.end(),
              [](const UnitState& a, const UnitState& b) { return a.m_Id < b.m_Id; });
    writer_.I32(static_cast<i32>(units_.size()));
    for (const UnitState& unit_ : units_) {
        writer_.I32(unit_.m_Id);
        writer_.I32(unit_.m_Side);
        writer_.I32(unit_.m_Brigade);
        writer_.I32(static_cast<i32>(unit_.m_Type));
        writer_.I32(unit_.m_Hex.m_Q);
        writer_.I32(unit_.m_Hex.m_R);
        writer_.I32(unit_.m_Facing);
        writer_.I32(static_cast<i32>(unit_.m_Formation));
        writer_.I32(static_cast<i32>(unit_.m_Action));
        writer_.I32(unit_.m_ActionProgress);
        writer_.I32(unit_.m_ActionDuration);
        writer_.I32(unit_.m_FaceTarget);
        writer_.I32(static_cast<i32>(unit_.m_FormTarget));
        writer_.I32(unit_.m_Fatigue);
        writer_.I32(unit_.m_Strength);
        writer_.I32(unit_.m_Morale);
        writer_.I32(unit_.m_Cohesion);
        writer_.I32(unit_.m_Experience);
        writer_.I32(unit_.m_Discipline);
        writer_.I32(unit_.m_Ammo);
        writer_.I32(unit_.m_ReloadCooldown);
        writer_.I32(unit_.m_Leadership);
        writer_.Bool(unit_.m_Routed);
        writer_.Bool(unit_.m_Destroyed);
        writer_.Bool(unit_.m_Surrendered);
        writer_.Bool(unit_.m_Withdrawn);
        writer_.I32(unit_.m_ConsecutiveBlocks);
        writer_.Bool(unit_.m_Stalled);
        writer_.I32(unit_.m_PathIndex);
        HashHexList(writer_, unit_.m_Path);
        writer_.Bool(unit_.m_FinalFacing.has_value());
        writer_.I32(unit_.m_FinalFacing.value_or(0));
        writer_.I32(static_cast<i32>(unit_.m_Orders.size()));
        for (const UnitOrder& order_ : unit_.m_Orders)
            HashOrder(writer_, order_);
        writer_.Text("end_orders");
        writer_.I32(static_cast<i32>(unit_.m_Standing.size()));
        for (const UnitOrder& order_ : unit_.m_Standing)
            HashOrder(writer_, order_);
        writer_.Text("end_standing");
        writer_.I32(unit_.m_InitialStrength);
        writer_.I32(unit_.m_OutOfFight);
        writer_.I32(unit_.m_AmmoSpent);
        writer_.I32(unit_.m_ChargeTarget);
        writer_.Bool(unit_.m_IncomingFire);
        writer_.Text("end_unit");
    }
    writer_.Text("end_units");
    std::vector<BrigadeState> brigades_ = m_State.m_Brigades;
    std::sort(brigades_.begin(), brigades_.end(),
              [](const BrigadeState& a, const BrigadeState& b) { return a.m_Id < b.m_Id; });
    writer_.I32(static_cast<i32>(brigades_.size()));
    for (const BrigadeState& brigade_ : brigades_) {
        writer_.I32(brigade_.m_Id);
        writer_.I32(brigade_.m_Side);
        writer_.I32(brigade_.m_CommanderRating);
        writer_.I32(brigade_.m_Objective.m_Q);
        writer_.I32(brigade_.m_Objective.m_R);
        writer_.Text(brigade_.m_Stance);
        writer_.I32(brigade_.m_Order.m_BrigadeId);
        writer_.I32(static_cast<i32>(brigade_.m_Order.m_Kind));
        writer_.I32(brigade_.m_Order.m_Objective.m_Q);
        writer_.I32(brigade_.m_Order.m_Objective.m_R);
        writer_.I32(static_cast<i32>(brigade_.m_Members.size()));
        for (const i32 member_ : brigade_.m_Members)
            writer_.I32(member_);
        writer_.Text("end_brigade");
    }
    writer_.Text("end_brigades");
    HashEvents(writer_, m_State.m_Events);
    writer_.I32(static_cast<i32>(m_State.m_Outcome.m_Result));
    writer_.I32(m_State.m_Outcome.m_WinnerSide);
    writer_.Text(m_State.m_Outcome.m_Reason);
    writer_.I32(m_State.m_ObjectiveHolder);
    writer_.I32(m_State.m_ObjectiveHoldTurns);
    writer_.I32(m_State.m_BrokenTicksA);
    writer_.I32(m_State.m_BrokenTicksB);
    writer_.I32(static_cast<i32>(m_State.m_InitialStrength.size()));
    for (const i32 value_ : m_State.m_InitialStrength)
        writer_.I32(value_);
    writer_.Text("end_initial_strength");
    writer_.I32(static_cast<i32>(m_State.m_InitialAmmo.size()));
    for (const i32 value_ : m_State.m_InitialAmmo)
        writer_.I32(value_);
    writer_.Text("end_initial_ammo");
    HashMemory(writer_, m_State.m_MemoryA);
    HashMemory(writer_, m_State.m_MemoryB);
    HashEvents(writer_, m_State.m_FactionEventsA);
    HashEvents(writer_, m_State.m_FactionEventsB);
    return writer_.Finish();
}

BattleReport Battle::GetReport() const
{
    return BuildBattleReport(m_State);
}

BattleLoadResult Battle::StartSynthetic()
{
    return LoadSyntheticBattlefield();
}

BattleLoadResult StartBattle(const RulesProfile& rules, const Scenario& scenario)
{
    return CreateInitialBattleState(rules, scenario);
}

} // namespace NationUnborn
