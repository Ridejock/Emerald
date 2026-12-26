#pragma once

// Ordered battle events emitted by the WEGO tick pipeline. Event order is a
// prototype contract: stage, then destination (q, r), then unit id.

#include <string>
#include <vector>

#include "NationUnborn/Hex.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

struct BattleEvent {
    EventKind m_Kind = EventKind::TickStarted;
    i32 m_Turn = 0;
    i32 m_Tick = 0;
    i32 m_UnitId = 0;
    i32 m_OtherId = 0;
    Hex m_Hex{};
    std::string m_Code;
    i32 m_Amount = 0;
};

} // namespace NationUnborn
