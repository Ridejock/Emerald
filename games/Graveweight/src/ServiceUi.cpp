#include "ServiceUi.h"

namespace Graveweight {

int ServiceTabCount(ServiceKind service)
{
    if (service == ServiceKind::Merchant)
        return 3;
    if (service == ServiceKind::Smelter)
        return 2;
    return 0;
}

void ResetServiceUi(ServiceUiState& state)
{
    state.Tab = 0;
    state.Index = 0;
    state.ConfirmSpill = false;
    state.IgnoreCancel = true;
}

void ClampServiceUi(ServiceUiState& state, ServiceKind service, int rowCount)
{
    const int tabs_ = ServiceTabCount(service);
    if (tabs_ <= 0)
        state.Tab = 0;
    else if (state.Tab < 0)
        state.Tab = 0;
    else if (state.Tab >= tabs_)
        state.Tab = tabs_ - 1;
    if (rowCount <= 0)
        state.Index = 0;
    else if (state.Index < 0)
        state.Index = 0;
    else if (state.Index >= rowCount)
        state.Index = rowCount - 1;
}

ServiceUiAction ApplyServiceUiInput(ServiceUiState& state, const ServiceUiInput& input,
                                    ServiceKind service, int rowCount)
{
    ClampServiceUi(state, service, rowCount);
    if (input.Left && state.Tab > 0) {
        --state.Tab;
        state.Index = 0;
        state.ConfirmSpill = false;
    }
    if (input.Right && state.Tab + 1 < ServiceTabCount(service)) {
        ++state.Tab;
        state.Index = 0;
        state.ConfirmSpill = false;
    }
    if (input.Up && state.Index > 0)
        --state.Index;
    if (input.Down && state.Index + 1 < rowCount)
        ++state.Index;
    ClampServiceUi(state, service, rowCount);

    if (input.Cancel) {
        if (state.IgnoreCancel) {
            state.IgnoreCancel = false;
            return ServiceUiAction::None;
        }
        if (state.ConfirmSpill) {
            state.ConfirmSpill = false;
            return ServiceUiAction::CancelConfirm;
        }
        return ServiceUiAction::Close;
    }
    state.IgnoreCancel = false;
    if (input.Confirm)
        return ServiceUiAction::Confirm;
    return ServiceUiAction::None;
}

} // namespace Graveweight
