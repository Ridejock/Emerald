#pragma once

// Headless Merchant / Smelter menu navigation. GraveweightApp feeds keyboard and controller
// edges into this so cancel, confirm, and tab switching stay testable without a window.

#include "Sim/Arena.h"

namespace Graveweight {

enum class ServiceUiAction : u8 { None, Confirm, CancelConfirm, Close };

struct ServiceUiState {
    int Tab = 0;
    int Index = 0;
    bool ConfirmSpill = false;
    bool IgnoreCancel = false; // skip the same-frame B / Interact press that opened the panel
};

struct ServiceUiInput {
    bool Up = false;
    bool Down = false;
    bool Left = false;
    bool Right = false;
    bool Confirm = false;
    bool Cancel = false;
};

[[nodiscard]] int ServiceTabCount(ServiceKind service);
void ResetServiceUi(ServiceUiState& state);
void ClampServiceUi(ServiceUiState& state, ServiceKind service, int rowCount);
[[nodiscard]] ServiceUiAction ApplyServiceUiInput(ServiceUiState& state, const ServiceUiInput& input,
                                                  ServiceKind service, int rowCount);

} // namespace Graveweight
