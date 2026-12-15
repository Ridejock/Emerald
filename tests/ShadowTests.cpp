// ShadowMath and Renderer2D::DrawShadow, without a GPU. Recording only fills vectors.

#include <Emerald/Renderer/Renderer2D.h>
#include <Emerald/Renderer/Shadow.h>
#include <Emerald/Renderer/Texture.h>

#include "Test.h"

using namespace Emerald;

TEST(ShadowHeightFactor)
{
    CHECK(ShadowMath::HeightFactor(0.0f, 64.0f) == 1.0f);  // on the ground
    CHECK(ShadowMath::HeightFactor(-8.0f, 64.0f) == 1.0f); // below ground stays full
    CHECK(ShadowMath::HeightFactor(32.0f, 64.0f) == 0.5f); // halfway
    CHECK(ShadowMath::HeightFactor(64.0f, 64.0f) == 0.0f); // at MaxHeight
    CHECK(ShadowMath::HeightFactor(96.0f, 64.0f) == 0.0f); // beyond MaxHeight
    CHECK(ShadowMath::HeightFactor(12.0f, 0.0f) == 1.0f);  // no range: no fade
    CHECK(ShadowMath::HeightFactor(12.0f, -4.0f) == 1.0f);
}

TEST(DrawShadowQuad)
{
    const Texture texture = Texture::CreateWithoutGpu(100, 50);
    const Sprite sprite{&texture, {{10.0f, 5.0f}, {20.0f, 10.0f}}};
    Renderer2D r;
    r.Begin(Mat4::Identity());
    // On the ground, centered: 20 x 10 times the default scale (1, 0.35) = 20 x 3.5.
    r.DrawShadow(sprite, {0.0f, 0.0f}, {}, {.PixelSnap = false});
    r.End();

    const auto v = r.GetSpriteVertices();
    CHECK(v.size() == 6);
    CHECK_NEAR(v[0].Position, Vec2(-10.0f, -1.75f));
    CHECK_NEAR(v[2].Position, Vec2(10.0f, 1.75f));
    CHECK_NEAR(v[5].Position, Vec2(-10.0f, 1.75f));
    CHECK(v[3].Position == v[0].Position && v[4].Position == v[2].Position);
    // Same region as the source sprite, so a frame and a flip match the character.
    CHECK_NEAR(v[0].TexCoord, Vec2(0.1f, 0.1f));
    CHECK_NEAR(v[2].TexCoord, Vec2(0.3f, 0.3f));
    CHECK(v[0].Color == Renderer2D::PackColor({0.0f, 0.0f, 0.0f, 0.45f}));

    const auto commands = r.GetCommands();
    CHECK(commands.size() == 1);
    CHECK(commands[0].Type == Renderer2D::CommandType::Sprites);
    CHECK(commands[0].VertexCount == 6);
    CHECK(!commands[0].Lit && commands[0].NormalId == 0);
    CHECK(commands[0].Blend == BlendMode::Alpha);
    CHECK(commands[0].TextureId == texture.GetId());
}

TEST(DrawShadowHeightFade)
{
    const Texture texture = Texture::CreateWithoutGpu(100, 50);
    const Sprite sprite{&texture, {{10.0f, 5.0f}, {20.0f, 10.0f}}};
    Renderer2D r;
    r.Begin(Mat4::Identity());
    // Halfway up: scale fades toward MinScale (0.4), alpha toward MinAlpha (0).
    // size = (20, 10) * (1, 0.35) * 0.7 = (14, 2.45).
    r.DrawShadow(sprite, {0.0f, 0.0f}, {}, {.Height = 32.0f, .PixelSnap = false});
    // At MaxHeight the mins are reached; past it they stay there.
    r.DrawShadow(sprite, {100.0f, 0.0f}, {}, {.Height = 64.0f, .PixelSnap = false});
    r.DrawShadow(sprite, {200.0f, 0.0f}, {}, {.Height = 90.0f, .PixelSnap = false});
    // maxHeight <= 0 does not fade, even when Height is large.
    r.DrawShadow(sprite, {300.0f, 0.0f}, {},
                 {.Height = 40.0f, .MaxHeight = 0.0f, .PixelSnap = false});
    r.End();

    const auto v = r.GetSpriteVertices();
    CHECK(v.size() == 24);
    CHECK_NEAR(v[0].Position, Vec2(-7.0f, -1.225f));
    CHECK_NEAR(v[2].Position, Vec2(7.0f, 1.225f));
    const f32 midAlpha = Lerp(0.0f, 0.45f, 0.5f);
    CHECK_NEAR(midAlpha, 0.225f);
    CHECK(v[0].Color == Renderer2D::PackColor({0.0f, 0.0f, 0.0f, midAlpha}));

    // 20 x 3.5 * 0.4 = 8 x 1.4, centered on x = 100 and x = 200.
    CHECK_NEAR(v[6].Position, Vec2(96.0f, -0.7f));
    CHECK_NEAR(v[8].Position, Vec2(104.0f, 0.7f));
    CHECK(v[6].Color == Renderer2D::PackColor({0.0f, 0.0f, 0.0f, 0.0f}));
    CHECK_NEAR(v[12].Position, Vec2(196.0f, -0.7f));
    CHECK_NEAR(v[14].Position, Vec2(204.0f, 0.7f));
    // No fade: the ground-sized quad, centered on x = 300.
    CHECK_NEAR(v[18].Position, Vec2(290.0f, -1.75f));
    CHECK_NEAR(v[20].Position, Vec2(310.0f, 1.75f));
    CHECK(v[18].Color == Renderer2D::PackColor({0.0f, 0.0f, 0.0f, 0.45f}));
}

TEST(DrawShadowPlacement)
{
    const Texture texture = Texture::CreateWithoutGpu(10, 10);
    Renderer2D r;
    r.Begin(Mat4::Identity());
    // Offset, explicit size (the sprite Scale is not applied again), origin at the top-left.
    const Sprite sprite = Sprite::FromTexture(texture);
    r.DrawShadow(sprite, {10.0f, 20.0f},
                 {.Size = {8.0f, 4.0f}, .Scale = {9.0f, 9.0f}, .Origin = {0.0f, 0.0f}},
                 {.Offset = {3.0f, -2.0f}, .PixelSnap = false});
    // No explicit size: region 10 x 10 times the sprite scale, then the shadow scale.
    r.DrawShadow(sprite, {0.0f, 0.0f}, {.Scale = {2.0f, 2.0f}, .Origin = {0.0f, 0.0f}},
                 {.PixelSnap = false});
    // Flip and rotation are the sprite's. Pixel snap is the shadow's, not the sprite's.
    r.DrawShadow(sprite, {0.0f, 0.0f},
                 {.Rotation = HalfPi, .FlipX = true, .FlipY = true, .PixelSnap = false},
                 {.PixelSnap = false});
    // Sprite asks to snap; the shadow does not. Top-left stays at 10.3 - 5, 7.6 - 1.75.
    r.DrawShadow(sprite, {10.3f, 7.6f}, {.PixelSnap = true}, {.PixelSnap = false});
    // Shadow snaps. Top-left (5.3, 5.85) rounds to (5, 6); the quad is still 10 x 3.5.
    r.DrawShadow(sprite, {10.3f, 7.6f}, {.PixelSnap = false}, {.PixelSnap = true});
    r.End();

    const auto v = r.GetSpriteVertices();
    CHECK(v.size() == 30);
    // 8 x 4 * (1, 0.35) = 8 x 1.4, top-left at (13, 18).
    CHECK_NEAR(v[0].Position, Vec2(13.0f, 18.0f));
    CHECK_NEAR(v[2].Position, Vec2(21.0f, 19.4f));
    // 20 x 20 * (1, 0.35) = 20 x 7, top-left at the origin.
    CHECK_NEAR(v[6].Position, Vec2(0.0f, 0.0f));
    CHECK_NEAR(v[8].Position, Vec2(20.0f, 7.0f));
    CHECK_NEAR(v[12].TexCoord, Vec2(1.0f, 1.0f)); // flipped: top-left shows the opposite corner
    CHECK_NEAR(v[14].TexCoord, Vec2(0.0f, 0.0f));
    CHECK_NEAR_EPS(v[12].CosSin, Vec2(0.0f, 1.0f), 1e-4f); // quarter turn
    CHECK_NEAR(v[18].Position, Vec2(5.3f, 5.85f));         // not snapped
    // Snapped top-left (5, 6); size 10 x 3.5, so the quad runs to (15, 9.5).
    CHECK_NEAR(v[24].Position, Vec2(5.0f, 6.0f));
    CHECK_NEAR(v[26].Position, Vec2(15.0f, 9.5f));
}

TEST(DrawShadowForcesUnlitAlpha)
{
    const Texture texture = Texture::CreateWithoutGpu(8, 8);
    const Texture normal = Texture::CreateWithoutGpu(8, 8);
    Renderer2D r;
    r.SetLightingEnabled(true);
    r.Begin(Mat4::Identity());
    r.SetBlendMode(BlendMode::Additive);
    const Sprite sprite = Sprite::FromTexture(texture);
    r.DrawShadow(sprite, {0.0f, 0.0f}, {.NormalMap = &normal}, {.PixelSnap = false});
    CHECK(r.IsLightingEnabled());
    CHECK(r.GetBlendMode() == BlendMode::Additive);
    r.DrawSprite(sprite, {20.0f, 0.0f}, {.NormalMap = &normal});
    r.End();

    const auto c = r.GetCommands();
    CHECK(c.size() == 2);
    if (c.size() != 2)
        return;
    CHECK(!c[0].Lit && c[0].NormalId == 0 && c[0].Blend == BlendMode::Alpha);
    CHECK(c[0].TextureId == texture.GetId() && c[0].VertexCount == 6);
    CHECK(c[1].Lit && c[1].NormalId == normal.GetId() && c[1].Blend == BlendMode::Additive);
}

TEST(DrawShadowSource)
{
    const Texture character = Texture::CreateWithoutGpu(16, 16);
    const Texture blob = Texture::CreateWithoutGpu(8, 8);
    const Sprite sprite{&character, {{0.0f, 0.0f}, {16.0f, 16.0f}}};
    const Sprite blobSprite{&blob, {{0.0f, 0.0f}, {8.0f, 8.0f}}};

    Renderer2D r;
    r.SetLightingEnabled(true);
    r.Begin(Mat4::Identity());
    r.SetBlendMode(BlendMode::Additive);
    r.DrawShadow(Sprite{}, {0.0f, 0.0f}); // neither sprite nor blob has a texture
    r.DrawShadow(Sprite{}, {0.0f, 0.0f}, {}, {.Blob = Sprite{}});
    CHECK(r.GetSpriteVertices().empty());
    CHECK(r.IsLightingEnabled());
    CHECK(r.GetBlendMode() == BlendMode::Additive);

    r.DrawShadow(sprite, {0.0f, 0.0f}, {}, {.Blob = blobSprite, .PixelSnap = false});
    r.End();

    const auto c = r.GetCommands();
    CHECK(c.size() == 1);
    CHECK(c[0].TextureId == blob.GetId());
    // The blob's own region, squashed by the default scale: 8 x 8 * (1, 0.35) = 8 x 2.8.
    const auto v = r.GetSpriteVertices();
    CHECK(v.size() == 6);
    CHECK_NEAR(v[0].Position, Vec2(-4.0f, -1.4f));
    CHECK_NEAR(v[2].Position, Vec2(4.0f, 1.4f));
    CHECK_NEAR(v[2].TexCoord, Vec2(1.0f, 1.0f));
}
