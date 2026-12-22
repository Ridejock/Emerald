#pragma once

// Shared player intent for mouse+keyboard and twin-stick. Both devices fill the same move/aim
// state so the arena never asks which hardware produced a command.

#include <Emerald/Input/Input.h>
#include <Emerald/Math/Vec2.h>
#include <Emerald/Renderer/Camera2D.h>

#include "Sim/Arena.h"

namespace Graveweight {

inline constexpr f32 kAimStickDeadzone = 0.25f;
// Keyboard quick-swap lives here so a later key change is one line. Q stays Draught, R stays
// arena reset, and 1-3 stay test loadouts.
inline constexpr Emerald::Key kQuickSwapKey = Emerald::Key::C;
inline constexpr Emerald::GamepadButton kQuickSwapButton = Emerald::GamepadButton::RightShoulder;

enum class AimDevice : u8 { Move, Mouse, Stick };

struct AimIntent {
    Emerald::Vec2 Move{};
    Emerald::Vec2 Stick{};
    Emerald::Vec2 MouseWorld{};
    Emerald::Vec2 PlayerWorld{};
    Emerald::Vec2 CurrentFacing{1.0f, 0.0f};
    bool StickActive = false;
    bool MouseAvailable = false;
    bool MouseMoved = false;
    bool GamepadMoveActive = false;
};

struct AimResult {
    Emerald::Vec2 Direction{1.0f, 0.0f};
    bool HasAim = false;
    AimDevice Device = AimDevice::Move;
};

[[nodiscard]] bool StickPastDeadzone(Emerald::Vec2 stick, f32 deadzone = kAimStickDeadzone);
[[nodiscard]] AimResult ResolveAim(const AimIntent& intent, AimDevice lastDevice);

// Reads Emerald actions/axes plus mouse and right stick into one PlayerCommand.
[[nodiscard]] PlayerCommand ReadPlayerCommand(const Emerald::Input& input,
                                              const Emerald::Camera2D& camera,
                                              Emerald::Vec2 playerWorld, Emerald::Vec2 currentFacing,
                                              Emerald::Vec2 windowSize, AimDevice& lastDevice);

} // namespace Graveweight
