#include "NationUnborn/Combat.h"

namespace NationUnborn {

namespace {

struct U128 {
    u64 m_Lo = 0;
    u64 m_Hi = 0;
};

U128 MulU64(u64 a, u64 b)
{
    const u64 a0_ = a & 0xffffffffULL;
    const u64 a1_ = a >> 32;
    const u64 b0_ = b & 0xffffffffULL;
    const u64 b1_ = b >> 32;
    const u64 p0_ = a0_ * b0_;
    const u64 p1_ = a0_ * b1_;
    const u64 p2_ = a1_ * b0_;
    const u64 p3_ = a1_ * b1_;
    const u64 mid_ = (p0_ >> 32) + (p1_ & 0xffffffffULL) + (p2_ & 0xffffffffULL);
    U128 out_;
    out_.m_Lo = (p0_ & 0xffffffffULL) | (mid_ << 32);
    out_.m_Hi = p3_ + (p1_ >> 32) + (p2_ >> 32) + (mid_ >> 32);
    return out_;
}

U128 MulU128U64(U128 a, u64 b)
{
    const U128 lo_ = MulU64(a.m_Lo, b);
    const U128 hi_ = MulU64(a.m_Hi, b);
    U128 out_;
    out_.m_Lo = lo_.m_Lo;
    const u64 carry_ = lo_.m_Hi + hi_.m_Lo;
    out_.m_Hi = hi_.m_Hi + (carry_ < lo_.m_Hi ? 1u : 0u);
    out_.m_Hi += carry_;
    return out_;
}

bool LessU128(U128 a, U128 b)
{
    if (a.m_Hi != b.m_Hi)
        return a.m_Hi < b.m_Hi;
    return a.m_Lo < b.m_Lo;
}

U128 SubU128(U128 a, U128 b)
{
    U128 out_;
    out_.m_Lo = a.m_Lo - b.m_Lo;
    out_.m_Hi = a.m_Hi - b.m_Hi - (a.m_Lo < b.m_Lo ? 1u : 0u);
    return out_;
}

U128 Shl1(U128 value)
{
    U128 out_;
    out_.m_Hi = (value.m_Hi << 1) | (value.m_Lo >> 63);
    out_.m_Lo = value.m_Lo << 1;
    return out_;
}

U128 DivU128(U128 numerator, U128 denominator, U128& remainder)
{
    remainder = U128{};
    U128 quotient_{};
    if (denominator.m_Hi == 0 && denominator.m_Lo == 0)
        return quotient_;
    for (i32 step_ = 0; step_ < 128; ++step_) {
        const i32 bit_ = 127 - step_;
        remainder = Shl1(remainder);
        const u64 bitVal_ =
            bit_ >= 64 ? ((numerator.m_Hi >> (bit_ - 64)) & 1u) : ((numerator.m_Lo >> bit_) & 1u);
        remainder.m_Lo |= bitVal_;
        if (!LessU128(remainder, denominator)) {
            remainder = SubU128(remainder, denominator);
            if (bit_ >= 64)
                quotient_.m_Hi |= (1ULL << (bit_ - 64));
            else
                quotient_.m_Lo |= (1ULL << bit_);
        }
    }
    return quotient_;
}

i32 RoundHalfUpU128(U128 numerator, U128 denominator)
{
    if (denominator.m_Hi == 0 && denominator.m_Lo == 0)
        return 0;
    U128 rem_{};
    const U128 quot_ = DivU128(numerator, denominator, rem_);
    const U128 doubled_ = Shl1(rem_);
    i32 rounded_ = static_cast<i32>(quot_.m_Lo);
    if (!LessU128(doubled_, denominator))
        rounded_ += 1;
    return rounded_;
}

} // namespace

i32 ClampRating(i32 value)
{
    if (value < 0)
        return 0;
    if (value > 100)
        return 100;
    return value;
}

i32 RoundHalfUpDiv(i64 numerator, i64 denominator)
{
    if (denominator <= 0 || numerator <= 0)
        return 0;
    return static_cast<i32>((numerator + denominator / 2) / denominator);
}

i32 RangeFactorBp(const RulesProfile& rules, i32 distance, i32 range)
{
    if (distance <= 1)
        return 10000;
    const i32 span_ = range > 1 ? range - 1 : 1;
    const i32 drop_ = (rules.m_Combat.m_RangeFactorHalfBp * (distance - 1)) / span_;
    const i32 factor_ = 10000 - drop_;
    return factor_ < 0 ? 0 : factor_;
}

i32 FacingFactorBp(const RulesProfile& rules, Arc targetArc)
{
    if (targetArc == Arc::Front)
        return 10000;
    return rules.m_Combat.m_RearFlankFactorBp;
}

i32 ComputeVolleyLosses(const RulesProfile& rules, const VolleyQuery& query)
{
    if (query.m_Strength <= 0 || query.m_CoefficientBp <= 0 || query.m_Range <= 0)
        return 0;
    if (query.m_Distance < 1 || query.m_Distance > query.m_Range)
        return 0;

    const i32 discBp_ = 5000 + ClampRating(query.m_Discipline) * 50;
    const i32 cohBp_ = 5000 + ClampRating(query.m_Cohesion) * 50;
    const i32 fatBp_ = 10000 - ClampRating(query.m_Fatigue) * 50;
    const i32 rangeBp_ = RangeFactorBp(rules, query.m_Distance, query.m_Range);
    const i32 coverBp_ = query.m_CoverBp < 0 ? 0 : query.m_CoverBp;
    const i32 faceBp_ = FacingFactorBp(rules, query.m_TargetArc);
    const i32 random_ = query.m_RandomPercent;

    U128 num_ = MulU64(static_cast<u64>(query.m_Strength), static_cast<u64>(query.m_CoefficientBp));
    num_ = MulU128U64(num_, static_cast<u64>(discBp_));
    num_ = MulU128U64(num_, static_cast<u64>(cohBp_));
    num_ = MulU128U64(num_, static_cast<u64>(fatBp_ < 0 ? 0 : fatBp_));
    num_ = MulU128U64(num_, static_cast<u64>(rangeBp_));
    num_ = MulU128U64(num_, static_cast<u64>(coverBp_));
    num_ = MulU128U64(num_, static_cast<u64>(faceBp_));
    num_ = MulU128U64(num_, static_cast<u64>(random_ < 0 ? 0 : random_));

    U128 den_ = MulU64(10000, 10000);
    den_ = MulU128U64(den_, 10000);
    den_ = MulU128U64(den_, 10000);
    den_ = MulU128U64(den_, 10000);
    den_ = MulU128U64(den_, 10000);
    den_ = MulU128U64(den_, 10000);
    den_ = MulU128U64(den_, 100);
    return RoundHalfUpU128(num_, den_);
}

i32 ComputeChargeReadiness(const ChargeQuery& query)
{
    if (query.m_Strength <= 0)
        return 0;
    const i32 sum_ = ClampRating(query.m_Morale) + ClampRating(query.m_Cohesion) +
                     ClampRating(query.m_Discipline);
    const i64 num_ = static_cast<i64>(query.m_Strength) * static_cast<i64>(sum_) *
                     static_cast<i64>(query.m_VariationBp);
    return RoundHalfUpDiv(num_, 300 * 10000);
}

i32 ComputeChargeLosses(i32 strength, i32 lossBp)
{
    if (strength <= 0 || lossBp <= 0)
        return 0;
    return RoundHalfUpDiv(static_cast<i64>(strength) * static_cast<i64>(lossBp), 10000);
}

i32 VolleyCohesionLoss(const RulesProfile& rules, i32 losses)
{
    if (losses <= 0)
        return 0;
    return rules.m_Combat.m_CohesionLossBase + losses / 2;
}

i32 VolleyMoraleLoss(const RulesProfile& rules, i32 losses, i32 startingTickStrength)
{
    if (losses <= 0)
        return 0;
    i32 loss_ = 1;
    if (startingTickStrength > 0)
        loss_ += (100 * losses) / startingTickStrength;
    if (loss_ > rules.m_Combat.m_MoraleLossCap)
        loss_ = rules.m_Combat.m_MoraleLossCap;
    return loss_;
}

bool ShouldRout(const RulesProfile& rules, i32 morale, i32 cohesion)
{
    return morale < rules.m_Morale.m_BreakingMin || cohesion < rules.m_Morale.m_RoutCohesionBelow;
}

MoraleBand ClassifyMoraleBand(const RulesProfile& rules, i32 morale, i32 cohesion, bool routed)
{
    if (routed || ShouldRout(rules, morale, cohesion))
        return MoraleBand::Routed;
    if (morale >= rules.m_Morale.m_SteadyMin)
        return MoraleBand::Steady;
    if (morale >= rules.m_Morale.m_ShakenMin)
        return MoraleBand::Shaken;
    if (morale >= rules.m_Morale.m_DisorderedMin)
        return MoraleBand::Disordered;
    return MoraleBand::Breaking;
}

const WeaponRules* FindWeapon(const RulesProfile& rules, UnitType type, Formation formation)
{
    return rules.FindWeapon(type, formation);
}

bool CanFireWeapon(const WeaponRules& weapon)
{
    return weapon.m_Range > 0 && weapon.m_CoefficientBp > 0 && weapon.m_AmmoCost > 0;
}

bool IsCombatActive(const UnitState& unit)
{
    return !unit.m_Withdrawn && !unit.m_Destroyed && !unit.m_Surrendered;
}

bool IsFightingUnit(const UnitState& unit)
{
    return IsCombatActive(unit) && !unit.m_Routed && unit.m_Strength > 0;
}

} // namespace NationUnborn
