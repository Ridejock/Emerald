#pragma once

// Placeholder hex and formation drawing. Uses batched sprites plus polygon
// outlines. No rendering-pipeline changes and no committed PNG assets.

#include <vector>

#include <Emerald/Emerald.h>

#include "NationUnborn/Battle.h"
#include "NationUnborn/Fog.h"
#include "NationUnborn/Hex.h"

namespace NationUnborn {

inline constexpr f32 kHexWorldSpacing = 48.0f;

struct BattlefieldViewOptions {
    bool m_ShowGrid = true;
    bool m_ShowCounters = true;
    bool m_ShowFacing = true;
    bool m_ShowMorale = true;
    i32 m_SelectedUnit = 0;
    Hex m_HoverHex{};
    bool m_HasHover = false;
    std::vector<Hex> m_PathPreview;
    Hex m_PathDest{};
    bool m_HasPathDest = false;
    f32 m_PixelsPerUnit = 1.0f;
};

[[nodiscard]] Emerald::Image MakeHexFillImage(i32 sizePx);
[[nodiscard]] std::vector<Emerald::Vec2> HexCorners(Hex hex, f32 spacing);

void DrawBattlefield(Emerald::Renderer2D& renderer, const Emerald::Sprite& hexSprite,
                     const Emerald::Font& font, const Battle& battle, const FactionView& view,
                     const BattlefieldViewOptions& options);

} // namespace NationUnborn
