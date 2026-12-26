#include "NationUnborn/Fog.h"

namespace NationUnborn {

const OwnUnitView* FactionView::FindOwn(i32 id) const
{
    for (const OwnUnitView& unit_ : m_OwnUnits) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

const VisibleEnemyView* FactionView::FindVisibleEnemy(i32 id) const
{
    for (const VisibleEnemyView& unit_ : m_VisibleEnemies) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

const RememberedContact* FactionView::FindRemembered(i32 id) const
{
    for (const RememberedContact& contact_ : m_Remembered) {
        if (contact_.m_Id == id)
            return &contact_;
    }
    return nullptr;
}

bool FactionView::SeesHex(Hex hex) const
{
    for (const Hex seen_ : m_VisibleHexes) {
        if (seen_ == hex)
            return true;
    }
    return false;
}

bool FactionView::KnowsEnemy(i32 id) const
{
    return FindVisibleEnemy(id) != nullptr || FindRemembered(id) != nullptr;
}

} // namespace NationUnborn
