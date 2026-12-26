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

inline constexpr i32 kFacingCount = 6;
inline constexpr i32 kSchemaVersion = 1;

[[nodiscard]] const char* TerrainName(Terrain terrain);
[[nodiscard]] const char* UnitTypeName(UnitType type);
[[nodiscard]] const char* FormationName(Formation formation);
[[nodiscard]] const char* MapEdgeName(MapEdge edge);

[[nodiscard]] bool ParseTerrain(const char* name, Terrain& terrain);
[[nodiscard]] bool ParseUnitType(const char* name, UnitType& type);
[[nodiscard]] bool ParseFormation(const char* name, Formation& formation);
[[nodiscard]] bool ParseMapEdge(const char* name, MapEdge& edge);

} // namespace NationUnborn
