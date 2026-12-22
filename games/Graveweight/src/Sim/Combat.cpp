#include "Sim/Combat.h"

#include <algorithm>
#include <cmath>

#include <Emerald/Math/Math.h>

#include "Sim/Movement.h"

namespace Graveweight {

namespace {

using Emerald::Clamp;
using Emerald::Dot;
using Emerald::Length;
using Emerald::LengthSquared;
using Emerald::Max;
using Emerald::Min;
using Emerald::Normalize;
using Emerald::Vec2;

} // namespace

Hitbox MakeHitbox(Vec2 origin, Vec2 facing, const AttackDef& attack)
{
    Hitbox hitbox_{};
    hitbox_.Origin = origin;
    hitbox_.Facing = SafeFacing(facing);
    hitbox_.Shape = attack.Shape;
    hitbox_.Reach = attack.Reach;
    hitbox_.ArcDot = attack.ArcDot;
    hitbox_.CapsuleWidth = attack.CapsuleWidth;
    hitbox_.ImpactRadius = attack.ImpactRadius;
    hitbox_.ImpactOffset = attack.ImpactOffset;
    return hitbox_;
}

f32 HitAngularDeviation(const Hitbox& hitbox, Vec2 target)
{
    const Vec2 delta_ = target - hitbox.Origin;
    if (LengthSquared(delta_) < 0.0001f)
        return 0.0f;
    const f32 dot_ = Clamp(Dot(hitbox.Facing, Normalize(delta_)), -1.0f, 1.0f);
    return std::acos(dot_);
}

bool HitboxHits(const Hitbox& hitbox, Vec2 target, f32 targetRadius)
{
    if (hitbox.Shape == AttackShape::ImpactCircle) {
        const Vec2 center_ = hitbox.Origin + hitbox.Facing * hitbox.ImpactOffset;
        return Length(target - center_) <= hitbox.ImpactRadius + targetRadius;
    }

    if (hitbox.Shape == AttackShape::ThrustCapsule) {
        const Vec2 tip_ = hitbox.Origin + hitbox.Facing * hitbox.Reach;
        const Vec2 segment_ = tip_ - hitbox.Origin;
        const f32 lengthSq_ = LengthSquared(segment_);
        f32 t_ = 0.0f;
        if (lengthSq_ > 0.0001f)
            t_ = Clamp(Dot(target - hitbox.Origin, segment_) / lengthSq_, 0.0f, 1.0f);
        const Vec2 closest_ = hitbox.Origin + segment_ * t_;
        return Length(target - closest_) <= hitbox.CapsuleWidth * 0.5f + targetRadius;
    }

    const Vec2 delta_ = target - hitbox.Origin;
    const f32 dist_ = Length(delta_);
    if (dist_ > hitbox.Reach + targetRadius)
        return false;
    if (dist_ < 0.001f)
        return true;
    return Dot(hitbox.Facing, delta_ / dist_) > hitbox.ArcDot;
}

bool FacingToward(Vec2 origin, Vec2 facing, Vec2 point)
{
    const Vec2 delta_ = point - origin;
    if (LengthSquared(delta_) < 0.0001f)
        return true;
    return Dot(SafeFacing(facing), Normalize(delta_)) > 0.05f;
}

f32 ArmorMitigation(f32 defenseRating)
{
    const f32 defense_ = Max(0.0f, defenseRating);
    if (defense_ <= 0.0f)
        return 0.0f;
    const f32 mitigated_ = defense_ / (defense_ + kArmorDefenseK);
    return Min(kMaxArmorMitigation, mitigated_);
}

void TickCombatTimers(CombatState& combat, f32 dt, f32& poise, f32 maxPoise, f32 poiseRegen)
{
    combat.HitFlash = Max(0.0f, combat.HitFlash - dt);
    combat.IFrames = Max(0.0f, combat.IFrames - dt);
    combat.AttackCooldown = Max(0.0f, combat.AttackCooldown - dt);
    combat.PoiseRegenDelay = Max(0.0f, combat.PoiseRegenDelay - dt);
    if (combat.PoiseRegenWaitTicks > 0)
        --combat.PoiseRegenWaitTicks;
    else if (combat.Phase != ActionPhase::Stagger)
        poise = Min(maxPoise, poise + poiseRegen * dt);

    if (combat.Phase == ActionPhase::Stagger) {
        if (combat.StaggerTicksLeft > 0)
            --combat.StaggerTicksLeft;
        combat.StaggerTime = static_cast<f32>(combat.StaggerTicksLeft) / 120.0f;
        if (combat.StaggerTicksLeft == 0) {
            combat.Phase = ActionPhase::Idle;
            combat.HeavyStagger = false;
            combat.StaggerTime = 0.0f;
            poise = maxPoise; // poise resets when stagger ends
        }
    }
    if (combat.Phase == ActionPhase::Swap) {
        if (combat.SwapTicksLeft > 0)
            --combat.SwapTicksLeft;
        combat.SwapTime = static_cast<f32>(combat.SwapTicksLeft) / 120.0f;
        combat.PhaseTime = combat.SwapTime;
        if (combat.SwapTicksLeft == 0)
            combat.Phase = ActionPhase::Idle;
    }
}

void RefreshExhaustion(CombatState& combat, f32 stamina)
{
    const bool wasExhausted_ = combat.Exhausted;
    combat.Exhausted = stamina <= 0.0f;
    if (combat.Exhausted && !wasExhausted_)
        combat.StaminaRegenDelay = Max(combat.StaminaRegenDelay, kStaminaRegenDelaySeconds);
}

void NoteStaminaSpent(CombatState& combat, f32 stamina)
{
    combat.StaminaRegenDelay = kStaminaRegenDelaySeconds;
    RefreshExhaustion(combat, stamina);
}

void RegenStamina(CombatState& combat, f32& stamina, f32 maxStamina, f32 dt, const WeightStats& stats,
                  bool blocking, ActionPhase phase)
{
    RefreshExhaustion(combat, stamina);
    if (combat.StaminaRegenDelay > 0.0f) {
        combat.StaminaRegenDelay = Max(0.0f, combat.StaminaRegenDelay - dt);
        return;
    }
    if (phase == ActionPhase::Dodge || phase == ActionPhase::Brace)
        return;
    if (blocking)
        return;
    stamina = Min(maxStamina, stamina + kBaseStaminaRegen * stats.StaminaRegenMul * dt);
    RefreshExhaustion(combat, stamina);
}

bool CanStartAttack(const CombatState& combat)
{
    return combat.Phase == ActionPhase::Idle;
}

bool TryStartAttack(CombatState& combat, f32& stamina, const AttackDef& attack,
                    const WeightStats& stats, f32 attackTimingMultiplier)
{
    if (!CanStartAttack(combat))
        return false;
    RefreshExhaustion(combat, stamina);
    if (attack.Heavy && combat.Exhausted)
        return false;

    AttackDef scaled_ = ScaleAttack(attack, stats, attackTimingMultiplier);
    if (!combat.Exhausted && stamina < scaled_.StaminaCost)
        return false;
    if (combat.Exhausted && !attack.Heavy)
        scaled_.Recovery *= kExhaustedLightRecoveryMul;

    stamina = Max(0.0f, stamina - scaled_.StaminaCost);
    NoteStaminaSpent(combat, stamina);
    combat.CurrentAttack = scaled_;
    combat.HeavyAttack = scaled_.Heavy;
    combat.Phase = ActionPhase::Startup;
    combat.PhaseTime = scaled_.Windup;
    combat.AttackConnected = false;
    combat.HitTargets.clear();
    ++combat.AttackSerial;
    combat.Blocking = false;
    return true;
}

f32 RecoveryProgress(const CombatState& combat)
{
    if (combat.Phase != ActionPhase::Recovery || combat.CurrentAttack.Recovery <= 0.0f)
        return 1.0f;
    const f32 elapsed_ = combat.CurrentAttack.Recovery - combat.PhaseTime;
    return Clamp(elapsed_ / combat.CurrentAttack.Recovery, 0.0f, 1.0f);
}

bool CanDodgeCancel(const CombatState& combat)
{
    if (combat.Phase == ActionPhase::Idle || combat.Phase == ActionPhase::Swap)
        return true;
    if (combat.Phase == ActionPhase::Recovery)
        return RecoveryProgress(combat) + 0.0001f >= combat.CurrentAttack.CancelToDodgeAt;
    return combat.Phase == ActionPhase::Startup && combat.CurrentAttack.DodgeCancelWindup;
}

bool CanBlockCancel(const CombatState& combat)
{
    if (combat.Phase == ActionPhase::Idle)
        return true;
    if (combat.Phase == ActionPhase::Recovery)
        return RecoveryProgress(combat) + 0.0001f >= combat.CurrentAttack.CancelToBlockAt;
    return false;
}

bool TryStartSwap(CombatState& combat, int swapTicks)
{
    if (combat.Phase != ActionPhase::Idle)
        return false;
    const int ticks_ = swapTicks < 1 ? 1 : swapTicks;
    combat.Phase = ActionPhase::Swap;
    combat.SwapTicksLeft = static_cast<u16>(ticks_);
    combat.SwapTime = static_cast<f32>(ticks_) / 120.0f;
    combat.PhaseTime = combat.SwapTime;
    combat.Blocking = false;
    combat.AttackConnected = false;
    return true;
}

bool AlreadyHitTarget(const CombatState& combat, u32 targetId)
{
    return std::find(combat.HitTargets.begin(), combat.HitTargets.end(), targetId) !=
           combat.HitTargets.end();
}

void RememberHitTarget(CombatState& combat, u32 targetId)
{
    if (!AlreadyHitTarget(combat, targetId))
        combat.HitTargets.push_back(targetId);
}

bool TryStartDodge(CombatState& combat, f32& stamina, Vec2& facing, Vec2& velocity, Vec2 move,
                   const WeightStats& stats)
{
    if (!CanDodgeCancel(combat))
        return false;
    RefreshExhaustion(combat, stamina);
    if (combat.Exhausted)
        return false;
    const f32 cost_ = stats.DodgeStaminaCost;
    if (stamina < cost_)
        return false;
    stamina -= cost_;
    NoteStaminaSpent(combat, stamina);
    combat.Blocking = false;
    combat.AttackConnected = false;
    const Vec2 dir_ = LengthSquared(move) > 0.01f ? Normalize(move) : SafeFacing(facing);
    facing = dir_;
    combat.PhaseTime = stats.DodgeDuration;
    if (stats.DodgeIsBrace) {
        combat.Phase = ActionPhase::Brace;
        combat.IFrames = 0.0f; // brace reduces chip damage; it is not a roll
        velocity = {};
    } else {
        combat.IFrames = stats.DodgeIFrames;
        combat.Phase = ActionPhase::Dodge;
        const f32 speed_ = stats.DodgeDistance / Max(0.05f, stats.DodgeDuration);
        velocity = dir_ * speed_;
    }
    return true;
}

void AdvanceCombat(CombatState& combat, f32 dt)
{
    if (combat.Phase == ActionPhase::Idle || combat.Phase == ActionPhase::Stagger ||
        combat.Phase == ActionPhase::Swap || combat.Phase == ActionPhase::Dead)
        return;

    combat.PhaseTime -= dt;
    if (combat.PhaseTime > 0.0f)
        return;

    if (combat.Phase == ActionPhase::Startup) {
        combat.Phase = ActionPhase::Active;
        combat.PhaseTime = combat.CurrentAttack.Active;
        combat.AttackConnected = false;
        return;
    }
    if (combat.Phase == ActionPhase::Active) {
        combat.Phase = ActionPhase::Recovery;
        combat.PhaseTime = combat.CurrentAttack.Recovery;
        if (!combat.AttackConnected)
            combat.PhaseTime *= Max(1.0f, combat.CurrentAttack.WhiffRecoveryMul);
        return;
    }
    combat.Phase = ActionPhase::Idle;
    combat.PhaseTime = 0.0f;
}

HitOutcome ApplyHit(CombatState& defenderCombat, f32& health, f32& stamina, f32& poise, f32 maxPoise,
                    Vec2& defenderVelocity, Vec2 defenderPosition, Vec2 defenderFacing,
                    Vec2 attackerPosition, f32 damage, f32 knockback, f32 poiseDamage,
                    f32 staggerResist, const WeightStats& defenderStats,
                    const Inventory& defenderInventory, bool heavy, f32 guardBreak,
                    f32 guardStaminaMult)
{
    (void)maxPoise;
    HitOutcome outcome_{};
    if (health <= 0.0f || defenderCombat.IFrames > 0.0f)
        return outcome_;

    f32 remaining_ = damage;
    const bool bracing_ = defenderCombat.Phase == ActionPhase::Brace;
    if ((defenderCombat.Blocking || bracing_) &&
        FacingToward(defenderPosition, defenderFacing, attackerPosition)) {
        outcome_.Blocked = true;
        const f32 blockMitigation_ =
            Clamp(kBlockMitigation + defenderInventory.BlockBonus(), 0.0f, 0.88f);
        f32 remainFactor_ = 1.0f - blockMitigation_;
        if (bracing_)
            remainFactor_ *= 0.55f;
        RefreshExhaustion(defenderCombat, stamina);
        if (defenderCombat.Exhausted)
            remainFactor_ *= kExhaustedBlockChipMul;
        remaining_ *= Clamp(remainFactor_, 0.12f, 0.85f);
        remaining_ *= (1.0f - Clamp(defenderInventory.ArmorBlockChipResist(), 0.0f, 0.95f));
        stamina = Max(0.0f, stamina - defenderStats.BlockStaminaCost * Max(1.0f, guardStaminaMult));
        NoteStaminaSpent(defenderCombat, stamina);
        if (stamina <= 0.0f && defenderCombat.Phase != ActionPhase::Stagger) {
            defenderCombat.Blocking = false;
            defenderCombat.Phase = ActionPhase::Stagger;
            defenderCombat.StaggerTicksLeft = kStaggerDurationTicks;
            defenderCombat.StaggerTime = kStaggerStunSeconds;
            defenderCombat.HeavyStagger = heavy;
            outcome_.Staggered = true;
        }
    }

    remaining_ *= (1.0f - ArmorMitigation(defenderInventory.ArmorRating()));
    health = Max(0.0f, health - remaining_);
    defenderCombat.HitFlash = 0.12f;

    f32 poiseHit_ = poiseDamage * defenderStats.IncomingPoiseMul * (outcome_.Blocked ? 0.45f : 1.0f);
    if (outcome_.Blocked)
        poiseHit_ += Max(0.0f, guardBreak);
    const bool alreadyStaggered_ = defenderCombat.Phase == ActionPhase::Stagger;
    if (poiseHit_ > 0.0f) {
        poise -= poiseHit_;
        if (poise < 0.0f)
            poise = 0.0f;
        defenderCombat.PoiseRegenWaitTicks = kPoiseRegenDelayTicks;
        defenderCombat.PoiseRegenDelay = kPoiseRegenDelaySeconds;
    }
    const bool overwhelm_ = heavy && !outcome_.Blocked && poiseHit_ >= staggerResist;
    if (!alreadyStaggered_ && (overwhelm_ || poise <= 0.0f) && health > 0.0f) {
        defenderCombat.Phase = ActionPhase::Stagger;
        defenderCombat.StaggerTicksLeft = kStaggerDurationTicks;
        defenderCombat.StaggerTime = kStaggerStunSeconds;
        defenderCombat.HeavyStagger = heavy || guardBreak >= 12.0f;
        defenderCombat.Blocking = false;
        defenderCombat.AttackConnected = false;
        outcome_.Staggered = true;
    }

    const Vec2 away_ = SafeFacing(defenderPosition - attackerPosition);
    const f32 resist_ = Max(0.35f, defenderStats.KnockbackResist);
    const f32 armorKnock_ = 1.0f - Clamp(defenderInventory.ArmorKnockbackResist(), 0.0f, 0.95f);
    defenderVelocity +=
        away_ * ((knockback * armorKnock_) / resist_) * (outcome_.Blocked ? 0.35f : 1.0f);

    outcome_.Landed = true;
    outcome_.Damage = remaining_;
    if (health <= 0.0f) {
        defenderCombat.Phase = ActionPhase::Dead;
        defenderVelocity = {};
        outcome_.Killed = true;
    }
    return outcome_;
}

} // namespace Graveweight
