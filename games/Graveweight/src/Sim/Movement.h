#pragma once

// Shared eight-directional movement and collision. Weight stats scale speed and acceleration for
// every entity; later movement modes (charge, root, boss slides) plug in here.

#include <vector>

#include <Emerald/Math/Vec2.h>
#include <Emerald/Physics/Collision.h>

#include "Sim/Weight.h"

namespace Graveweight {

inline constexpr f32 kArenaWidth = 800.0f;
inline constexpr f32 kArenaHeight = 480.0f;
inline constexpr f32 kWallThickness = 24.0f;
// Sprint is not wired in Phase 0; the cost lives here so Movement/Combat can consume it later.
inline constexpr f32 kSprintStaminaPerSecond = 6.0f;

struct Body {
    Emerald::Vec2 Position{};
    Emerald::Vec2 Velocity{};
    Emerald::Vec2 Facing{1.0f, 0.0f};
    f32 Radius = 12.0f;
};

[[nodiscard]] Emerald::Vec2 ClampWish(Emerald::Vec2 wish);
[[nodiscard]] Emerald::Vec2 SafeFacing(Emerald::Vec2 facing);
[[nodiscard]] Emerald::Aabb PlayableBounds();
[[nodiscard]] std::vector<Emerald::Aabb> ArenaWalls();

void AccelerateBody(Body& body, f32 dt, Emerald::Vec2 wish, const WeightStats& stats,
                    f32 speedScale);
void IntegrateDodge(Body& body, f32 dt);
void ClampBodyToArena(Body& body);
void SeparateBodies(Body& a, Body& b);
void ResolveBodyWalls(Body& body);

} // namespace Graveweight
