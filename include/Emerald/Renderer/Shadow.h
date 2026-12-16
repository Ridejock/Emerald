#pragma once

// Blob / drop shadows for Renderer2D. The game passes the ground point and the height; nothing
// here queries physics. Renderer2D::DrawShadow turns these options into one unlit alpha sprite.

#include "Emerald/Core/Defines.h"
#include "Emerald/Math/Common.h"
#include "Emerald/Math/Vec2.h"
#include "Emerald/Math/Vec4.h"
#include "Emerald/Renderer/Sprite.h"

namespace Emerald {

// How DrawShadow squashes and fades a sprite. Member order is the designated-initializer order.
// Tint is alignas(16); MSVC's C4324 is switched off for this struct only, as for SpriteOptions.
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
struct ShadowOptions {
    Vec2 Offset{};           // added to position
    Vec2 Scale{1.0f, 0.35f}; // squashes the source size
    Vec4 Tint{0.0f, 0.0f, 0.0f, 0.45f};
    Sprite Blob{};             // empty Source: use the character sprite's alpha
    f32 Height = 0.0f;         // 0 = on the ground
    f32 MaxHeight = 64.0f;     // at this height, scale/alpha reach the mins
    Vec2 MinScale{0.4f, 0.4f}; // multiplied with Scale at MaxHeight
    f32 MinAlpha = 0.0f;
    bool PixelSnap = true;
};
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

// CPU-side shadow helpers. Unit-tested without a GPU; DrawShadow uses the same numbers.
namespace ShadowMath {

// 1 at height 0 (and below), 0 at and beyond maxHeight. maxHeight <= 0: no fade, returns 1.
[[nodiscard]] constexpr f32 HeightFactor(f32 height, f32 maxHeight)
{
    if (maxHeight <= 0.0f)
        return 1.0f;
    return 1.0f - Clamp(height / maxHeight, 0.0f, 1.0f);
}

} // namespace ShadowMath

} // namespace Emerald
