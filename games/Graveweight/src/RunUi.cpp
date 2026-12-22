#include "RunUi.h"

namespace Graveweight {

int RunUiOptionCount(RunUiMode mode)
{
    if (mode == RunUiMode::Descent)
        return 2; // Stay, Descend
    return 1;     // Begin New Run
}

void ResetRunUi(RunUiState& state)
{
    state.Index = 0;
    state.IgnoreCancel = true;
}

void ClampRunUi(RunUiState& state, RunUiMode mode)
{
    const int count_ = RunUiOptionCount(mode);
    if (count_ <= 0) {
        state.Index = 0;
        return;
    }
    if (state.Index < 0)
        state.Index = 0;
    else if (state.Index >= count_)
        state.Index = count_ - 1;
}

RunUiInput ReadRunUiInput(const RunUiDeviceEdges& edges)
{
    RunUiInput input_{};
    input_.Up = edges.KeyUp || edges.PadUp || edges.StickUp;
    input_.Down = edges.KeyDown || edges.PadDown || edges.StickDown;
    input_.Left = edges.KeyLeft || edges.PadLeft || edges.StickLeft;
    input_.Right = edges.KeyRight || edges.PadRight || edges.StickRight;
    input_.Confirm = edges.KeyConfirm || edges.PadConfirm;
    input_.Cancel = edges.KeyCancel || edges.PadCancel;
    return input_;
}

RunUiAction ApplyRunUiInput(RunUiState& state, const RunUiInput& input, RunUiMode mode)
{
    ClampRunUi(state, mode);
    const int count_ = RunUiOptionCount(mode);
    if ((input.Left || input.Up) && state.Index > 0)
        --state.Index;
    if ((input.Right || input.Down) && state.Index + 1 < count_)
        ++state.Index;
    ClampRunUi(state, mode);

    if (input.Cancel) {
        if (state.IgnoreCancel) {
            state.IgnoreCancel = false;
            return RunUiAction::None;
        }
        if (mode == RunUiMode::Descent)
            return RunUiAction::Stay;
        return RunUiAction::None;
    }
    state.IgnoreCancel = false;
    if (!input.Confirm)
        return RunUiAction::None;
    if (mode == RunUiMode::Summary)
        return RunUiAction::BeginNewRun;
    return state.Index == 0 ? RunUiAction::Stay : RunUiAction::Descend;
}

} // namespace Graveweight
