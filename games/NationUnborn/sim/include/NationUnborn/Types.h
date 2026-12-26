#pragma once

// Shared integer types, stable IDs, and Phase 1 enumerations. Public headers stay
// free of SDL, Emerald rendering, and third-party libraries.

#include <cstdint>

namespace NationUnborn {

using i32 = std::int32_t;
using u32 = std::uint32_t;
using i64 = std::int64_t;
using u64 = std::uint64_t;
using u8 = std::uint8_t;
using f32 = float;

using ContentHash = u64;

enum class Terrain : u8 { Road, Open, Woods, Hill, Water };
enum class UnitType : u8 { Infantry, Artillery };
enum class Formation : u8 { Line, Column, Limbered, Deployed };
enum class BattlePhase : u8 { Planning, Resolving, Finished };
enum class Arc : u8 { Front, Flank, Rear };
enum class MapEdge : u8 { West, East, North, South };
enum class OrderKind : u8 { Hold, Move, Face, Form, Fire, Charge, Rally, Withdraw };
enum class BrigadeOrderKind : u8 { Advance, Defend, HoldReserve, Withdraw };
enum class ActionKind : u8 { None, Hold, Move, Rotate, Form, Fire, Charge, Rally, Withdraw };
enum class MoraleBand : u8 { Steady, Shaken, Disordered, Breaking, Routed };
enum class BattleResult : u8 { None, Win, Draw };
enum class EventKind : u8 {
    OrdersCommitted,
    TickStarted,
    ActionStarted,
    ActionCompleted,
    MoveAccepted,
    MoveBlocked,
    Conflict,
    Stalled,
    FacingChanged,
    FormationChanged,
    VisibilityUpdated,
    TickEnded,
    PlanningStarted,
    OrderRejected,
    VolleyFired,
    Casualties,
    ChargeResolved,
    MoraleChanged,
    Routed,
    Rallied,
    Withdrawn,
    Destroyed,
    FatigueChanged,
    RallyProgress,
    ObjectiveHeld,
    BattleEnded
};

inline constexpr i32 kFacingCount = 6;
inline constexpr i32 kSchemaVersion = 1;

[[nodiscard]] const char* TerrainName(Terrain terrain);
[[nodiscard]] const char* UnitTypeName(UnitType type);
[[nodiscard]] const char* FormationName(Formation formation);
[[nodiscard]] const char* MapEdgeName(MapEdge edge);
[[nodiscard]] const char* OrderKindName(OrderKind kind);
[[nodiscard]] const char* BrigadeOrderKindName(BrigadeOrderKind kind);
[[nodiscard]] const char* ActionKindName(ActionKind kind);
[[nodiscard]] const char* EventKindName(EventKind kind);
[[nodiscard]] const char* BattlePhaseName(BattlePhase phase);
[[nodiscard]] const char* MoraleBandName(MoraleBand band);
[[nodiscard]] const char* BattleResultName(BattleResult result);

[[nodiscard]] bool ParseTerrain(const char* name, Terrain& terrain);
[[nodiscard]] bool ParseUnitType(const char* name, UnitType& type);
[[nodiscard]] bool ParseFormation(const char* name, Formation& formation);
[[nodiscard]] bool ParseMapEdge(const char* name, MapEdge& edge);
[[nodiscard]] bool ParseOrderKind(const char* name, OrderKind& kind);
[[nodiscard]] bool ParseBrigadeOrderKind(const char* name, BrigadeOrderKind& kind);

} // namespace NationUnborn
