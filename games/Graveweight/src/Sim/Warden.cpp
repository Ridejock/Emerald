#include "Sim/Warden.h"

#include <Emerald/Math/Math.h>

#include "Sim/Entity.h"

namespace Graveweight {

namespace {

using Emerald::Aabb;
using Emerald::Circle;
using Emerald::Length;
using Emerald::Overlaps;
using Emerald::Vec2;

} // namespace

int WardenStageIndexForHealth(f32 health, f32 maxHealth)
{
    if (maxHealth <= 0.0f)
        return 0;
    const f32 ratio_ = health / maxHealth;
    if (ratio_ <= kWardenStageThreeRatio)
        return 2;
    if (ratio_ <= kWardenStageTwoRatio)
        return 1;
    return 0;
}

ItemId WardenArmorForStage(int stageIndex)
{
    if (stageIndex <= 0)
        return ItemId::HeavyArmor;
    if (stageIndex == 1)
        return ItemId::MediumArmor;
    return ItemId::LightArmor;
}

ArmorTier WardenArmorTierForStage(int stageIndex)
{
    return ArmorTierOf(WardenArmorForStage(stageIndex));
}

const AttackDef& WardenMoveAttack(WardenMove move)
{
    switch (move) {
    case WardenMove::Overhead:
        return GetAttack(AttackId::WardenOverhead);
    case WardenMove::Cleave:
        return GetAttack(AttackId::WardenCleave);
    case WardenMove::Lunge:
        return GetAttack(AttackId::WardenLunge);
    case WardenMove::None:
        break;
    }
    return GetAttack(AttackId::WardenCleave);
}

AttackDef ScaledWardenMove(const Entity& warden, WardenMove move)
{
    return ScaleAttack(WardenMoveAttack(move), warden.Stats(), warden.m_AttackTimingMultiplier);
}

f32 WardenMoveStaminaCost(const Entity& warden, WardenMove move)
{
    if (move == WardenMove::None)
        return 0.0f;
    return ScaledWardenMove(warden, move).StaminaCost;
}

bool WardenCanAfford(const Entity& warden, WardenMove move)
{
    if (move == WardenMove::None)
        return false;
    const AttackDef& base_ = WardenMoveAttack(move);
    if (base_.Heavy && warden.IsExhausted())
        return false;
    return warden.m_Stamina + 0.001f >= WardenMoveStaminaCost(warden, move);
}

bool WardenReadyToResume(const Entity& warden, WardenMove move)
{
    const f32 resumeAt_ = warden.m_MaxStamina * kWardenResumeStaminaFraction;
    if (warden.m_Stamina + 0.001f < resumeAt_)
        return false;
    if (move == WardenMove::None)
        return true;
    return WardenCanAfford(warden, move);
}

WardenMove ChooseWardenMove(Vec2 wardenPosition, Vec2 playerPosition)
{
    const f32 dist_ = Length(playerPosition - wardenPosition);
    if (dist_ <= kWardenCleaveRange)
        return WardenMove::Cleave;
    if (dist_ <= kWardenSlamRange)
        return WardenMove::Overhead;
    if (dist_ <= kWardenLungeRange)
        return WardenMove::Lunge;
    return WardenMove::None;
}

WardenTelegraph MakeWardenTelegraph(const Entity& warden)
{
    WardenTelegraph telegraph_{};
    const ActionPhase phase_ = warden.m_Combat.Phase;
    if (!warden.m_Alive || (phase_ != ActionPhase::Startup && phase_ != ActionPhase::Active))
        return telegraph_;

    const AttackDef& attack_ = warden.m_Combat.CurrentAttack;
    telegraph_.Visible = true;
    telegraph_.Attack = attack_.Id;
    telegraph_.Shape = attack_.Shape;
    telegraph_.Phase = phase_;
    telegraph_.Origin = warden.m_Body.Position;
    telegraph_.Facing = warden.m_Body.Facing;
    telegraph_.Reach = attack_.Reach;
    telegraph_.ArcDeg = attack_.ArcDeg;
    telegraph_.ArcDot = attack_.ArcDot;
    telegraph_.ImpactRadius = attack_.ImpactRadius;
    telegraph_.ImpactOffset = attack_.ImpactOffset;
    telegraph_.CapsuleWidth = attack_.CapsuleWidth;
    telegraph_.PhaseTime = warden.m_Combat.PhaseTime;
    telegraph_.PhaseDuration = phase_ == ActionPhase::Startup ? attack_.Windup : attack_.Active;
    return telegraph_;
}

bool CircleClearsDoor(Vec2 position, f32 radius, const std::vector<Aabb>& doorways)
{
    const Circle circle_{position, radius};
    for (const Aabb& door_ : doorways) {
        Aabb grown_ = door_;
        grown_.Min -= Vec2{kBossDoorTouchEpsilon, kBossDoorTouchEpsilon};
        grown_.Max += Vec2{kBossDoorTouchEpsilon, kBossDoorTouchEpsilon};
        if (Overlaps(circle_, grown_))
            return false;
    }
    return true;
}

} // namespace Graveweight
