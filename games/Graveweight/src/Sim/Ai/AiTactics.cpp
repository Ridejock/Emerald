#include "Sim/Ai/AiTactics.h"

#include <cmath>

#include <Emerald/Math/Math.h>

#include "Sim/Ai/AiBlackboard.h"
#include "Sim/Ai/AiCombat.h"

namespace Graveweight {

namespace {

using Emerald::Distance;
using Emerald::LengthSquared;
using Emerald::Normalize;
using Emerald::Vec2;

constexpr f32 kTwoPi = 6.28318530718f;

[[nodiscard]] f32 Mix(f32 a, f32 b, f32 weightA)
{
    return AiClamp01(a * weightA + b * (1.0f - weightA));
}

} // namespace

f32 PersonalityPreference(const AiPersonality& personality, EnemyAiState behavior,
                          const AiBlackboard& board)
{
    const bool opening_ = board.ObservedTarget == ObservedTargetState::AttackRecovery ||
                          board.ObservedTarget == ObservedTargetState::Stagger;
    switch (behavior) {
    case EnemyAiState::Idle:
    case EnemyAiState::Return:
    case EnemyAiState::Investigate:
    case EnemyAiState::Search:
        return personality.Patience;
    case EnemyAiState::Alert:
        return Mix(personality.Patience, personality.Courage, 0.50f);
    case EnemyAiState::Pursue:
        return Mix(personality.Aggression, personality.Courage, 0.60f);
    case EnemyAiState::Attack:
        if (opening_)
            return Mix(personality.Aggression, personality.OpeningExploitation, 0.50f);
        return Mix(personality.Aggression, personality.Courage, 0.70f);
    case EnemyAiState::Scavenge:
        return personality.Greed;
    case EnemyAiState::Escape:
        return Mix(personality.Greed, personality.SelfPreservation, 0.60f);
    case EnemyAiState::Recovery:
        return Mix(personality.Patience, personality.SelfPreservation, 0.50f);
    case EnemyAiState::HoldPosition:
        return Mix(personality.Patience, 1.0f - personality.Mobility, 0.60f);
    case EnemyAiState::Reposition:
        // Low-patience scavengers stay simple; mobility alone would invite circling.
        return Mix(personality.Mobility, personality.Patience, 0.40f);
    case EnemyAiState::CreateDistance:
        return Mix(personality.SelfPreservation, personality.Mobility, 0.50f);
    case EnemyAiState::Retreat:
        return Mix(personality.SelfPreservation, 1.0f - personality.Courage, 0.50f);
    }
    return 0.50f;
}

f32 PersonalityModifier(f32 preference)
{
    return kAiPersonalityMulBase + AiClamp01(preference);
}

f32 StaminaThreat(const AiBlackboard& board)
{
    if (board.Exhausted || board.Stamina <= 0.0f)
        return 1.0f;
    const f32 maxStamina_ = board.MaxStamina > 1.0f ? board.MaxStamina : 1.0f;
    return AiClamp01(1.0f - board.Stamina / maxStamina_);
}

f32 ComputeDanger(const AiBlackboard& board)
{
    const f32 maxHealth_ = board.MaxHealth > 1.0f ? board.MaxHealth : 1.0f;
    const f32 healthThreat_ = AiClamp01(1.0f - board.Health / maxHealth_);
    const f32 recent_ = AiClamp01(board.RecentDamage / maxHealth_);
    const f32 staminaThreat_ = StaminaThreat(board);
    f32 proximity_ = 0.0f;
    if (board.SeesTarget && board.ApproachThreshold > 1.0f)
        proximity_ = AiClamp01(1.0f - board.DistanceToTarget / (board.ApproachThreshold * 2.0f));
    else if (board.HasLastKnownTarget)
        proximity_ = 0.20f;
    f32 observed_ = 0.0f;
    if (board.SeesTarget) {
        if (board.ObservedTarget == ObservedTargetState::ActiveAttack)
            observed_ = 1.0f;
        else if (board.ObservedTarget == ObservedTargetState::AttackStartup)
            observed_ = 0.70f;
        else if (board.ObservedTarget == ObservedTargetState::AttackRecovery)
            observed_ = 0.15f;
    }
    return AiClamp01(kAiDangerHealthWeight * healthThreat_ + kAiDangerDamageWeight * recent_ +
                     kAiDangerProximityWeight * proximity_ + kAiDangerObservedWeight * observed_ +
                     kAiDangerStaminaWeight * staminaThreat_);
}

bool UpdateRetreatLatch(bool latched, f32 danger, const AiPersonality& personality)
{
    if (!personality.FearDrivenRetreat)
        return false;
    if (!latched)
        return danger >= personality.RetreatEnterThreshold;
    return danger > personality.RetreatExitThreshold;
}

f32 RecentDamageTotal(const DamageSample* samples, i32 count, u32 nowTick)
{
    if (samples == nullptr || count <= 0)
        return 0.0f;
    const u32 window_ = static_cast<u32>(SecondsToSimTicks(kAiDamageHistorySeconds));
    f32 total_ = 0.0f;
    for (i32 i_ = 0; i_ < count; ++i_) {
        if (nowTick >= samples[i_].Tick && nowTick - samples[i_].Tick <= window_)
            total_ += samples[i_].Amount;
    }
    return total_;
}

void RecordDamageSample(DamageSample* samples, i32& count, u32 tick, f32 amount)
{
    if (samples == nullptr || amount <= 0.0f)
        return;
    if (count < kAiDamageHistoryCount) {
        samples[count++] = DamageSample{tick, amount};
        return;
    }
    for (i32 i_ = 1; i_ < kAiDamageHistoryCount; ++i_)
        samples[i_ - 1] = samples[i_];
    samples[kAiDamageHistoryCount - 1] = DamageSample{tick, amount};
}

void ExpireDamageHistory(DamageSample* samples, i32& count, u32 nowTick)
{
    if (samples == nullptr || count <= 0)
        return;
    const u32 window_ = static_cast<u32>(SecondsToSimTicks(kAiDamageHistorySeconds));
    i32 write_ = 0;
    for (i32 i_ = 0; i_ < count; ++i_) {
        if (nowTick >= samples[i_].Tick && nowTick - samples[i_].Tick <= window_)
            samples[write_++] = samples[i_];
    }
    count = write_;
}

void FillRetreatCandidates(Vec2 self, Vec2 threat, u32 enemyId, Vec2* candidates, i32 count)
{
    if (candidates == nullptr || count <= 0)
        return;
    Vec2 away_ = self - threat;
    if (LengthSquared(away_) < 0.0001f)
        away_ = {1.0f, 0.0f};
    away_ = Normalize(away_);
    const f32 base_ = std::atan2(away_.y, away_.x);
    const f32 phase_ = static_cast<f32>(enemyId % 8u) * (kTwoPi / 64.0f);
    for (i32 i_ = 0; i_ < count; ++i_) {
        const f32 spread_ = (static_cast<f32>(i_) - static_cast<f32>(count - 1) * 0.5f) * 0.35f;
        const f32 angle_ = base_ + spread_ + phase_;
        const f32 dist_ = kAiRetreatDistance + static_cast<f32>(i_ % 3) * 12.0f;
        candidates[i_] = self + Vec2{std::cos(angle_), std::sin(angle_)} * dist_;
    }
}

f32 ScoreRetreatCandidate(Vec2 self, Vec2 candidate, Vec2 threat)
{
    const f32 before_ = Distance(self, threat);
    const f32 after_ = Distance(candidate, threat);
    const f32 gain_ = AiClamp01((after_ - before_) / kAiRetreatDistance);
    const f32 travel_ = AiClamp01(1.0f - Distance(self, candidate) / (kAiRetreatDistance * 2.0f));
    return AiClamp01(0.75f * gain_ + 0.25f * travel_);
}

} // namespace Graveweight
