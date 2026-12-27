#include "BattlefieldDraw.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

#include "NationUnborn/Types.h"

namespace NationUnborn {

namespace {

constexpr f32 kSqrt3 = 1.7320508075688772f;

Emerald::Vec2 ToEmerald(WorldPos world)
{
    return {world.m_X, world.m_Y};
}

Emerald::Vec4 TerrainColor(Terrain terrain, bool visible)
{
    Emerald::Vec4 color_{0.45f, 0.52f, 0.38f, 1.0f};
    switch (terrain) {
    case Terrain::Road:
        color_ = {0.72f, 0.62f, 0.40f, 1.0f};
        break;
    case Terrain::Open:
        color_ = {0.46f, 0.62f, 0.32f, 1.0f};
        break;
    case Terrain::Woods:
        color_ = {0.14f, 0.34f, 0.18f, 1.0f};
        break;
    case Terrain::Hill:
        color_ = {0.62f, 0.48f, 0.26f, 1.0f};
        break;
    case Terrain::Water:
        color_ = {0.16f, 0.38f, 0.68f, 1.0f};
        break;
    }
    if (!visible) {
        color_.x *= 0.32f;
        color_.y *= 0.32f;
        color_.z *= 0.38f;
    }
    return color_;
}

Emerald::Vec4 SideColor(i32 side)
{
    if (side == 1)
        return {0.25f, 0.45f, 0.85f, 1.0f};
    return {0.82f, 0.22f, 0.22f, 1.0f};
}

f32 FacingRadians(i32 facing)
{
    const WorldPos a_ = HexToWorld(Hex{0, 0}, 1.0f);
    const WorldPos b_ = HexToWorld(Neighbor(Hex{0, 0}, WrapFacing(facing)), 1.0f);
    return std::atan2(b_.m_Y - a_.m_Y, b_.m_X - a_.m_X);
}

void DrawSoldier(Emerald::Renderer2D& renderer, Emerald::Vec2 pos, Emerald::Vec4 color, f32 size)
{
    renderer.FillRect(pos - Emerald::Vec2(size * 0.5f, size * 0.5f), {size, size}, color);
}

void DrawTerrainMarks(Emerald::Renderer2D& renderer, Emerald::Vec2 center, Terrain terrain,
                      f32 spacing, bool visible)
{
    if (!visible)
        return;
    if (terrain == Terrain::Road) {
        renderer.DrawLine(center + Emerald::Vec2(-spacing * 0.28f, 0.0f),
                          center + Emerald::Vec2(spacing * 0.28f, 0.0f),
                          {0.92f, 0.84f, 0.58f, 0.95f});
    } else if (terrain == Terrain::Woods) {
        renderer.FillRect(center + Emerald::Vec2(-8.0f, -6.0f), {5.0f, 10.0f},
                          {0.08f, 0.22f, 0.10f, 0.95f});
        renderer.FillRect(center + Emerald::Vec2(2.0f, -8.0f), {5.0f, 12.0f},
                          {0.10f, 0.26f, 0.12f, 0.95f});
    } else if (terrain == Terrain::Hill) {
        renderer.DrawLine(center + Emerald::Vec2(-10.0f, 6.0f), center + Emerald::Vec2(0.0f, -8.0f),
                          {0.40f, 0.28f, 0.12f, 0.95f});
        renderer.DrawLine(center + Emerald::Vec2(0.0f, -8.0f), center + Emerald::Vec2(10.0f, 6.0f),
                          {0.40f, 0.28f, 0.12f, 0.95f});
    } else if (terrain == Terrain::Water) {
        renderer.DrawLine(center + Emerald::Vec2(-10.0f, -2.0f),
                          center + Emerald::Vec2(10.0f, -2.0f), {0.55f, 0.78f, 0.95f, 0.9f});
        renderer.DrawLine(center + Emerald::Vec2(-8.0f, 4.0f), center + Emerald::Vec2(8.0f, 4.0f),
                          {0.55f, 0.78f, 0.95f, 0.9f});
    }
}

void DrawFormationGlyph(Emerald::Renderer2D& renderer, Emerald::Vec2 center, i32 facing,
                        Formation formation, i32 strength, Emerald::Vec4 color, bool routed)
{
    const f32 angle_ = FacingRadians(facing);
    const f32 c_ = std::cos(angle_);
    const f32 s_ = std::sin(angle_);
    const auto place_ = [&](f32 lx, f32 ly) {
        return Emerald::Vec2{center.x + lx * c_ - ly * s_, center.y + lx * s_ + ly * c_};
    };
    Emerald::Vec4 tint_ = color;
    if (routed)
        tint_ = {0.55f, 0.55f, 0.55f, 1.0f};
    const i32 dots_ = std::max(3, std::min(12, strength / 20));
    if (formation == Formation::Column || formation == Formation::Limbered) {
        for (i32 i_ = 0; i_ < dots_; ++i_) {
            const f32 ly_ = (static_cast<f32>(i_) - static_cast<f32>(dots_ - 1) * 0.5f) * 3.4f;
            DrawSoldier(renderer, place_(0.0f, ly_), tint_, 3.4f);
        }
    } else if (formation == Formation::Deployed) {
        renderer.FillRect(center - Emerald::Vec2(11.0f, 5.0f), {22.0f, 10.0f}, tint_);
        renderer.DrawLine(place_(-13.0f, 0.0f), place_(15.0f, 0.0f), {0.1f, 0.1f, 0.1f, 1.0f});
    } else {
        for (i32 i_ = 0; i_ < dots_; ++i_) {
            const f32 lx_ = (static_cast<f32>(i_) - static_cast<f32>(dots_ - 1) * 0.5f) * 3.4f;
            DrawSoldier(renderer, place_(lx_, 0.0f), tint_, 3.4f);
        }
    }
    renderer.DrawLine(center, place_(16.0f, 0.0f), {1.0f, 1.0f, 1.0f, 0.9f});
}

Emerald::Vec4 MoraleBandColor(MoraleBand band)
{
    switch (band) {
    case MoraleBand::Steady:
        return {0.62f, 0.96f, 0.38f, 1.0f};
    case MoraleBand::Shaken:
        return {0.98f, 0.88f, 0.16f, 1.0f};
    case MoraleBand::Disordered:
        return {1.0f, 0.55f, 0.08f, 1.0f};
    case MoraleBand::Breaking:
        return {0.96f, 0.16f, 0.14f, 1.0f};
    case MoraleBand::Routed:
        return {0.78f, 0.78f, 0.80f, 1.0f};
    }
    return {0.78f, 0.78f, 0.80f, 1.0f};
}

Emerald::Vec4 MoraleBandInk(MoraleBand band)
{
    if (band == MoraleBand::Steady || band == MoraleBand::Shaken || band == MoraleBand::Routed)
        return {0.06f, 0.07f, 0.06f, 1.0f};
    return {0.98f, 0.98f, 0.94f, 1.0f};
}

void DrawThickLine(Emerald::Renderer2D& renderer, Emerald::Vec2 a, Emerald::Vec2 b,
                   Emerald::Vec4 color, f32 pixel)
{
    renderer.DrawLine(a, b, color);
    const Emerald::Vec2 delta_ = b - a;
    const f32 length_ = std::sqrt(delta_.x * delta_.x + delta_.y * delta_.y);
    if (length_ < 0.001f)
        return;
    const Emerald::Vec2 n_{-delta_.y / length_ * pixel, delta_.x / length_ * pixel};
    renderer.DrawLine(a + n_, b + n_, color);
    renderer.DrawLine(a - n_, b - n_, color);
}

void DrawMoraleBadge(Emerald::Renderer2D& renderer, Emerald::Vec2 topLeft, f32 counterW,
                     f32 counterH, f32 pixelsPerUnit, MoraleBand band)
{
    const f32 ppu_ = std::max(0.2f, pixelsPerUnit);
    const f32 pixel_ = 1.0f / ppu_;
    const f32 badgeW_ = std::min(counterW * 0.38f, std::max(counterW * 0.32f, 14.0f / ppu_));
    const f32 badgeH_ = std::min(counterH * 0.72f, std::max(counterH * 0.58f, 12.0f / ppu_));
    const Emerald::Vec2 badgeOrigin_{topLeft.x + counterW - badgeW_ - pixel_,
                                     topLeft.y + (counterH - badgeH_) * 0.5f};
    renderer.FillPanel(badgeOrigin_ - Emerald::Vec2(pixel_, pixel_),
                       {badgeW_ + pixel_ * 2.0f, badgeH_ + pixel_ * 2.0f},
                       {0.04f, 0.05f, 0.04f, 1.0f}, {0.04f, 0.05f, 0.04f, 1.0f});
    renderer.FillPanel(badgeOrigin_, {badgeW_, badgeH_}, MoraleBandColor(band),
                       {0.98f, 0.98f, 0.94f, 1.0f});
    const Emerald::Vec2 badgeCenter_ = badgeOrigin_ + Emerald::Vec2(badgeW_ * 0.5f, badgeH_ * 0.5f);
    const Emerald::Vec4 ink_ = MoraleBandInk(band);
    if (band == MoraleBand::Steady) {
        DrawThickLine(renderer, badgeCenter_ + Emerald::Vec2(-badgeW_ * 0.30f, 0.0f),
                      badgeCenter_ + Emerald::Vec2(badgeW_ * 0.30f, 0.0f), ink_, pixel_);
    } else if (band == MoraleBand::Routed) {
        DrawThickLine(renderer, badgeCenter_ + Emerald::Vec2(badgeW_ * 0.24f, 0.0f),
                      badgeCenter_ + Emerald::Vec2(-badgeW_ * 0.20f, 0.0f), ink_, pixel_);
        DrawThickLine(renderer, badgeCenter_ + Emerald::Vec2(-badgeW_ * 0.20f, 0.0f),
                      badgeCenter_ + Emerald::Vec2(-badgeW_ * 0.02f, -badgeH_ * 0.30f), ink_,
                      pixel_);
        DrawThickLine(renderer, badgeCenter_ + Emerald::Vec2(-badgeW_ * 0.20f, 0.0f),
                      badgeCenter_ + Emerald::Vec2(-badgeW_ * 0.02f, badgeH_ * 0.30f), ink_,
                      pixel_);
    } else {
        i32 marks_ = 1;
        if (band == MoraleBand::Disordered)
            marks_ = 2;
        else if (band == MoraleBand::Breaking)
            marks_ = 3;
        const f32 gap_ = badgeW_ / static_cast<f32>(marks_ + 1);
        for (i32 i_ = 0; i_ < marks_; ++i_) {
            const f32 x_ = badgeOrigin_.x + gap_ * static_cast<f32>(i_ + 1);
            DrawThickLine(renderer, {x_, badgeOrigin_.y + badgeH_ * 0.18f},
                          {x_, badgeOrigin_.y + badgeH_ * 0.62f}, ink_, pixel_);
            renderer.FillRect({x_ - pixel_ * 1.2f, badgeOrigin_.y + badgeH_ * 0.74f},
                              {pixel_ * 2.4f, pixel_ * 2.4f}, ink_);
        }
    }
}

} // namespace

Emerald::Image MakeHexFillImage(i32 sizePx)
{
    Emerald::Image image_;
    image_.Width = sizePx;
    image_.Height = sizePx;
    image_.Pixels.assign(static_cast<usize>(sizePx) * static_cast<usize>(sizePx) * 4u, 0);
    const f32 cx_ = static_cast<f32>(sizePx) * 0.5f;
    const f32 cy_ = static_cast<f32>(sizePx) * 0.5f;
    const f32 radius_ = static_cast<f32>(sizePx) * 0.48f;
    for (i32 y_ = 0; y_ < sizePx; ++y_) {
        for (i32 x_ = 0; x_ < sizePx; ++x_) {
            const f32 dx_ = (static_cast<f32>(x_) + 0.5f - cx_) / radius_;
            const f32 dy_ = (static_cast<f32>(y_) + 0.5f - cy_) / radius_;
            const bool inside_ = std::fabs(dx_) <= (kSqrt3 * 0.5f) &&
                                 (std::fabs(dx_) / kSqrt3 + std::fabs(dy_) <= 1.0f);
            if (!inside_)
                continue;
            const usize i_ =
                (static_cast<usize>(y_) * static_cast<usize>(sizePx) + static_cast<usize>(x_)) * 4u;
            image_.Pixels[i_] = 255;
            image_.Pixels[i_ + 1] = 255;
            image_.Pixels[i_ + 2] = 255;
            image_.Pixels[i_ + 3] = 255;
        }
    }
    return image_;
}

std::vector<Emerald::Vec2> HexCorners(Hex hex, f32 spacing)
{
    const WorldPos center_ = HexToWorld(hex, spacing);
    const f32 size_ = spacing / kSqrt3;
    std::vector<Emerald::Vec2> corners_;
    corners_.reserve(6);
    for (i32 i_ = 0; i_ < 6; ++i_) {
        const f32 angle_ = (3.14159265f / 180.0f) * (60.0f * static_cast<f32>(i_) - 30.0f);
        corners_.emplace_back(center_.m_X + size_ * std::cos(angle_),
                              center_.m_Y + size_ * std::sin(angle_));
    }
    return corners_;
}

void DrawBattlefield(Emerald::Renderer2D& renderer, const Emerald::Sprite& hexSprite,
                     const Emerald::Font& font, const Battle& battle, const FactionView& view,
                     const BattlefieldViewOptions& options)
{
    const Scenario& scenario_ = battle.State().GetScenario();
    const f32 spacing_ = kHexWorldSpacing;
    const f32 hexSize_ = spacing_ / kSqrt3 * 2.0f;
    const ObjectiveDef& objective_ = battle.State().GetObjective();
    const bool revealAll_ = battle.GetPhase() == BattlePhase::Finished;

    for (i32 r_ = 0; r_ < scenario_.m_Height; ++r_) {
        for (i32 q_ = 0; q_ < scenario_.m_Width; ++q_) {
            const Hex hex_{q_, r_};
            const bool visible_ = revealAll_ || view.SeesHex(hex_);
            const Emerald::Vec2 center_ = ToEmerald(HexToWorld(hex_, spacing_));
            renderer.DrawSprite(hexSprite, center_,
                                {.Size = {hexSize_, hexSize_},
                                 .Tint = TerrainColor(scenario_.TerrainAt(hex_), visible_)});
            DrawTerrainMarks(renderer, center_, scenario_.TerrainAt(hex_), spacing_, visible_);
            if (options.m_ShowGrid) {
                renderer.DrawPolygon(HexCorners(hex_, spacing_), {0.08f, 0.10f, 0.08f, 0.85f});
            }
        }
    }

    const Emerald::Vec2 objectiveCenter_ = ToEmerald(HexToWorld(objective_.m_Hex, spacing_));
    renderer.DrawCircle(objectiveCenter_, spacing_ * 0.42f, {1.0f, 0.86f, 0.18f, 1.0f}, 24);
    renderer.DrawCircle(objectiveCenter_, spacing_ * 0.30f, {1.0f, 0.78f, 0.12f, 1.0f}, 20);
    renderer.FillRect(objectiveCenter_ + Emerald::Vec2(-2.0f, -16.0f), {4.0f, 18.0f},
                      {0.95f, 0.82f, 0.15f, 1.0f});
    renderer.FillRect(objectiveCenter_ + Emerald::Vec2(2.0f, -16.0f), {12.0f, 8.0f},
                      {0.95f, 0.35f, 0.18f, 1.0f});
    char holdText_[32];
    std::snprintf(holdText_, sizeof(holdText_), "Hold %d/%d",
                  battle.State().GetObjectiveHoldTurns(),
                  battle.State().GetRules().m_Objective.m_HoldTurns);
    renderer.DrawString(font, holdText_, objectiveCenter_ + Emerald::Vec2(0.0f, 18.0f),
                        {1.0f, 0.92f, 0.45f, 1.0f}, 0.9f / std::max(0.2f, options.m_PixelsPerUnit),
                        Emerald::TextAlign::Center);

    for (std::size_t i_ = 1; i_ < options.m_PathPreview.size(); ++i_) {
        const Emerald::Vec2 a_ = ToEmerald(HexToWorld(options.m_PathPreview[i_ - 1], spacing_));
        const Emerald::Vec2 b_ = ToEmerald(HexToWorld(options.m_PathPreview[i_], spacing_));
        const Emerald::Vec2 delta_ = b_ - a_;
        const f32 length_ = std::sqrt(delta_.x * delta_.x + delta_.y * delta_.y);
        if (length_ < 1.0f)
            continue;
        const Emerald::Vec2 dir_{delta_.x / length_, delta_.y / length_};
        const Emerald::Vec2 n_{-dir_.y * 1.4f, dir_.x * 1.4f};
        for (f32 t_ = 0.0f; t_ < length_; t_ += 9.0f) {
            const f32 t1_ = std::min(length_, t_ + 5.5f);
            const Emerald::Vec4 gold_{1.0f, 0.90f, 0.35f, 1.0f};
            renderer.DrawLine(a_ + dir_ * t_, a_ + dir_ * t1_, gold_);
            renderer.DrawLine(a_ + dir_ * t_ + n_, a_ + dir_ * t1_ + n_, gold_);
            renderer.DrawLine(a_ + dir_ * t_ - n_, a_ + dir_ * t1_ - n_, gold_);
        }
    }
    if (options.m_HasPathDest) {
        renderer.DrawCircle(ToEmerald(HexToWorld(options.m_PathDest, spacing_)), spacing_ * 0.22f,
                            {0.95f, 0.90f, 0.20f, 1.0f}, 14);
    }
    if (options.m_HasHover && scenario_.Contains(options.m_HoverHex)) {
        renderer.DrawPolygon(HexCorners(options.m_HoverHex, spacing_), {1.0f, 1.0f, 1.0f, 0.9f});
    }

    for (const RememberedContact& contact_ : view.m_Remembered) {
        if (view.FindVisibleEnemy(contact_.m_Id) != nullptr)
            continue;
        renderer.DrawCircle(ToEmerald(HexToWorld(contact_.m_LastHex, spacing_)), 8.0f,
                            {0.7f, 0.7f, 0.7f, 0.7f}, 12);
    }

    auto drawUnit_ = [&](i32 id, i32 side, Hex hex, i32 facing, Formation formation, i32 strength,
                         bool routed, bool insetCross) {
        const Emerald::Vec2 center_ = ToEmerald(HexToWorld(hex, spacing_));
        const f32 textScale_ = 1.0f / std::max(0.2f, options.m_PixelsPerUnit);
        if (!options.m_ShowCounters)
            DrawFormationGlyph(renderer, center_, facing, formation, strength, SideColor(side),
                               routed);
        if (options.m_ShowFacing) {
            const WorldPos tipWorld_ = HexToWorld(Neighbor(hex, facing), spacing_);
            const Emerald::Vec2 tip_ = ToEmerald(tipWorld_);
            renderer.DrawLine(center_, center_ + (tip_ - center_) * 0.45f, SideColor(side));
        }
        if (options.m_ShowCounters) {
            const f32 width_ = spacing_ * 0.76f;
            const f32 height_ = spacing_ * 0.46f;
            const Emerald::Vec2 topLeft_ = center_ - Emerald::Vec2(width_ * 0.5f, height_ * 0.5f);
            Emerald::Vec4 fill_ = SideColor(side);
            if (routed)
                fill_ = {0.45f, 0.45f, 0.45f, 1.0f};
            renderer.FillPanel(topLeft_, {width_, height_}, fill_, {0.92f, 0.94f, 0.90f, 1.0f});
            const f32 crossRight_ = insetCross ? width_ * 0.58f : width_ - 5.0f;
            renderer.DrawLine(topLeft_ + Emerald::Vec2(5.0f, 4.0f),
                              topLeft_ + Emerald::Vec2(crossRight_, height_ - 4.0f),
                              {0.95f, 0.95f, 0.92f, 1.0f});
            renderer.DrawLine(topLeft_ + Emerald::Vec2(crossRight_, 4.0f),
                              topLeft_ + Emerald::Vec2(5.0f, height_ - 4.0f),
                              {0.95f, 0.95f, 0.92f, 1.0f});
            char label_[16];
            if (strength > 0)
                std::snprintf(label_, sizeof(label_), "%d", strength);
            else
                std::snprintf(label_, sizeof(label_), "%d", id);
            renderer.DrawString(font, label_, center_ + Emerald::Vec2(0.0f, height_ * 0.5f + 2.0f),
                                {0.98f, 0.98f, 0.94f, 1.0f}, textScale_ * 0.7f,
                                Emerald::TextAlign::Center);
        }
        if (id == options.m_SelectedUnit)
            renderer.DrawCircle(center_, spacing_ * 0.40f, {1.0f, 1.0f, 0.4f, 1.0f}, 20);
        if (routed)
            renderer.DrawCircle(center_, spacing_ * 0.44f, {0.9f, 0.3f, 0.3f, 0.9f}, 16);
    };

    auto drawMorale_ = [&](Hex hex, MoraleBand moraleBand) {
        const Emerald::Vec2 center_ = ToEmerald(HexToWorld(hex, spacing_));
        const f32 width_ = spacing_ * 0.76f;
        const f32 height_ = spacing_ * 0.46f;
        const Emerald::Vec2 topLeft_ = center_ - Emerald::Vec2(width_ * 0.5f, height_ * 0.5f);
        DrawMoraleBadge(renderer, topLeft_, width_, height_, options.m_PixelsPerUnit, moraleBand);
    };

    for (const OwnUnitView& unit_ : view.m_OwnUnits) {
        const UnitState* live_ = battle.State().FindUnit(unit_.m_Id);
        if (live_ != nullptr && (live_->m_Withdrawn || live_->m_Destroyed))
            continue;
        drawUnit_(unit_.m_Id, unit_.m_Side, unit_.m_Hex, unit_.m_Facing, unit_.m_Formation,
                  unit_.m_Strength, unit_.m_Routed, options.m_ShowMorale && options.m_ShowCounters);
    }
    if (revealAll_) {
        for (const UnitState& unit_ : battle.State().GetUnits()) {
            if (unit_.m_Withdrawn || unit_.m_Destroyed || unit_.m_Surrendered)
                continue;
            if (unit_.m_Side == view.m_Side)
                continue;
            drawUnit_(unit_.m_Id, unit_.m_Side, unit_.m_Hex, unit_.m_Facing, unit_.m_Formation,
                      unit_.m_Strength, unit_.m_Routed, false);
        }
    } else {
        for (const VisibleEnemyView& enemy_ : view.m_VisibleEnemies) {
            drawUnit_(enemy_.m_Id, enemy_.m_Side, enemy_.m_Hex, enemy_.m_Facing, enemy_.m_Formation,
                      0, false, false);
        }
    }

    if (options.m_ShowMorale && options.m_ShowCounters) {
        for (const OwnUnitView& unit_ : view.m_OwnUnits) {
            const UnitState* live_ = battle.State().FindUnit(unit_.m_Id);
            if (live_ != nullptr && (live_->m_Withdrawn || live_->m_Destroyed))
                continue;
            drawMorale_(unit_.m_Hex, unit_.m_MoraleBand);
        }
    }
}

} // namespace NationUnborn
