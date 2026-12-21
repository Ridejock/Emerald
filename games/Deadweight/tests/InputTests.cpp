#include "Test.h"

#include "InputMap.h"
#include "Sim/Arena.h"

using namespace Deadweight;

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
