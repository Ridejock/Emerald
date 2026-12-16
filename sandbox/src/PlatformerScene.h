#pragma once

// The platformer scene (Emerald/Physics/Platformer.h): the hero runs and jumps through
// sandbox/assets/tilemaps/platformer.tmj (made by tools/tilemaps/make_platformer.py): flat
// ground, 45 and 22.5 degree slopes, one-way platforms, a gap for coyote time and a step for the
// jump buffer. The physics runs in OnFixedUpdate; a HUD shows the body's state and timers, a
// trail shows the path (green: grounded, yellow: in coyote time, white: in the air).
//
// A / D, arrows, d-pad or left stick run; Space / Z / gamepad South (Cross) jumps (hold for
// higher); down + jump drops through a one-way platform; R / Back respawns; O shows the
// collision; I toggles render interpolation (the hero and the camera are drawn between fixed
// steps: compare on a 144 Hz+ monitor); H toggles the drop shadow (on at start, or with
// --shadows); M / Start pauses; T fades to the camera demo.
//
// Game feel is tuned live with the Tweak variables below (PlatformerFeel; F1 shows the ImGui
// panels in builds with ImGui, and the Tweaks window's Save writes sandbox/assets/tweaks.json,
// loaded at the next start).

#include <array>
#include <cmath>
#include <string>

#include <Emerald/Emerald.h>

#include "Shared.h"

#if EMERALD_WITH_IMGUI
#include <imgui.h>
#endif

// The game-feel values as Tweaks. Members of the scene, so the Tweaks panel shows them while the
// platformer runs; values changed in the panel are remembered when the scene is left.
struct PlatformerFeel {
    using Tweak = Emerald::Tweak<f32>;
    static constexpr Emerald::PlatformerTunables kDefaults{};
    static constexpr const char* kFeel = "Platformer feel";
    static constexpr const char* kLook = "Platformer look";

    Tweak Gravity{kFeel, "Gravity (px/s2)", kDefaults.Gravity, {200.0f, 4000.0f}};
    // The jump as a height (v^2 / 2g): changing gravity keeps it, and only changes how floaty
    // the jump feels.
    Tweak JumpHeight{kFeel,
                     "Jump height (px)",
                     kDefaults.JumpVelocity* kDefaults.JumpVelocity / (2.0f * kDefaults.Gravity),
                     {8.0f, 160.0f}};
    Tweak JumpCut{kFeel, "Jump cut (early release)", kDefaults.JumpCut, {0.0f, 1.0f}};
    Tweak MaxFallSpeed{kFeel, "Max fall speed", kDefaults.MaxFallSpeed, {50.0f, 1000.0f}};
    Tweak RunSpeed{kFeel, "Run speed", kDefaults.RunSpeed, {20.0f, 400.0f}};
    Tweak GroundAccel{kFeel, "Ground accel", kDefaults.GroundAccel, {100.0f, 8000.0f}};
    Tweak GroundDecel{kFeel, "Ground decel", kDefaults.GroundDecel, {100.0f, 8000.0f}};
    Tweak TurnAccel{kFeel, "Turn accel (ground)", kDefaults.TurnAccel, {100.0f, 8000.0f}};
    Tweak AirAccel{kFeel, "Air accel", kDefaults.AirAccel, {0.0f, 8000.0f}};
    Tweak CoyoteTime{kFeel, "Coyote time (s)", kDefaults.CoyoteTime, {0.0f, 0.5f}};
    Tweak JumpBuffer{kFeel, "Jump buffer (s)", kDefaults.JumpBuffer, {0.0f, 0.5f}};
    Tweak SnapDown{kFeel, "Snap down (px)", kDefaults.SnapDown, {0.0f, 16.0f}};
    Tweak DropThrough{kFeel, "Drop-through time (s)", kDefaults.DropThroughTime, {0.0f, 0.5f}};

    Emerald::Tweak<bool> ShowTrail{kLook, "Show trail", true};
    Emerald::Tweak<i32> TrailSteps{kLook, "Trail length (steps)", 360, {10, 360}};
    Emerald::Tweak<Emerald::Vec4> Sky{kLook, "Sky", {0.36f, 0.62f, 0.86f, 1.0f}};

    // The physics values (just the defaults in builds without ImGui).
    [[nodiscard]] Emerald::PlatformerTunables GetTunables() const
    {
        Emerald::PlatformerTunables t{.Gravity = Gravity,
                                      .MaxFallSpeed = MaxFallSpeed,
                                      .RunSpeed = RunSpeed,
                                      .GroundAccel = GroundAccel,
                                      .GroundDecel = GroundDecel,
                                      .TurnAccel = TurnAccel,
                                      .AirAccel = AirAccel,
                                      .JumpVelocity = 0.0f,
                                      .JumpCut = JumpCut,
                                      .CoyoteTime = CoyoteTime,
                                      .JumpBuffer = JumpBuffer,
                                      .SnapDown = SnapDown,
                                      .DropThroughTime = DropThrough};
        t.JumpVelocity = std::sqrt(2.0f * t.Gravity * JumpHeight.Get());
        return t;
    }
};

class PlatformerScene final : public Emerald::Scene {
public:
    using Vec2 = Emerald::Vec2;
    using Vec4 = Emerald::Vec4;

    explicit PlatformerScene(SandboxShared& shared) : Scene("Platformer"), m_Shared(shared)
    {
        m_Map = shared.App.GetAssets().Load<Emerald::Tilemap>("tilemaps/platformer.tmj");
        m_Camera.SetZoom(3.0f);
        m_Camera.GetFollowParams() = {.DeadZone = {20.0f, 12.0f}, .Damping = 6.0f};
        m_Camera.SetPixelSnap(true); // whole screen pixels after the interpolation blend
        m_ShowCollision = shared.Options.Collision;
        m_ShowShadows = shared.Options.Shadows;
        if (const Emerald::MapObject* spawn = m_Map->FindObject("spawn"))
            m_Checkpoint = spawn->Position;
        Respawn();
        if (m_Shared.Hero)
            m_Animator.Play(m_Shared.Hero->GetAnimation("idle"));
    }

    // Physics at the fixed rate: the same input always gives the same path.
    void OnFixedUpdate(f32 dt) override
    {
        m_Feet.BeginStep(); // render interpolation: where the last step left the hero
        const Emerald::Input& input = m_Shared.App.GetInput();
        const Emerald::PlatformerInput in{.Move = input.GetAxis("MoveX"),
                                          .JumpPressed = input.WasActionPressed("Jump"),
                                          .JumpHeld = input.IsActionDown("Jump"),
                                          .Down = input.GetAxis("MoveY") > 0.5f};
        const bool wasGrounded = m_Body.Grounded;
        m_Tunables = m_Feel.GetTunables();
        Emerald::StepPlatformer(m_Body, in, m_Tunables, *m_Map, dt);

        // What kind of jump it was, for the HUD: off the ground, in coyote time (already in the
        // air), or from the buffer (pressed before landing).
        if (m_Body.Jumped) {
            ++m_Jumps;
            m_Shared.App.GetAudio().Play(m_Shared.Blip, {.Volume = 0.4f * m_Shared.EffectsVolume});
            if (!wasGrounded)
                Popup("coyote jump!", m_CoyoteJumps);
            else if (!in.JumpPressed)
                Popup("buffered jump!", m_BufferedJumps);
        }
        if (m_Body.DroppedThrough)
            Popup("drop through!", m_Drops);
        m_PopupTime = Emerald::Max(m_PopupTime - dt, 0.0f);

        // Checkpoints: the furthest one reached on the ground; falling out of the map goes back.
        if (m_Body.Grounded)
            for (const Emerald::MapLayer& layer : m_Map->GetLayers())
                for (const Emerald::MapObject& o : layer.Objects)
                    if (o.Name == "checkpoint" && m_Body.Position.x >= o.Position.x &&
                        o.Position.x > m_Checkpoint.x)
                        m_Checkpoint = o.Position;
        if (m_Body.Position.y > m_Map->GetBounds().Max.y + 32.0f)
            Respawn();

        if (m_Body.Velocity.x != 0.0f)
            m_FacingLeft = m_Body.Velocity.x < 0.0f;
        if (m_Body.Grounded)
            m_Ground = m_Body.GetFeet();
        m_Feet.Set(m_Body.GetFeet());
        UpdateAnimation(dt);
        AddTrail();
        m_Camera.SetViewSize(m_Shared.GetViewSize());
        m_Camera.SetBounds(m_Map->GetBounds());
        m_Camera.Follow(m_Body.GetFeet(), dt);
        m_Camera.Update(dt);
    }

    void OnUpdate(f32 /*dt*/) override
    {
        const Emerald::Input& input = m_Shared.App.GetInput();
        if (input.WasActionPressed("Menu"))
            GetStack()->Push(m_Shared.Make(SceneId::Pause));
        else if (input.WasActionPressed("Scene"))
            GetStack()->Replace(m_Shared.Make(SceneId::Demo), FadeBlack());
        if (input.WasActionPressed("CameraReset"))
            Respawn();
        if (input.WasActionPressed("Overlay"))
            m_ShowCollision = !m_ShowCollision;
        if (input.WasActionPressed("Interpolate"))
            m_Shared.App.SetInterpolateRendering(!m_Shared.App.IsInterpolatingRendering());
        if (input.WasActionPressed("Shadows"))
            m_ShowShadows = !m_ShowShadows;
    }

    void OnRender2D(Emerald::Renderer2D& r) override
    {
        const Vec2 size = m_Shared.GetViewSize();
        m_Camera.SetViewSize(size);
        m_Camera.SetTargetSize(m_Shared.GetTargetSize());
        m_Camera.SetRenderAlpha(GetRenderAlpha()); // 1 with interpolation off
        DrawWorld(r);
        r.Begin(Emerald::Mat4::OrthoPixelSpace(size.x, size.y));
        DrawLabels(r, size);
        DrawHud(r, size);
        r.End();
    }

    void OnImGui() override
    {
#if EMERALD_WITH_IMGUI
        ImGui::Begin("Emerald"); // appends to the app's window
        if (ImGui::CollapsingHeader("Platformer", ImGuiTreeNodeFlags_DefaultOpen)) {
            const Emerald::PlatformerTunables& t = m_Tunables;
            ImGui::TextUnformatted("Game feel: Tweaks window, \"Platformer feel\"");
            // What the tweaks add up to: the time to the top of a full jump.
            ImGui::Text("Jump velocity %.0f px/s, %.2f s to the top",
                        static_cast<f64>(t.JumpVelocity),
                        static_cast<f64>(t.JumpVelocity / Emerald::Max(t.Gravity, 1.0f)));
            if (ImGui::Button("Respawn"))
                Respawn();
            ImGui::Checkbox("Collision overlay", &m_ShowCollision);
            bool interpolate = m_Shared.App.IsInterpolatingRendering();
            if (ImGui::Checkbox("Render interpolation (I)", &interpolate))
                m_Shared.App.SetInterpolateRendering(interpolate);
            ImGui::Text("Position %.2f, %.2f  velocity %.1f, %.1f",
                        static_cast<f64>(m_Body.Position.x), static_cast<f64>(m_Body.Position.y),
                        static_cast<f64>(m_Body.Velocity.x), static_cast<f64>(m_Body.Velocity.y));
        }
        ImGui::End();
#endif
    }

private:
    static constexpr usize kTrail = 360; // three seconds of fixed steps
    enum class TrailState : u8 { Ground, Coyote, Air };
    struct TrailPoint { // no Vec4 member: its 16-byte alignment would pad this (MSVC C4324)
        Vec2 Feet{};
        TrailState State = TrailState::Air;
    };

    void Respawn()
    {
        m_Body = {.Position = m_Checkpoint - Vec2(0.0f, 7.0f), .HalfSize = {5.0f, 7.0f}};
        m_Camera.SetPosition(m_Checkpoint);
        m_Camera.Snap(); // a jump: no slide back from where the hero fell
        m_Feet.Snap(m_Body.GetFeet());
        m_Ground = m_Body.GetFeet();
        m_TrailCount = 0;
    }

    void Popup(const char* text, u32& counter)
    {
        EM_INFO("Platformer: {} at x {:.0f}", text, static_cast<f64>(m_Body.Position.x));
        m_Popup = text;
        m_PopupTime = 0.8f;
        ++counter;
    }

    // Idle or walk (faster when running faster) on the ground, the jump's middle frame in the air.
    void UpdateAnimation(f32 dt)
    {
        if (!m_Shared.Hero)
            return;
        const f32 speed = std::abs(m_Body.Velocity.x) / m_Tunables.RunSpeed;
        m_Animator.Play(m_Shared.Hero->GetAnimation(speed > 0.05f ? "walk" : "idle"));
        m_Animator.SetSpeed(Emerald::Max(speed, 0.3f));
        m_Animator.Update(dt);
    }

    void AddTrail()
    {
        const TrailState state = m_Body.Grounded             ? TrailState::Ground
                                 : m_Body.CoyoteTimer > 0.0f ? TrailState::Coyote
                                                             : TrailState::Air;
        m_Trail[m_TrailNext] = {.Feet = m_Body.GetFeet(), .State = state};
        m_TrailNext = (m_TrailNext + 1) % kTrail;
        m_TrailCount = Emerald::Min(m_TrailCount + 1, kTrail);
    }

    // The map's layers with the hero drawn where the "Objects" layer is, then the trail and
    // the collision overlay.
    void DrawWorld(Emerald::Renderer2D& r)
    {
        const Emerald::Tilemap& map = *m_Map;
        const Emerald::Rect2D view = m_Camera.GetVisibleBounds();
        r.Begin(m_Camera);
        // A sky (it also covers the app's triangle and quad drawn under every scene).
        r.FillRect(view.Min, view.Max - view.Min, m_Feel.Sky);
        for (usize i = 0; i < map.GetLayers().size(); ++i) {
            if (map.GetLayers()[i].Kind == Emerald::LayerKind::Objects)
                DrawHero(r);
            else if (map.GetLayers()[i].Visible)
                map.DrawLayer(r, i, view);
        }
        const auto steps = static_cast<usize>(Emerald::Max(m_Feel.TrailSteps.Get(), 0));
        const usize trail = m_Feel.ShowTrail ? Emerald::Min(m_TrailCount, steps) : 0;
        for (usize i = 0; i < trail; ++i) {
            const TrailPoint& p = m_Trail[(m_TrailNext + kTrail - 1 - i) % kTrail];
            const Vec4 color = p.State == TrailState::Ground   ? Vec4(0.3f, 1.0f, 0.4f, 0.8f)
                               : p.State == TrailState::Coyote ? Vec4(1.0f, 0.9f, 0.2f, 1.0f)
                                                               : Vec4(1.0f, 1.0f, 1.0f, 0.6f);
            r.FillRect(p.Feet - Vec2(0.5f), Vec2(1.0f), color);
        }
        if (m_ShowCollision) {
            map.DrawCollision(r, view);
            const Emerald::Aabb box = m_Body.GetBox();
            r.DrawRect(box.Min, box.Max - box.Min, {0.3f, 1.0f, 0.4f, 1.0f});
        }
        r.End();
    }

    void DrawHero(Emerald::Renderer2D& r) const
    {
        if (!m_Shared.Hero)
            return;
        const Emerald::SpriteOptions options{
            .Origin = {0.5f, 1.0f}, .FlipX = m_FacingLeft, .PixelSnap = true};
        const Vec2 feet = m_Feet.Get(GetRenderAlpha());
        const Emerald::Sprite frame =
            m_Body.Grounded ? m_Animator.GetSprite() : m_Shared.Hero->Get("hero_jump_1");
        if (m_ShowShadows) {
            // Y is down, so the height above the last ground contact is ground Y minus feet Y.
            // In the air the shadow stays at that contact and shrinks as the jump rises.
            const bool inAir = !m_Body.Grounded;
            Emerald::ShadowOptions shadow;
            shadow.Offset = {0.0f, 1.0f}; // one pixel under the feet
            shadow.Height = inAir ? Emerald::Max(m_Ground.y - feet.y, 0.0f) : 0.0f;
            r.DrawShadow(frame, inAir ? m_Ground : feet, options, shadow);
        }
        r.DrawSprite(frame, feet, options);
    }

    // The map's "label" objects as crisp screen-space text above each part of the level.
    void DrawLabels(Emerald::Renderer2D& r, Vec2 size) const
    {
        if (!m_Shared.SmallFont)
            return;
        const Vec2 scale = size / m_Shared.GetTargetSize(); // target pixels -> window units
        for (const Emerald::MapLayer& layer : m_Map->GetLayers())
            for (const Emerald::MapObject& o : layer.Objects)
                if (o.Type == "label")
                    r.DrawString(*m_Shared.SmallFont, o.Props.GetString("text"),
                                 m_Camera.WorldToScreen(o.Position) * scale,
                                 {1.0f, 1.0f, 0.85f, 0.9f}, 1.0f, Emerald::TextAlign::Center);
        if (m_PopupTime > 0.0f) {
            const Vec2 at = m_Camera.WorldToScreen(m_Body.Position - Vec2(0.0f, 20.0f)) * scale;
            r.DrawString(*m_Shared.SmallFont, m_Popup, at, {1.0f, 0.85f, 0.3f, m_PopupTime}, 1.0f,
                         Emerald::TextAlign::Center);
        }
    }

    // A small panel: state flags, the three timers as bars, counters, and a help line.
    void DrawHud(Emerald::Renderer2D& r, Vec2 size) const
    {
        if (!m_Shared.SmallFont)
            return;
        const Emerald::Font& font = *m_Shared.SmallFont;
        const Vec4 text{1.0f, 1.0f, 1.0f, 0.95f};
        const Vec4 on{0.4f, 1.0f, 0.5f, 1.0f};
        const Vec4 off{0.6f, 0.6f, 0.65f, 0.8f};
        r.FillRect({8.0f, 8.0f}, {300.0f, 112.0f}, {0.0f, 0.0f, 0.0f, 0.6f});
        f32 y = 16.0f;
        r.DrawString(font, "PLATFORMER (fixed step)", {16.0f, y}, text);
        y += 14.0f;
        const auto flag = [&](const char* name, bool value, f32 x) {
            r.DrawString(font, name, {x, y}, value ? on : off);
        };
        flag("grounded", m_Body.Grounded, 16.0f);
        flag("slope", m_Body.OnSlope, 110.0f);
        flag("one-way", m_Body.OnOneWay, 172.0f);
        flag("rising", m_Body.Rising, 246.0f);
        y += 14.0f;
        const auto bar = [&](const char* name, f32 value, f32 full, Vec4 color) {
            r.DrawString(font, name, {16.0f, y}, text);
            const f32 width =
                150.0f * (full > 0.0f ? Emerald::Clamp(value / full, 0.0f, 1.0f) : 0.0f);
            r.DrawRect({90.0f, y}, {150.0f, 8.0f}, {1.0f, 1.0f, 1.0f, 0.4f});
            r.FillRect({90.0f, y}, {width, 8.0f}, color);
            r.DrawString(font, std::to_string(static_cast<i32>(value * 1000.0f)) + " ms",
                         {248.0f, y}, text);
            y += 14.0f;
        };
        bar("coyote", m_Body.CoyoteTimer, m_Tunables.CoyoteTime, {1.0f, 0.9f, 0.2f, 1.0f});
        bar("buffer", m_Body.BufferTimer, m_Tunables.JumpBuffer, {0.3f, 0.8f, 1.0f, 1.0f});
        bar("drop", m_Body.DropTimer, m_Tunables.DropThroughTime, {1.0f, 0.5f, 0.3f, 1.0f});
        r.DrawString(font,
                     "jumps " + std::to_string(m_Jumps) + "  coyote " +
                         std::to_string(m_CoyoteJumps) + "  buffered " +
                         std::to_string(m_BufferedJumps) + "  drops " + std::to_string(m_Drops),
                     {16.0f, y}, text);
        y += 14.0f;
        r.DrawString(font,
                     "speed " + std::to_string(static_cast<i32>(m_Body.Velocity.x)) + ", " +
                         std::to_string(static_cast<i32>(m_Body.Velocity.y)) + " px/s",
                     {16.0f, y}, text);
        r.DrawString(font,
                     m_Shared.App.IsInterpolatingRendering() ? "interpolation ON (I)"
                                                             : "interpolation OFF (I)",
                     {160.0f, y}, m_Shared.App.IsInterpolatingRendering() ? on : off);
        r.DrawString(font,
                     "Platformer: A/D run, Space/Cross jump (hold: higher), down+jump drops "
                     "through, R respawn, O collision, H shadow, M pause, T camera demo",
                     {12.0f, size.y - 20.0f}, {1.0f, 1.0f, 1.0f, 0.9f});
    }

    SandboxShared& m_Shared;
    Emerald::AssetHandle<Emerald::Tilemap> m_Map;
    Emerald::Camera2D m_Camera;
    Emerald::PlatformerBody m_Body;
    Emerald::Interpolated<Vec2> m_Feet; // the hero's feet at the last two steps (drawing)
    Vec2 m_Ground{};                    // last grounded feet: where the shadow sits in the air
    PlatformerFeel m_Feel;              // F1: the Tweaks window
    Emerald::PlatformerTunables m_Tunables = m_Feel.GetTunables(); // this step's
    Vec2 m_Checkpoint{64.0f, 64.0f};                               // feet position to respawn at
    Emerald::Animator m_Animator;
    bool m_FacingLeft = false;
    bool m_ShowCollision = false;
    bool m_ShowShadows = true;
    std::array<TrailPoint, kTrail> m_Trail{};
    usize m_TrailNext = 0;
    usize m_TrailCount = 0;
    std::string m_Popup;
    f32 m_PopupTime = 0.0f;
    u32 m_Jumps = 0;
    u32 m_CoyoteJumps = 0;
    u32 m_BufferedJumps = 0;
    u32 m_Drops = 0;
};
