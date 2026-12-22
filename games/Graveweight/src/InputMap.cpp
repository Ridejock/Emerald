#include "InputMap.h"

#include <Emerald/Math/Math.h>

#include "Sim/Movement.h"

namespace Graveweight {

namespace {

using Emerald::Length;
using Emerald::LengthSquared;
using Emerald::Normalize;
using Emerald::Vec2;

} // namespace

bool StickPastDeadzone(Vec2 stick, f32 deadzone)
{
    return Length(stick) >= deadzone;
}

AimResult ResolveAim(const AimIntent& intent, AimDevice lastDevice)
{
    AimResult result_{};
    result_.Direction = SafeFacing(intent.CurrentFacing);
    result_.Device = lastDevice;

    if (intent.StickActive && StickPastDeadzone(intent.Stick)) {
        result_.Direction = Normalize(intent.Stick);
        result_.HasAim = true;
        result_.Device = AimDevice::Stick;
        return result_;
    }

    const bool mouseAim_ = intent.MouseAvailable && !intent.GamepadMoveActive &&
                           (intent.MouseMoved || lastDevice != AimDevice::Stick);
    if (mouseAim_) {
        const Vec2 toMouse_ = intent.MouseWorld - intent.PlayerWorld;
        if (LengthSquared(toMouse_) > 16.0f) {
            result_.Direction = Normalize(toMouse_);
            result_.HasAim = true;
            result_.Device = AimDevice::Mouse;
            return result_;
        }
        result_.HasAim = true;
        result_.Device = AimDevice::Mouse;
        return result_;
    }

    if (LengthSquared(intent.Move) > 0.01f) {
        result_.Direction = Normalize(intent.Move);
        result_.HasAim = true;
        result_.Device = AimDevice::Move;
        return result_;
    }

    result_.HasAim = false;
    return result_;
}

PlayerCommand ReadPlayerCommand(const Emerald::Input& input, const Emerald::Camera2D& camera,
                                Vec2 playerWorld, Vec2 currentFacing, Vec2 windowSize,
                                AimDevice& lastDevice)
{
    PlayerCommand command_{};
    command_.Move = ClampWish({input.GetAxis("MoveX"), input.GetAxis("MoveY")});
    const Emerald::Mouse& mouseButtons_ = input.GetMouse();
    command_.LightAttack = input.WasActionPressed("LightAttack") ||
                           mouseButtons_.WasButtonPressed(Emerald::MouseButton::Left);
    command_.HeavyAttack = input.WasActionPressed("HeavyAttack") ||
                           mouseButtons_.WasButtonPressed(Emerald::MouseButton::Right);
    command_.Dodge = input.WasActionPressed("Dodge");
    command_.Block = input.IsActionDown("Block");
    command_.Interact = input.WasActionPressed("Interact");
    command_.Drop = input.WasActionPressed("Drop");
    command_.DesperateEscape = input.WasActionPressed("DropBackpack");
    command_.UseConsumable = input.WasActionPressed("Consumable");
    command_.ToggleSword = input.WasActionPressed("Sword");
    command_.ToggleShield = input.WasActionPressed("Shield");
    command_.ToggleArmor = input.WasActionPressed("Armor");
    command_.LoadLight = input.WasActionPressed("LightScenario");
    command_.LoadHeavy = input.WasActionPressed("HeavyScenario");
    command_.LoadOverloaded = input.WasActionPressed("OverloadedScenario");
    command_.Reset = input.WasActionPressed("Reset");
    command_.SwapWeapon = input.WasActionPressed("SwapWeapon");
    command_.SelectPrimary = input.WasActionPressed("SelectPrimary");
    command_.SelectSecondary = input.WasActionPressed("SelectSecondary");

    AimIntent intent_{};
    intent_.Move = command_.Move;
    intent_.PlayerWorld = playerWorld;
    intent_.CurrentFacing = currentFacing;
    intent_.Stick = {input.GetGamepads().GetAxis(Emerald::GamepadAxis::RightX),
                     input.GetGamepads().GetAxis(Emerald::GamepadAxis::RightY)};
    intent_.StickActive = StickPastDeadzone(intent_.Stick);
    intent_.GamepadMoveActive =
        StickPastDeadzone({input.GetGamepads().GetAxis(Emerald::GamepadAxis::LeftX),
                           input.GetGamepads().GetAxis(Emerald::GamepadAxis::LeftY)},
                          0.20f);

    const Emerald::Mouse& mouse_ = input.GetMouse();
    intent_.MouseAvailable = mouse_.IsInWindow();
    intent_.MouseMoved = mouse_.HasMoved();
    if (intent_.MouseAvailable && windowSize.x > 0.0f && windowSize.y > 0.0f &&
        camera.GetTargetSize().x > 0.0f) {
        const Vec2 pixels_ = mouse_.GetPosition() * (camera.GetTargetSize().x / windowSize.x);
        intent_.MouseWorld = camera.ScreenToWorld(pixels_);
    }

    const AimResult aim_ = ResolveAim(intent_, lastDevice);
    command_.Aim = aim_.Direction;
    command_.HasAim = aim_.HasAim;
    lastDevice = aim_.Device;
    return command_;
}

} // namespace Graveweight
