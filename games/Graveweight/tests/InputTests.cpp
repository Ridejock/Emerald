#include "Test.h"

#include <Emerald/Input/Gamepads.h>
#include <Emerald/Input/Input.h>
#include <Emerald/Input/Keyboard.h>
#include <Emerald/Input/Mouse.h>
#include <Emerald/Renderer/Camera2D.h>

#include "InputMap.h"
#include "Sim/Arena.h"

using namespace Graveweight;

TEST(StickAimBeatsMouseAndMove)
{
    AimIntent intent_{};
    intent_.Move = {1.0f, 0.0f};
    intent_.Stick = {0.0f, -1.0f};
    intent_.StickActive = true;
    intent_.MouseAvailable = true;
    intent_.MouseMoved = true;
    intent_.MouseWorld = {80.0f, 0.0f};
    intent_.PlayerWorld = {0.0f, 0.0f};
    intent_.CurrentFacing = {1.0f, 0.0f};

    const AimResult aim_ = ResolveAim(intent_, AimDevice::Mouse);
    CHECK(aim_.HasAim);
    CHECK(aim_.Device == AimDevice::Stick);
    CHECK(aim_.Direction.y < -0.9f);
}

TEST(GamepadMoveReleasesMouseAim)
{
    AimIntent intent_{};
    intent_.Move = {0.0f, 1.0f};
    intent_.MouseAvailable = true;
    intent_.MouseMoved = false;
    intent_.GamepadMoveActive = true;
    intent_.MouseWorld = {40.0f, 0.0f};
    intent_.PlayerWorld = {0.0f, 0.0f};
    intent_.CurrentFacing = {1.0f, 0.0f};

    const AimResult aim_ = ResolveAim(intent_, AimDevice::Mouse);
    CHECK(aim_.Device == AimDevice::Move);
    CHECK(aim_.Direction.y > 0.9f);
}

TEST(NeutralStickFallsBackToMove)
{
    AimIntent intent_{};
    intent_.Move = {-1.0f, 0.0f};
    intent_.Stick = {0.05f, 0.02f};
    intent_.StickActive = false;
    intent_.CurrentFacing = {0.0f, 1.0f};

    const AimResult aim_ = ResolveAim(intent_, AimDevice::Stick);
    CHECK(aim_.HasAim);
    CHECK(aim_.Device == AimDevice::Move);
    CHECK(aim_.Direction.x < -0.9f);
}

TEST(MouseAimUsesCursorWhenActive)
{
    AimIntent intent_{};
    intent_.MouseAvailable = true;
    intent_.MouseMoved = true;
    intent_.MouseWorld = {0.0f, 40.0f};
    intent_.PlayerWorld = {0.0f, 0.0f};
    intent_.CurrentFacing = {1.0f, 0.0f};

    const AimResult aim_ = ResolveAim(intent_, AimDevice::Mouse);
    CHECK(aim_.HasAim);
    CHECK(aim_.Device == AimDevice::Mouse);
    CHECK(aim_.Direction.y > 0.9f);
}

TEST(ArenaFacesAimIndependentlyOfMove)
{
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    PlayerCommand command_{};
    command_.Move = {1.0f, 0.0f};
    command_.Aim = {0.0f, -1.0f};
    command_.HasAim = true;
    arena_.Step(kFixedStep, command_);
    CHECK(arena_.GetPlayer().m_Body.Facing.y < -0.9f);
    CHECK(arena_.GetPlayer().m_Body.Velocity.x > 0.0f);
}

TEST(AimStickDeadzoneIgnoresDrift)
{
    CHECK(!StickPastDeadzone({0.10f, 0.10f}));
    CHECK(StickPastDeadzone({0.0f, 0.40f}));
}

TEST(MouseClicksMapToLightAndHeavyAttack)
{
    Emerald::Keyboard keyboard_;
    Emerald::Gamepads pads_;
    Emerald::Mouse mouse_;
    Emerald::Input input_(keyboard_, pads_, &mouse_);
    input_.BindAction("LightAttack", {Emerald::MouseButton::Left});
    input_.BindAction("HeavyAttack", {Emerald::MouseButton::Right});

    Emerald::Camera2D camera_({800.0f, 480.0f});
    camera_.SetTargetSize({1280.0f, 720.0f});
    AimDevice device_ = AimDevice::Move;

    mouse_.BeginFrame();
    mouse_.OnButton(Emerald::MouseButton::Left, true);
    mouse_.BeginFixedStep();
    PlayerCommand light_ = ReadPlayerCommand(input_, camera_, {150.0f, 240.0f}, {1.0f, 0.0f},
                                             {1280.0f, 720.0f}, device_);
    CHECK(light_.LightAttack);
    CHECK(!light_.HeavyAttack);
    mouse_.EndFixedStep();

    mouse_.BeginFrame();
    mouse_.OnButton(Emerald::MouseButton::Left, false);
    mouse_.OnButton(Emerald::MouseButton::Right, true);
    mouse_.BeginFixedStep();
    PlayerCommand heavy_ = ReadPlayerCommand(input_, camera_, {150.0f, 240.0f}, {1.0f, 0.0f},
                                             {1280.0f, 720.0f}, device_);
    CHECK(heavy_.HeavyAttack);
    CHECK(!heavy_.LightAttack);
    mouse_.EndFixedStep();

    // Short click in a frame with no fixed step must still fire on the next sim tick.
    mouse_.OnButton(Emerald::MouseButton::Right, false);
    mouse_.BeginFrame();
    mouse_.OnButton(Emerald::MouseButton::Left, true);
    mouse_.OnButton(Emerald::MouseButton::Left, false); // press+release before any fixed step
    mouse_.BeginFrame(); // next frame: per-frame edge is gone, fixed-step edge remains
    mouse_.BeginFixedStep();
    PlayerCommand latched_ = ReadPlayerCommand(input_, camera_, {150.0f, 240.0f}, {1.0f, 0.0f},
                                               {1280.0f, 720.0f}, device_);
    CHECK(latched_.LightAttack);
    Arena arena_;
    arena_.LoadScenario(Scenario::Light);
    arena_.Step(kFixedStep, latched_);
    CHECK(arena_.GetPlayer().m_Combat.Phase == ActionPhase::Startup);
    mouse_.EndFixedStep();
    mouse_.BeginFixedStep();
    PlayerCommand consumed_ = ReadPlayerCommand(input_, camera_, {150.0f, 240.0f}, {1.0f, 0.0f},
                                                {1280.0f, 720.0f}, device_);
    CHECK(!consumed_.LightAttack);
    mouse_.EndFixedStep();

    // Holding the button after the press must not keep reporting a new attack edge.
    mouse_.BeginFrame();
    mouse_.OnButton(Emerald::MouseButton::Right, true);
    mouse_.BeginFixedStep();
    PlayerCommand firstHeavy_ = ReadPlayerCommand(input_, camera_, {150.0f, 240.0f}, {1.0f, 0.0f},
                                                  {1280.0f, 720.0f}, device_);
    CHECK(firstHeavy_.HeavyAttack);
    mouse_.EndFixedStep();
    mouse_.BeginFrame();
    mouse_.BeginFixedStep();
    PlayerCommand heldHeavy_ = ReadPlayerCommand(input_, camera_, {150.0f, 240.0f}, {1.0f, 0.0f},
                                                 {1280.0f, 720.0f}, device_);
    CHECK(!heldHeavy_.HeavyAttack);
    CHECK(mouse_.IsButtonDown(Emerald::MouseButton::Right));
    mouse_.EndFixedStep();
}
