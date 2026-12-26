#pragma once

// Integer combat, morale-band, charge, and rating helpers. All provisional
// coefficients come from RulesProfile. Authoritative math uses basis points
// and round-half-up; no floating-point combat state.

#include "NationUnborn/BattleState.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/RulesProfile.h"
#include "NationUnborn/Types.h"

namespace NationUnborn {

struct VolleyQuery {
    i32 m_Strength = 0;
    i32 m_Discipline = 0;
    i32 m_Cohesion = 0;
    i32 m_Fatigue = 0;
    i32 m_CoefficientBp = 0;
    i32 m_Distance = 1;
    i32 m_Range = 1;
    i32 m_CoverBp = 10000;
    Arc m_TargetArc = Arc::Front;
    i32 m_RandomPercent = 100;
};

struct ChargeQuery {
    i32 m_Strength = 0;
    i32 m_Morale = 0;
    i32 m_Cohesion = 0;
    i32 m_Discipline = 0;
    i32 m_VariationBp = 10000;
};

[[nodiscard]] i32 ClampRating(i32 value);
[[nodiscard]] i32 RoundHalfUpDiv(i64 numerator, i64 denominator);
[[nodiscard]] i32 RangeFactorBp(const RulesProfile& rules, i32 distance, i32 range);
[[nodiscard]] i32 FacingFactorBp(const RulesProfile& rules, Arc targetArc);
[[nodiscard]] i32 ComputeVolleyLosses(const RulesProfile& rules, const VolleyQuery& query);
[[nodiscard]] i32 ComputeChargeReadiness(const ChargeQuery& query);
[[nodiscard]] i32 ComputeChargeLosses(i32 strength, i32 lossBp);
[[nodiscard]] i32 VolleyCohesionLoss(const RulesProfile& rules, i32 losses);
[[nodiscard]] i32 VolleyMoraleLoss(const RulesProfile& rules, i32 losses, i32 startingTickStrength);
[[nodiscard]] MoraleBand ClassifyMoraleBand(const RulesProfile& rules, i32 morale, i32 cohesion,
                                            bool routed);
[[nodiscard]] bool ShouldRout(const RulesProfile& rules, i32 morale, i32 cohesion);
[[nodiscard]] const WeaponRules* FindWeapon(const RulesProfile& rules, UnitType type,
                                            Formation formation);
[[nodiscard]] bool CanFireWeapon(const WeaponRules& weapon);
[[nodiscard]] bool IsCombatActive(const UnitState& unit);
[[nodiscard]] bool IsFightingUnit(const UnitState& unit);

} // namespace NationUnborn
