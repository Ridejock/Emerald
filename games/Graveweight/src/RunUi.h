#pragma once

// Headless navigation for the descent confirmation and the run summary.
// Keyboard and controller edges collapse into one input so both devices share a path.

#include <Emerald/Core/Defines.h>

namespace Graveweight {

enum class RunUiMode : u8 { Descent, Summary };

enum class RunUiAction : u8 { None, Stay, Descend, BeginNewRun };

struct RunUiState {
    int Index = 0;
    bool IgnoreCancel = false; // skip the same-frame cancel that opened the panel
};

struct RunUiInput {
    bool Up = false;
    bool Down = false;
    bool Left = false;
    bool Right = false;
    bool Confirm = false;
    bool Cancel = false;
};

// Raw edges from either device. ReadRunUiInput folds them into RunUiInput.
struct RunUiDeviceEdges {
    bool KeyUp = false;
    bool KeyDown = false;
    bool KeyLeft = false;
    bool KeyRight = false;
    bool KeyConfirm = false;
    bool KeyCancel = false;
    bool PadUp = false;
    bool PadDown = false;
    bool PadLeft = false;
    bool PadRight = false;
    bool PadConfirm = false;
    bool PadCancel = false;
    bool StickUp = false;
    bool StickDown = false;
    bool StickLeft = false;
    bool StickRight = false;
};

[[nodiscard]] int RunUiOptionCount(RunUiMode mode);
void ResetRunUi(RunUiState& state);
void ClampRunUi(RunUiState& state, RunUiMode mode);
[[nodiscard]] RunUiInput ReadRunUiInput(const RunUiDeviceEdges& edges);
[[nodiscard]] RunUiAction ApplyRunUiInput(RunUiState& state, const RunUiInput& input, RunUiMode mode);

} // namespace Graveweight
