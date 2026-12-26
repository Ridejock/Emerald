#include "NationUnborn/Movement.h"

#include "NationUnborn/Hex.h"
#include "NationUnborn/Orders.h"

namespace NationUnborn {

namespace {

i32 CeilDiv(i64 numerator, i64 denominator)
{
    if (denominator <= 0)
        return 0;
    if (numerator <= 0)
        return 0;
    return static_cast<i32>((numerator + denominator - 1) / denominator);
}

} // namespace

i32 FatigueMoveModifierBp(const RulesProfile& rules, i32 fatigue)
{
    const i32 step_ = rules.m_Recovery.m_FatigueMoveStep;
    const i32 penalty_ = rules.m_Recovery.m_FatigueMovePenaltyBp;
    if (step_ <= 0)
        return 10000;
    const i32 clamped_ = fatigue < 0 ? 0 : fatigue;
    return 10000 + (clamped_ / step_) * penalty_;
}

i32 MoveDurationTicks(const RulesProfile& rules, Formation formation, Terrain dest, i32 fatigue)
{
    const FormationRules* form_ = rules.FindFormation(formation);
    if (form_ == nullptr || !form_->m_CanMove || form_->m_TicksPerHex <= 0)
        return 0;
    const i32 cost_ = rules.MoveCost(dest);
    if (cost_ <= 0)
        return 0;
    const i64 product_ = static_cast<i64>(form_->m_TicksPerHex) * static_cast<i64>(cost_) *
                         static_cast<i64>(FatigueMoveModifierBp(rules, fatigue));
    return CeilDiv(product_, 10000);
}

i32 RotateDurationTicks(const RulesProfile& rules, Formation formation, i32 fromFacing,
                        i32 toFacing)
{
    const FormationRules* form_ = rules.FindFormation(formation);
    if (form_ == nullptr || form_->m_RotateTicksPerStep <= 0)
        return 0;
    return FacingStepCount(fromFacing, toFacing) * form_->m_RotateTicksPerStep;
}

i32 ReformDurationTicks(const RulesProfile& rules, Formation formation)
{
    const FormationRules* form_ = rules.FindFormation(formation);
    if (form_ == nullptr)
        return 0;
    return form_->m_ReformTicks;
}

} // namespace NationUnborn
