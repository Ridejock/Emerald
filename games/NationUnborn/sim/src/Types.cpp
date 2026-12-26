#include "NationUnborn/Types.h"

#include <cstring>

namespace NationUnborn {

const char* TerrainName(Terrain terrain)
{
    switch (terrain) {
    case Terrain::Road:
        return "road";
    case Terrain::Open:
        return "open";
    case Terrain::Woods:
        return "woods";
    case Terrain::Hill:
        return "hill";
    case Terrain::Water:
        return "water";
    }
    return "";
}

const char* UnitTypeName(UnitType type)
{
    switch (type) {
    case UnitType::Infantry:
        return "infantry";
    case UnitType::Artillery:
        return "artillery";
    }
    return "";
}

const char* FormationName(Formation formation)
{
    switch (formation) {
    case Formation::Line:
        return "line";
    case Formation::Column:
        return "column";
    case Formation::Limbered:
        return "limbered";
    case Formation::Deployed:
        return "deployed";
    }
    return "";
}

const char* MapEdgeName(MapEdge edge)
{
    switch (edge) {
    case MapEdge::West:
        return "west";
    case MapEdge::East:
        return "east";
    case MapEdge::North:
        return "north";
    case MapEdge::South:
        return "south";
    }
    return "";
}

const char* OrderKindName(OrderKind kind)
{
    switch (kind) {
    case OrderKind::Hold:
        return "hold";
    case OrderKind::Move:
        return "move";
    case OrderKind::Face:
        return "face";
    case OrderKind::Form:
        return "form";
    case OrderKind::Fire:
        return "fire";
    case OrderKind::Charge:
        return "charge";
    case OrderKind::Rally:
        return "rally";
    case OrderKind::Withdraw:
        return "withdraw";
    }
    return "";
}

const char* BrigadeOrderKindName(BrigadeOrderKind kind)
{
    switch (kind) {
    case BrigadeOrderKind::Advance:
        return "advance";
    case BrigadeOrderKind::Defend:
        return "defend";
    case BrigadeOrderKind::HoldReserve:
        return "hold_reserve";
    case BrigadeOrderKind::Withdraw:
        return "withdraw";
    }
    return "";
}

const char* ActionKindName(ActionKind kind)
{
    switch (kind) {
    case ActionKind::None:
        return "none";
    case ActionKind::Hold:
        return "hold";
    case ActionKind::Move:
        return "move";
    case ActionKind::Rotate:
        return "rotate";
    case ActionKind::Form:
        return "form";
    case ActionKind::Fire:
        return "fire";
    case ActionKind::Charge:
        return "charge";
    case ActionKind::Rally:
        return "rally";
    case ActionKind::Withdraw:
        return "withdraw";
    }
    return "";
}

const char* EventKindName(EventKind kind)
{
    switch (kind) {
    case EventKind::OrdersCommitted:
        return "orders_committed";
    case EventKind::TickStarted:
        return "tick_started";
    case EventKind::ActionStarted:
        return "action_started";
    case EventKind::ActionCompleted:
        return "action_completed";
    case EventKind::MoveAccepted:
        return "move_accepted";
    case EventKind::MoveBlocked:
        return "move_blocked";
    case EventKind::Conflict:
        return "conflict";
    case EventKind::Stalled:
        return "stalled";
    case EventKind::FacingChanged:
        return "facing_changed";
    case EventKind::FormationChanged:
        return "formation_changed";
    case EventKind::VisibilityUpdated:
        return "visibility_updated";
    case EventKind::TickEnded:
        return "tick_ended";
    case EventKind::PlanningStarted:
        return "planning_started";
    case EventKind::OrderRejected:
        return "order_rejected";
    case EventKind::VolleyFired:
        return "volley_fired";
    case EventKind::Casualties:
        return "casualties";
    case EventKind::ChargeResolved:
        return "charge_resolved";
    case EventKind::MoraleChanged:
        return "morale_changed";
    case EventKind::Routed:
        return "routed";
    case EventKind::Rallied:
        return "rallied";
    case EventKind::Withdrawn:
        return "withdrawn";
    case EventKind::Destroyed:
        return "destroyed";
    case EventKind::FatigueChanged:
        return "fatigue_changed";
    case EventKind::RallyProgress:
        return "rally_progress";
    case EventKind::ObjectiveHeld:
        return "objective_held";
    case EventKind::BattleEnded:
        return "battle_ended";
    }
    return "";
}

const char* MoraleBandName(MoraleBand band)
{
    switch (band) {
    case MoraleBand::Steady:
        return "steady";
    case MoraleBand::Shaken:
        return "shaken";
    case MoraleBand::Disordered:
        return "disordered";
    case MoraleBand::Breaking:
        return "breaking";
    case MoraleBand::Routed:
        return "routed";
    }
    return "";
}

const char* BattleResultName(BattleResult result)
{
    switch (result) {
    case BattleResult::None:
        return "none";
    case BattleResult::Win:
        return "win";
    case BattleResult::Draw:
        return "draw";
    }
    return "";
}

const char* BattlePhaseName(BattlePhase phase)
{
    switch (phase) {
    case BattlePhase::Planning:
        return "planning";
    case BattlePhase::Resolving:
        return "resolving";
    case BattlePhase::Finished:
        return "finished";
    }
    return "";
}

bool ParseTerrain(const char* name, Terrain& terrain)
{
    if (name == nullptr)
        return false;
    if (std::strcmp(name, "road") == 0) {
        terrain = Terrain::Road;
        return true;
    }
    if (std::strcmp(name, "open") == 0) {
        terrain = Terrain::Open;
        return true;
    }
    if (std::strcmp(name, "woods") == 0) {
        terrain = Terrain::Woods;
        return true;
    }
    if (std::strcmp(name, "hill") == 0) {
        terrain = Terrain::Hill;
        return true;
    }
    if (std::strcmp(name, "water") == 0) {
        terrain = Terrain::Water;
        return true;
    }
    return false;
}

bool ParseUnitType(const char* name, UnitType& type)
{
    if (name == nullptr)
        return false;
    if (std::strcmp(name, "infantry") == 0) {
        type = UnitType::Infantry;
        return true;
    }
    if (std::strcmp(name, "artillery") == 0) {
        type = UnitType::Artillery;
        return true;
    }
    return false;
}

bool ParseFormation(const char* name, Formation& formation)
{
    if (name == nullptr)
        return false;
    if (std::strcmp(name, "line") == 0) {
        formation = Formation::Line;
        return true;
    }
    if (std::strcmp(name, "column") == 0) {
        formation = Formation::Column;
        return true;
    }
    if (std::strcmp(name, "limbered") == 0) {
        formation = Formation::Limbered;
        return true;
    }
    if (std::strcmp(name, "deployed") == 0) {
        formation = Formation::Deployed;
        return true;
    }
    return false;
}

bool ParseMapEdge(const char* name, MapEdge& edge)
{
    if (name == nullptr)
        return false;
    if (std::strcmp(name, "west") == 0) {
        edge = MapEdge::West;
        return true;
    }
    if (std::strcmp(name, "east") == 0) {
        edge = MapEdge::East;
        return true;
    }
    if (std::strcmp(name, "north") == 0) {
        edge = MapEdge::North;
        return true;
    }
    if (std::strcmp(name, "south") == 0) {
        edge = MapEdge::South;
        return true;
    }
    return false;
}

bool ParseOrderKind(const char* name, OrderKind& kind)
{
    if (name == nullptr)
        return false;
    if (std::strcmp(name, "hold") == 0) {
        kind = OrderKind::Hold;
        return true;
    }
    if (std::strcmp(name, "move") == 0) {
        kind = OrderKind::Move;
        return true;
    }
    if (std::strcmp(name, "face") == 0) {
        kind = OrderKind::Face;
        return true;
    }
    if (std::strcmp(name, "form") == 0) {
        kind = OrderKind::Form;
        return true;
    }
    if (std::strcmp(name, "fire") == 0) {
        kind = OrderKind::Fire;
        return true;
    }
    if (std::strcmp(name, "charge") == 0) {
        kind = OrderKind::Charge;
        return true;
    }
    if (std::strcmp(name, "rally") == 0) {
        kind = OrderKind::Rally;
        return true;
    }
    if (std::strcmp(name, "withdraw") == 0) {
        kind = OrderKind::Withdraw;
        return true;
    }
    return false;
}

bool ParseBrigadeOrderKind(const char* name, BrigadeOrderKind& kind)
{
    if (name == nullptr)
        return false;
    if (std::strcmp(name, "advance") == 0) {
        kind = BrigadeOrderKind::Advance;
        return true;
    }
    if (std::strcmp(name, "defend") == 0) {
        kind = BrigadeOrderKind::Defend;
        return true;
    }
    if (std::strcmp(name, "hold_reserve") == 0) {
        kind = BrigadeOrderKind::HoldReserve;
        return true;
    }
    if (std::strcmp(name, "withdraw") == 0) {
        kind = BrigadeOrderKind::Withdraw;
        return true;
    }
    return false;
}

} // namespace NationUnborn
