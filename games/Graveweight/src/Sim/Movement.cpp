#include "Sim/Movement.h"

#include <Emerald/Math/Math.h>

namespace Graveweight {

namespace {

using Emerald::Aabb;
using Emerald::Circle;
using Emerald::Clamp;
using Emerald::Collide;
using Emerald::Length;
using Emerald::LengthSquared;
using Emerald::Normalize;
using Emerald::Vec2;

Vec2 MoveToward(Vec2 current, Vec2 target, f32 maxDelta)
{
    const Vec2 delta_ = target - current;
    const f32 dist_ = Length(delta_);
    if (dist_ <= maxDelta || dist_ <= 0.0001f)
        return target;
    return current + delta_ * (maxDelta / dist_);
}

} // namespace

Vec2 ClampWish(Vec2 wish)
{
    if (LengthSquared(wish) > 1.0f)
        return Normalize(wish);
    return wish;
}

Vec2 SafeFacing(Vec2 facing)
{
    if (LengthSquared(facing) < 0.0001f)
        return {1.0f, 0.0f};
    return Normalize(facing);
}

Aabb PlayableBounds()
{
    return {{kWallThickness, kWallThickness},
            {kArenaWidth - kWallThickness, kArenaHeight - kWallThickness}};
}

std::vector<Aabb> ArenaWalls()
{
    return {Aabb{{0.0f, 0.0f}, {kArenaWidth, kWallThickness}},
            Aabb{{0.0f, kArenaHeight - kWallThickness}, {kArenaWidth, kArenaHeight}},
            Aabb{{0.0f, 0.0f}, {kWallThickness, kArenaHeight}},
            Aabb{{kArenaWidth - kWallThickness, 0.0f}, {kArenaWidth, kArenaHeight}}};
}

void AccelerateBody(Body& body, f32 dt, Vec2 wish, const WeightStats& stats, f32 speedScale)
{
    const Vec2 target_ = ClampWish(wish) * (stats.MoveSpeed * speedScale);
    const bool slowing_ = LengthSquared(target_) + 0.01f < LengthSquared(body.Velocity);
    const f32 rate_ = (slowing_ ? stats.Decel : stats.Accel) * dt;
    body.Velocity = MoveToward(body.Velocity, target_, rate_);
    body.Position += body.Velocity * dt;
}

void IntegrateDodge(Body& body, f32 dt)
{
    body.Position += body.Velocity * dt;
}

void ClampBodyToArena(Body& body)
{
    const Aabb bounds_ = PlayableBounds();
    body.Position.x =
        Clamp(body.Position.x, bounds_.Min.x + body.Radius, bounds_.Max.x - body.Radius);
    body.Position.y =
        Clamp(body.Position.y, bounds_.Min.y + body.Radius, bounds_.Max.y - body.Radius);
}

void SeparateBodies(Body& a, Body& b)
{
    const auto hit_ = Collide(Circle{a.Position, a.Radius}, Circle{b.Position, b.Radius});
    if (!hit_)
        return;
    a.Position -= hit_->Normal * (hit_->Depth * 0.5f);
    b.Position += hit_->Normal * (hit_->Depth * 0.5f);
}

void ResolveBodyWalls(Body& body)
{
    for (const Aabb& wall_ : ArenaWalls()) {
        const auto hit_ = Collide(Circle{body.Position, body.Radius}, wall_);
        if (!hit_)
            continue;
        // Contact normal points from the circle toward the wall; push the body out.
        body.Position -= hit_->Normal * hit_->Depth;
    }
    ClampBodyToArena(body);
}

} // namespace Graveweight
