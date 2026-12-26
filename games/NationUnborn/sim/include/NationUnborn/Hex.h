#pragma once

// Axial/cube hex geometry for A Nation Unborn.
//
// Orientation: pointy-top. Canonical neighbor order (direction 0..5):
//   (1,0), (1,-1), (0,-1), (-1,0), (-1,1), (0,1)
// Direction 0 is east. Facing uses the same indices so sprites can align later.
//
// World space: +X right, +Y down. Center-to-center spacing is a caller-supplied
// value (scenario/rules), never a hardcoded gameplay constant inside queries.
//   size = spacing / sqrt(3)
//   x = spacing * (q + r/2)
//   y = spacing * (sqrt(3)/2) * r
//
// Cube round ties use std::round (halfway away from zero) after converting
// world -> fractional axial -> cube. Documented LOS ties nudge the lerp by
// (1e-6, 1e-6, -2e-6) before cube rounding so a line never lands on an edge.

#include <optional>
#include <vector>

#include "NationUnborn/Types.h"

namespace NationUnborn {

struct Hex {
    i32 m_Q = 0;
    i32 m_R = 0;

    [[nodiscard]] constexpr i32 S() const { return -m_Q - m_R; }
    constexpr bool operator==(const Hex&) const = default;
};

struct Cube {
    i32 m_X = 0;
    i32 m_Y = 0;
    i32 m_Z = 0;
};

struct WorldPos {
    f32 m_X = 0.0f;
    f32 m_Y = 0.0f;
};

struct HexMapBounds {
    i32 m_Width = 0;
    i32 m_Height = 0;
};

// Zero-SDL pan/zoom transform used by T02 picking. Not an Emerald camera.
struct HexPickCamera {
    f32 m_PanX = 0.0f;
    f32 m_PanY = 0.0f;
    f32 m_Zoom = 1.0f;
    f32 m_ViewportW = 1280.0f;
    f32 m_ViewportH = 720.0f;
};

inline constexpr Hex kNeighborDelta[kFacingCount] = {
    Hex{1, 0}, Hex{1, -1}, Hex{0, -1}, Hex{-1, 0}, Hex{-1, 1}, Hex{0, 1},
};

[[nodiscard]] Cube HexToCube(Hex hex);
[[nodiscard]] Hex CubeToHex(Cube cube);

[[nodiscard]] bool IsValidFacing(i32 facing);
[[nodiscard]] i32 WrapFacing(i32 facing);
[[nodiscard]] Hex Neighbor(Hex hex, i32 direction);
[[nodiscard]] std::vector<Hex> Neighbors(Hex hex);

[[nodiscard]] i32 Distance(Hex a, Hex b);
[[nodiscard]] std::vector<Hex> Ring(Hex center, i32 radius);
[[nodiscard]] std::vector<Hex> HexesInRange(Hex center, i32 radius);

[[nodiscard]] bool IsOnMap(Hex hex, HexMapBounds bounds);
[[nodiscard]] std::optional<i32> DirectionToNeighbor(Hex from, Hex to);
[[nodiscard]] std::optional<i32> FacingToward(Hex from, Hex to);

[[nodiscard]] bool IsFrontArc(i32 facing, i32 direction);
[[nodiscard]] bool IsRearArc(i32 facing, i32 direction);
[[nodiscard]] bool IsFlankArc(i32 facing, i32 direction);
[[nodiscard]] Arc ClassifyArc(i32 facing, i32 direction);
[[nodiscard]] std::optional<Arc> ArcFromTo(Hex observer, i32 facing, Hex target);

[[nodiscard]] WorldPos HexToWorld(Hex hex, f32 spacing);
[[nodiscard]] Hex WorldToHex(WorldPos world, f32 spacing);

[[nodiscard]] WorldPos WorldToScreen(WorldPos world, const HexPickCamera& camera);
[[nodiscard]] WorldPos ScreenToWorld(WorldPos screen, const HexPickCamera& camera);
[[nodiscard]] Hex PickHex(WorldPos screen, const HexPickCamera& camera, f32 spacing);

// Inclusive cube-lerp line from start to end. Empty if start==end is still {start}.
[[nodiscard]] std::vector<Hex> HexLine(Hex start, Hex end);

} // namespace NationUnborn
