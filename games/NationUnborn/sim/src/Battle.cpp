#include "NationUnborn/Battle.h"

#include "NationUnborn/Hex.h"
#include "NationUnborn/Movement.h"

#include <algorithm>
#include <map>
#include <utility>

namespace NationUnborn {

struct BattleStateAccess {
    static std::vector<UnitState>& Units(BattleState& state) { return state.m_Units; }
    static const std::vector<UnitState>& Units(const BattleState& state) { return state.m_Units; }
    static std::vector<BrigadeState>& Brigades(BattleState& state) { return state.m_Brigades; }
    static std::vector<BattleEvent>& Events(BattleState& state) { return state.m_Events; }
    static i32& Turn(BattleState& state) { return state.m_Turn; }
    static i32& Tick(BattleState& state) { return state.m_Tick; }
    static BattlePhase& Phase(BattleState& state) { return state.m_Phase; }
    static OrderSet& DraftA(BattleState& state) { return state.m_DraftA; }
    static OrderSet& DraftB(BattleState& state) { return state.m_DraftB; }
    static const OrderSet& DraftA(const BattleState& state) { return state.m_DraftA; }
    static const OrderSet& DraftB(const BattleState& state) { return state.m_DraftB; }
    static bool& HasDraftA(BattleState& state) { return state.m_HasDraftA; }
    static bool& HasDraftB(BattleState& state) { return state.m_HasDraftB; }
    static bool HasDraftA(const BattleState& state) { return state.m_HasDraftA; }
    static bool HasDraftB(const BattleState& state) { return state.m_HasDraftB; }
    static bool& CommittedA(BattleState& state) { return state.m_CommittedA; }
    static bool& CommittedB(BattleState& state) { return state.m_CommittedB; }
    static bool CommittedA(const BattleState& state) { return state.m_CommittedA; }
    static bool CommittedB(const BattleState& state) { return state.m_CommittedB; }
    static std::vector<RememberedContact>& MemoryA(BattleState& state) { return state.m_MemoryA; }
    static std::vector<RememberedContact>& MemoryB(BattleState& state) { return state.m_MemoryB; }
    static const std::vector<RememberedContact>& MemoryA(const BattleState& state)
    {
        return state.m_MemoryA;
    }
    static const std::vector<RememberedContact>& MemoryB(const BattleState& state)
    {
        return state.m_MemoryB;
    }
    static u64 Seed(const BattleState& state) { return state.m_Seed; }
    static u64 RngState(const BattleState& state) { return state.m_RngState; }
    static ContentHash RulesHash(const BattleState& state) { return state.m_RulesHash; }
    static ContentHash ScenarioHash(const BattleState& state) { return state.m_ScenarioHash; }
};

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

void Emit(BattleState& state, std::vector<BattleEvent>& tickEvents, EventKind kind, i32 unitId,
          i32 otherId, Hex hex, const std::string& code)
{
    BattleEvent event_;
    event_.m_Kind = kind;
    event_.m_Turn = BattleStateAccess::Turn(state);
    event_.m_Tick = BattleStateAccess::Tick(state);
    event_.m_UnitId = unitId;
    event_.m_OtherId = otherId;
    event_.m_Hex = hex;
    event_.m_Code = code;
    BattleStateAccess::Events(state).push_back(event_);
    tickEvents.push_back(event_);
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
            own_.m_Stalled = unit_.m_Stalled;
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

void PersistStanding(UnitState& unit)
{
    unit.m_Standing.clear();
    for (const UnitOrder& order_ : unit.m_Orders) {
        if (order_.m_Kind == OrderKind::Move || order_.m_Kind == OrderKind::Withdraw)
            unit.m_Standing.push_back(order_);
    }
    if (unit.m_Standing.empty()) {
        UnitOrder hold_;
        hold_.m_UnitId = unit.m_Id;
        hold_.m_Kind = OrderKind::Hold;
        unit.m_Standing.push_back(hold_);
    }
    unit.m_Orders.clear();
    ClearAction(unit);
    unit.m_Path.clear();
    unit.m_PathIndex = 0;
    unit.m_ConsecutiveBlocks = 0;
    unit.m_Stalled = false;
    unit.m_FinalFacing.reset();
}

bool StartOrder(UnitState& unit, BattleState& state, std::vector<BattleEvent>& tickEvents)
{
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
        unit.m_ActionDuration = 0;
        Emit(state, tickEvents, EventKind::ActionStarted, unit.m_Id, order_.m_TargetId, unit.m_Hex,
             "charge");
        return true;
    case OrderKind::Rally:
        unit.m_Action = ActionKind::Rally;
        unit.m_ActionProgress = 0;
        unit.m_ActionDuration = 0;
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
    ClearAction(unit);
}

} // namespace

Battle::Battle(BattleState state) : m_State(std::move(state))
{
    RefreshAllMemory(m_State, false);
}

FactionView Battle::GetView(i32 side) const
{
    return BuildView(m_State, side);
}

PathResult Battle::PreviewPath(i32 side, i32 unitId, Hex dest) const
{
    const UnitState* unit_ = m_State.FindUnit(unitId);
    if (unit_ == nullptr || unit_->m_Side != side)
        return PathResult{};
    return PlanPath(m_State, side, *unit_, dest);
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

    const FactionView view_ = BuildView(m_State, side);
    std::map<i32, i32> counts_;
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

        switch (order_.m_Kind) {
        case OrderKind::Hold:
        case OrderKind::Rally:
            break;
        case OrderKind::Face:
            if (!IsValidFacing(order_.m_Facing))
                AddIssue(result_, "invalid_facing", "facing must be 0..5", order_.m_UnitId, 0);
            break;
        case OrderKind::Form:
            if (!FormationAllowed(unit_->m_Type, order_.m_Formation))
                AddIssue(result_, "invalid_formation", "formation is not valid for this unit type",
                         order_.m_UnitId, 0);
            break;
        case OrderKind::Move: {
            const FormationRules* form_ = m_State.GetRules().FindFormation(unit_->m_Formation);
            if (form_ == nullptr || !form_->m_CanMove)
                AddIssue(result_, "cannot_move", "current formation cannot move", order_.m_UnitId,
                         0);
            if (!m_State.GetScenario().Contains(order_.m_Destination))
                AddIssue(result_, "invalid_hex", "move destination is outside the map",
                         order_.m_UnitId, 0);
            else if (!m_State.GetRules().IsPassable(
                         m_State.GetScenario().TerrainAt(order_.m_Destination)))
                AddIssue(result_, "impassable", "move destination is impassable", order_.m_UnitId,
                         0);
            if (!order_.m_Path.empty() &&
                !PathIsContiguous(m_State.GetScenario(), m_State.GetRules(), unit_->m_Hex,
                                  order_.m_Destination, order_.m_Path))
                AddIssue(result_, "invalid_path", "planned path is not a legal contiguous route",
                         order_.m_UnitId, 0);
            if (order_.m_FinalFacing.has_value() && !IsValidFacing(*order_.m_FinalFacing))
                AddIssue(result_, "invalid_facing", "final facing must be 0..5", order_.m_UnitId,
                         0);
            break;
        }
        case OrderKind::Withdraw:
            if (!order_.m_Path.empty() &&
                !PathIsContiguous(m_State.GetScenario(), m_State.GetRules(), unit_->m_Hex,
                                  order_.m_Destination == Hex{} ? order_.m_Path.back()
                                                                : order_.m_Destination,
                                  order_.m_Path))
                AddIssue(result_, "invalid_path", "withdraw path is not a legal contiguous route",
                         order_.m_UnitId, 0);
            break;
        case OrderKind::Fire:
            if (!order_.m_HoldFire) {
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
        AssignQueue(unit_, draft_);
        ClearAction(unit_);
        unit_.m_Path.clear();
        unit_.m_PathIndex = 0;
        unit_.m_ConsecutiveBlocks = 0;
        unit_.m_Stalled = false;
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
        if (unit_.m_Action == ActionKind::None)
            StartOrder(unit_, m_State, tickEvents_);
        if (unit_.m_Action == ActionKind::Move || unit_.m_Action == ActionKind::Rotate ||
            unit_.m_Action == ActionKind::Form)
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
    Emit(m_State, tickEvents_, EventKind::TickEnded, 0, 0, Hex{}, "");

    if (m_State.m_Tick >= m_State.GetRules().m_TicksPerTurn) {
        for (UnitState& unit_ : m_State.m_Units)
            PersistStanding(unit_);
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

ContentHash Battle::CanonicalHash() const
{
    HashWriter writer_;
    writer_.Text("battle");
    writer_.I32(m_State.m_Turn);
    writer_.I32(m_State.m_Tick);
    writer_.I32(static_cast<i32>(m_State.m_Phase));
    writer_.U64(m_State.m_Seed);
    writer_.U64(m_State.m_RngState);
    writer_.U64(m_State.m_RulesHash);
    writer_.U64(m_State.m_ScenarioHash);
    for (const UnitState& unit_ : m_State.m_Units) {
        writer_.I32(unit_.m_Id);
        writer_.I32(unit_.m_Side);
        writer_.I32(unit_.m_Hex.m_Q);
        writer_.I32(unit_.m_Hex.m_R);
        writer_.I32(unit_.m_Facing);
        writer_.I32(static_cast<i32>(unit_.m_Formation));
        writer_.I32(static_cast<i32>(unit_.m_Action));
        writer_.I32(unit_.m_ActionProgress);
        writer_.I32(unit_.m_Fatigue);
        writer_.I32(unit_.m_ConsecutiveBlocks);
        writer_.Bool(unit_.m_Stalled);
        writer_.I32(unit_.m_PathIndex);
        for (const Hex hex_ : unit_.m_Path) {
            writer_.I32(hex_.m_Q);
            writer_.I32(hex_.m_R);
        }
    }
    writer_.I32(static_cast<i32>(m_State.m_Events.size()));
    for (const BattleEvent& event_ : m_State.m_Events) {
        writer_.I32(static_cast<i32>(event_.m_Kind));
        writer_.I32(event_.m_Turn);
        writer_.I32(event_.m_Tick);
        writer_.I32(event_.m_UnitId);
        writer_.I32(event_.m_Hex.m_Q);
        writer_.I32(event_.m_Hex.m_R);
        writer_.Text(event_.m_Code);
    }
    return writer_.Finish();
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
