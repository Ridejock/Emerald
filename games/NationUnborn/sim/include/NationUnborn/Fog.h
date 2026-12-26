#pragma once

// Faction-limited battlefield views. Hidden enemy identity, position, orders,
// path, and strength never appear in a view. Remembered contacts age at
// planning boundaries.

#include <vector>

#include "NationUnborn/Events.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Orders.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

struct OwnUnitView {
    i32 m_Id = 0;
    i32 m_Side = 0;
    i32 m_Brigade = 0;
    UnitType m_Type = UnitType::Infantry;
    Hex m_Hex{};
    i32 m_Facing = 0;
    Formation m_Formation = Formation::Line;
    ActionKind m_Action = ActionKind::None;
    i32 m_ActionProgress = 0;
    i32 m_Strength = 0;
    i32 m_Morale = 0;
    i32 m_Cohesion = 0;
    i32 m_Fatigue = 0;
    i32 m_Ammo = 0;
    i32 m_ReloadCooldown = 0;
    bool m_Stalled = false;
    bool m_Routed = false;
    MoraleBand m_MoraleBand = MoraleBand::Steady;
    std::vector<UnitOrder> m_Orders;
};

struct VisibleEnemyView {
    i32 m_Id = 0;
    i32 m_Side = 0;
    UnitType m_Type = UnitType::Infantry;
    Hex m_Hex{};
    i32 m_Facing = 0;
    Formation m_Formation = Formation::Line;
};

struct RememberedContact {
    i32 m_Id = 0;
    i32 m_Side = 0;
    UnitType m_Type = UnitType::Infantry;
    Hex m_LastHex{};
    i32 m_AgeTurns = 0;
};

struct FactionView {
    i32 m_Side = 0;
    i32 m_Turn = 0;
    i32 m_Tick = 0;
    BattlePhase m_Phase = BattlePhase::Planning;
    std::vector<OwnUnitView> m_OwnUnits;
    std::vector<VisibleEnemyView> m_VisibleEnemies;
    std::vector<RememberedContact> m_Remembered;
    std::vector<Hex> m_VisibleHexes;
    std::vector<BattleEvent> m_Events;

    [[nodiscard]] const OwnUnitView* FindOwn(i32 id) const;
    [[nodiscard]] const VisibleEnemyView* FindVisibleEnemy(i32 id) const;
    [[nodiscard]] const RememberedContact* FindRemembered(i32 id) const;
    [[nodiscard]] bool SeesHex(Hex hex) const;
    [[nodiscard]] bool KnowsEnemy(i32 id) const;
};

} // namespace NationUnborn
