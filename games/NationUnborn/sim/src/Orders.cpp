#include "NationUnborn/Orders.h"

#include "NationUnborn/Hex.h"

namespace NationUnborn {

bool OrderValidation::HasCode(const std::string& code) const
{
    for (const OrderIssue& issue_ : m_Issues) {
        if (issue_.m_Code == code)
            return true;
    }
    return false;
}

bool FormationAllowed(UnitType type, Formation formation)
{
    if (type == UnitType::Infantry)
        return formation == Formation::Line || formation == Formation::Column;
    if (type == UnitType::Artillery)
        return formation == Formation::Limbered || formation == Formation::Deployed;
    return false;
}

i32 FacingStepCount(i32 fromFacing, i32 toFacing)
{
    if (!IsValidFacing(fromFacing) || !IsValidFacing(toFacing))
        return 0;
    const i32 delta_ = WrapFacing(toFacing - fromFacing);
    const i32 other_ = kFacingCount - delta_;
    return delta_ < other_ ? delta_ : other_;
}

} // namespace NationUnborn
