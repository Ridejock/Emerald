#pragma once

// Room-based dungeon floor: seeded layout, walkable tiles, doorways, and spatial queries.
// Encounters and loot placement live in Encounters; this module stays the layout authority.

#include <utility>
#include <vector>

#include <Emerald/Math/Vec2.h>
#include <Emerald/Physics/Collision.h>

#include "Sim/Movement.h"

namespace Graveweight {

inline constexpr f32 kDungeonTileSize = 32.0f;
inline constexpr i32 kDungeonCorridorTiles = 3;
inline constexpr i32 kDefaultMinRooms = 6;
inline constexpr i32 kDefaultMaxRooms = 8;
inline constexpr u64 kDefaultDungeonSeed = 1;

enum class RoomType : u8 { Start, Combat, Loot, Boss };
enum class RoomShape : u8 { Square, Wide, Tall, LShape, Alcove };
enum class TileKind : u8 { Void, Wall, Floor, Corridor, Doorway };

struct DungeonConfig {
    i32 MinRooms = kDefaultMinRooms;
    i32 MaxRooms = kDefaultMaxRooms;
    f32 TileSize = kDungeonTileSize;
};

struct DungeonRoom {
    i32 Id = 0;
    RoomType Type = RoomType::Combat;
    RoomShape Shape = RoomShape::Square;
    i32 MinX = 0;
    i32 MinY = 0;
    i32 MaxX = 0;
    i32 MaxY = 0;
    i32 SlotX = 0;
    i32 SlotY = 0;
    Emerald::Vec2 Center{};
    Emerald::Vec2 Spawn{};
    std::vector<i32> Neighbors;
};

struct DungeonDoorway {
    i32 RoomA = 0;
    i32 RoomB = 0;
    Emerald::Vec2 Position{};
    i32 TileX = 0;
    i32 TileY = 0;
};

struct DungeonCorridor {
    i32 RoomA = 0;
    i32 RoomB = 0;
    std::vector<Emerald::Vec2> Path;
};

class DungeonFloor {
public:
    [[nodiscard]] static DungeonFloor Generate(u64 seed, DungeonConfig config = {});

    [[nodiscard]] u64 GetSeed() const { return m_Seed; }
    [[nodiscard]] i32 GetWidth() const { return m_Width; }
    [[nodiscard]] i32 GetHeight() const { return m_Height; }
    [[nodiscard]] f32 GetTileSize() const { return m_TileSize; }
    [[nodiscard]] Emerald::Vec2 WorldSize() const;
    [[nodiscard]] const std::vector<DungeonRoom>& GetRooms() const { return m_Rooms; }
    [[nodiscard]] const std::vector<DungeonDoorway>& GetDoorways() const { return m_Doorways; }
    [[nodiscard]] const std::vector<DungeonCorridor>& GetCorridors() const { return m_Corridors; }
    [[nodiscard]] const std::vector<std::pair<i32, i32>>& GetEdges() const { return m_Edges; }
    [[nodiscard]] const std::vector<Emerald::Aabb>& GetWalls() const { return m_Walls; }
    [[nodiscard]] i32 GetStartRoom() const { return m_StartRoom; }
    [[nodiscard]] i32 GetBossRoom() const { return m_BossRoom; }
    [[nodiscard]] Emerald::Vec2 GetStartSpawn() const;
    [[nodiscard]] Emerald::Vec2 GetBossSpawn() const;

    [[nodiscard]] bool InBounds(i32 x, i32 y) const;
    [[nodiscard]] TileKind TileAt(i32 x, i32 y) const;
    [[nodiscard]] i32 RoomIdAt(i32 x, i32 y) const;
    [[nodiscard]] bool IsWalkableTile(i32 x, i32 y) const;
    [[nodiscard]] bool IsWalkable(Emerald::Vec2 position) const;
    [[nodiscard]] i32 FindRoomAt(Emerald::Vec2 position) const;
    [[nodiscard]] bool AreRoomsAdjacent(i32 roomA, i32 roomB) const;
    [[nodiscard]] const DungeonDoorway* FindDoorway(i32 roomA, i32 roomB) const;
    [[nodiscard]] i32 GraphDistance(i32 roomA, i32 roomB) const;
    [[nodiscard]] bool HasBranch() const;
    [[nodiscard]] bool HasLoop() const;
    [[nodiscard]] bool HasDeadEnd() const;
    [[nodiscard]] bool RoomsOverlap() const;
    [[nodiscard]] bool AllRoomsReachable() const;
    [[nodiscard]] bool HasWalkablePath(Emerald::Vec2 from, Emerald::Vec2 to) const;
    [[nodiscard]] std::vector<Emerald::Vec2> FindPath(Emerald::Vec2 from, Emerald::Vec2 to) const;
    [[nodiscard]] bool HasLineOfSight(Emerald::Vec2 from, Emerald::Vec2 to) const;
    [[nodiscard]] i32 WalkableTileDistance(Emerald::Vec2 from, Emerald::Vec2 to) const;
    [[nodiscard]] bool IsCornerSafeStep(i32 x, i32 y, i32 nx, i32 ny) const;
    [[nodiscard]] bool PathIsCornerSafe(const std::vector<Emerald::Vec2>& path) const;
    [[nodiscard]] u64 LayoutHash() const;
    [[nodiscard]] i32 CountRoomsOfType(RoomType type) const;
    [[nodiscard]] bool HasVariedShapes() const;
    [[nodiscard]] bool CircleFits(Emerald::Vec2 position, f32 radius) const;
    [[nodiscard]] Emerald::Vec2 TileCenter(i32 x, i32 y) const;

    void ResolveBody(Body& body) const;
    [[nodiscard]] Emerald::Vec2 ClampPoint(Emerald::Vec2 position, f32 radius) const;

private:
    void BuildWalls();
    void RebuildCollision();
    [[nodiscard]] i32 Index(i32 x, i32 y) const { return y * m_Width + x; }
    [[nodiscard]] bool WorldToTile(Emerald::Vec2 position, i32& x, i32& y) const;
    void ResolveCircle(Emerald::Vec2& position, Emerald::Vec2* velocity, f32 radius) const;

    u64 m_Seed = 0;
    i32 m_Width = 0;
    i32 m_Height = 0;
    f32 m_TileSize = kDungeonTileSize;
    i32 m_StartRoom = 0;
    i32 m_BossRoom = 0;
    std::vector<TileKind> m_Tiles;
    std::vector<i16> m_RoomIds;
    std::vector<DungeonRoom> m_Rooms;
    std::vector<DungeonDoorway> m_Doorways;
    std::vector<DungeonCorridor> m_Corridors;
    std::vector<std::pair<i32, i32>> m_Edges;
    std::vector<Emerald::Aabb> m_Walls;
};

[[nodiscard]] const char* RoomTypeName(RoomType type);
[[nodiscard]] const char* RoomShapeName(RoomShape shape);

} // namespace Graveweight
