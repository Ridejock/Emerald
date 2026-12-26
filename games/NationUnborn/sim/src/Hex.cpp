#include "NationUnborn/Hex.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace NationUnborn {

namespace {

constexpr f32 kSqrt3 = 1.7320508075688772f;
constexpr f32 kLosNudgeX = 1.0e-6f;
constexpr f32 kLosNudgeY = 1.0e-6f;
constexpr f32 kLosNudgeZ = -2.0e-6f;

i32 CubeRoundComponent(f32 value)
{
    return static_cast<i32>(std::lround(value));
}

Hex CubeRound(f32 x, f32 y, f32 z)
{
    i32 rx_ = CubeRoundComponent(x);
    i32 ry_ = CubeRoundComponent(y);
    i32 rz_ = CubeRoundComponent(z);
    const f32 dx_ = std::fabs(static_cast<f32>(rx_) - x);
    const f32 dy_ = std::fabs(static_cast<f32>(ry_) - y);
    const f32 dz_ = std::fabs(static_cast<f32>(rz_) - z);
    if (dx_ > dy_ && dx_ > dz_)
        rx_ = -ry_ - rz_;
    else if (dy_ > dz_)
        ry_ = -rx_ - rz_;
    else
        rz_ = -rx_ - ry_;
    return CubeToHex(Cube{rx_, ry_, rz_});
}

f32 Lerp(f32 a, f32 b, f32 t)
{
    return a + (b - a) * t;
}

} // namespace

Cube HexToCube(Hex hex)
{
    return Cube{hex.m_Q, hex.S(), hex.m_R};
}

Hex CubeToHex(Cube cube)
{
    return Hex{cube.m_X, cube.m_Z};
}

bool IsValidFacing(i32 facing)
{
    return facing >= 0 && facing < kFacingCount;
}

i32 WrapFacing(i32 facing)
{
    i32 wrapped_ = facing % kFacingCount;
    if (wrapped_ < 0)
        wrapped_ += kFacingCount;
    return wrapped_;
}

Hex Neighbor(Hex hex, i32 direction)
{
    const Hex delta_ = kNeighborDelta[WrapFacing(direction)];
    return Hex{hex.m_Q + delta_.m_Q, hex.m_R + delta_.m_R};
}

std::vector<Hex> Neighbors(Hex hex)
{
    std::vector<Hex> out_;
    out_.reserve(kFacingCount);
    for (i32 dir_ = 0; dir_ < kFacingCount; ++dir_)
        out_.push_back(Neighbor(hex, dir_));
    return out_;
}

i32 Distance(Hex a, Hex b)
{
    const i32 dq_ = std::abs(a.m_Q - b.m_Q);
    const i32 dr_ = std::abs(a.m_R - b.m_R);
    const i32 ds_ = std::abs(a.S() - b.S());
    return (dq_ + dr_ + ds_) / 2;
}

std::vector<Hex> Ring(Hex center, i32 radius)
{
    std::vector<Hex> out_;
    if (radius < 0)
        return out_;
    if (radius == 0) {
        out_.push_back(center);
        return out_;
    }
    Hex hex_ = center;
    for (i32 i_ = 0; i_ < radius; ++i_)
        hex_ = Neighbor(hex_, 4);
    for (i32 dir_ = 0; dir_ < kFacingCount; ++dir_) {
        for (i32 step_ = 0; step_ < radius; ++step_) {
            out_.push_back(hex_);
            hex_ = Neighbor(hex_, dir_);
        }
    }
    return out_;
}

std::vector<Hex> HexesInRange(Hex center, i32 radius)
{
    std::vector<Hex> out_;
    if (radius < 0)
        return out_;
    for (i32 dq_ = -radius; dq_ <= radius; ++dq_) {
        const i32 rMin_ = std::max(-radius, -dq_ - radius);
        const i32 rMax_ = std::min(radius, -dq_ + radius);
        for (i32 dr_ = rMin_; dr_ <= rMax_; ++dr_)
            out_.push_back(Hex{center.m_Q + dq_, center.m_R + dr_});
    }
    return out_;
}

bool IsOnMap(Hex hex, HexMapBounds bounds)
{
    return hex.m_Q >= 0 && hex.m_R >= 0 && hex.m_Q < bounds.m_Width && hex.m_R < bounds.m_Height;
}

std::optional<i32> DirectionToNeighbor(Hex from, Hex to)
{
    for (i32 dir_ = 0; dir_ < kFacingCount; ++dir_) {
        if (Neighbor(from, dir_) == to)
            return dir_;
    }
    return std::nullopt;
}

std::optional<i32> FacingToward(Hex from, Hex to)
{
    if (from == to)
        return std::nullopt;
    i32 bestDir_ = 0;
    i32 bestDist_ = Distance(Neighbor(from, 0), to);
    for (i32 dir_ = 1; dir_ < kFacingCount; ++dir_) {
        const i32 dist_ = Distance(Neighbor(from, dir_), to);
        if (dist_ < bestDist_) {
            bestDist_ = dist_;
            bestDir_ = dir_;
        }
    }
    return bestDir_;
}

bool IsFrontArc(i32 facing, i32 direction)
{
    if (!IsValidFacing(facing) || !IsValidFacing(direction))
        return false;
    const i32 delta_ = WrapFacing(direction - facing);
    return delta_ == 0 || delta_ == 1 || delta_ == 5;
}

bool IsRearArc(i32 facing, i32 direction)
{
    if (!IsValidFacing(facing) || !IsValidFacing(direction))
        return false;
    return WrapFacing(direction - facing) == 3;
}

bool IsFlankArc(i32 facing, i32 direction)
{
    if (!IsValidFacing(facing) || !IsValidFacing(direction))
        return false;
    const i32 delta_ = WrapFacing(direction - facing);
    return delta_ == 2 || delta_ == 4;
}

Arc ClassifyArc(i32 facing, i32 direction)
{
    if (IsFrontArc(facing, direction))
        return Arc::Front;
    if (IsRearArc(facing, direction))
        return Arc::Rear;
    return Arc::Flank;
}

std::optional<Arc> ArcFromTo(Hex observer, i32 facing, Hex target)
{
    const std::optional<i32> dir_ = FacingToward(observer, target);
    if (!dir_.has_value())
        return std::nullopt;
    return ClassifyArc(facing, *dir_);
}

WorldPos HexToWorld(Hex hex, f32 spacing)
{
    const f32 x_ = spacing * (static_cast<f32>(hex.m_Q) + static_cast<f32>(hex.m_R) * 0.5f);
    const f32 y_ = spacing * (kSqrt3 * 0.5f) * static_cast<f32>(hex.m_R);
    return WorldPos{x_, y_};
}

Hex WorldToHex(WorldPos world, f32 spacing)
{
    if (spacing == 0.0f)
        return Hex{};
    // q = x/spacing - r/2, r = y / (spacing * sqrt(3)/2)
    const f32 r_ = world.m_Y / (spacing * (kSqrt3 * 0.5f));
    const f32 q_ = world.m_X / spacing - r_ * 0.5f;
    const f32 x_ = q_;
    const f32 z_ = r_;
    const f32 y_ = -x_ - z_;
    return CubeRound(x_, y_, z_);
}

WorldPos WorldToScreen(WorldPos world, const HexPickCamera& camera)
{
    const f32 zoom_ = camera.m_Zoom == 0.0f ? 1.0f : camera.m_Zoom;
    return WorldPos{(world.m_X - camera.m_PanX) * zoom_ + camera.m_ViewportW * 0.5f,
                    (world.m_Y - camera.m_PanY) * zoom_ + camera.m_ViewportH * 0.5f};
}

WorldPos ScreenToWorld(WorldPos screen, const HexPickCamera& camera)
{
    const f32 zoom_ = camera.m_Zoom == 0.0f ? 1.0f : camera.m_Zoom;
    return WorldPos{(screen.m_X - camera.m_ViewportW * 0.5f) / zoom_ + camera.m_PanX,
                    (screen.m_Y - camera.m_ViewportH * 0.5f) / zoom_ + camera.m_PanY};
}

Hex PickHex(WorldPos screen, const HexPickCamera& camera, f32 spacing)
{
    return WorldToHex(ScreenToWorld(screen, camera), spacing);
}

std::vector<Hex> HexLine(Hex start, Hex end)
{
    const i32 n_ = Distance(start, end);
    std::vector<Hex> out_;
    out_.reserve(static_cast<std::size_t>(n_) + 1u);
    if (n_ == 0) {
        out_.push_back(start);
        return out_;
    }
    const Cube a_ = HexToCube(start);
    const Cube b_ = HexToCube(end);
    for (i32 i_ = 0; i_ <= n_; ++i_) {
        const f32 t_ = static_cast<f32>(i_) / static_cast<f32>(n_);
        const f32 x_ = Lerp(static_cast<f32>(a_.m_X), static_cast<f32>(b_.m_X), t_) + kLosNudgeX;
        const f32 y_ = Lerp(static_cast<f32>(a_.m_Y), static_cast<f32>(b_.m_Y), t_) + kLosNudgeY;
        const f32 z_ = Lerp(static_cast<f32>(a_.m_Z), static_cast<f32>(b_.m_Z), t_) + kLosNudgeZ;
        out_.push_back(CubeRound(x_, y_, z_));
    }
    return out_;
}

} // namespace NationUnborn
