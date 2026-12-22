#pragma once

// Reusable attacks, hitboxes, damage, block, dodge, poise and knockback. Players and enemies
// share this path; each swing carries its own AttackDef, scaled by the shared weight component.

#include <vector>

#include <Emerald/Math/Vec2.h>

#include "Sim/Attacks.h"
#include "Sim/Inventory.h"
#include "Sim/Weight.h"

namespace Graveweight {

enum class ActionPhase : u8 { Idle, Startup, Active, Recovery, Dodge, Brace, Stagger, Swap, Dead };

struct CombatState {
    ActionPhase Phase = ActionPhase::Idle;
    f32 PhaseTime = 0.0f;
    f32 StaggerTime = 0.0f;
    f32 IFrames = 0.0f;
    f32 AttackCooldown = 0.0f;
    f32 HitFlash = 0.0f;
    f32 SwapTime = 0.0f;
    f32 PoiseRegenDelay = 0.0f;
    u16 PoiseRegenWaitTicks = 0;
    u16 StaggerTicksLeft = 0;
    u16 SwapTicksLeft = 0;
    AttackDef CurrentAttack{};
    std::vector<u32> HitTargets;
    u32 AttackSerial = 0;
    bool HeavyAttack = false;
    bool Blocking = false;
    bool AttackConnected = false;
    bool Exhausted = false;
    bool HeavyStagger = false;
    f32 StaminaRegenDelay = 0.0f;
};

inline constexpr u32 kPlayerHitId = 0xFFFFFFFFu;
inline constexpr f32 kHeavyHitStopSeconds = 0.080f;
inline constexpr f32 kLightHitStopSeconds = 0.0f;
inline constexpr f32 kStaminaRegenDelaySeconds = 0.60f;
inline constexpr f32 kExhaustedLightRecoveryMul = 1.45f;
inline constexpr f32 kExhaustedBlockChipMul = 1.55f;
inline constexpr f32 kBlockMitigation = 0.70f; // 70% incoming damage reduced
inline constexpr f32 kArmorDefenseK = 50.0f;
inline constexpr f32 kMaxArmorMitigation = 0.75f; // never reaches 100%

struct Hitbox {
    Emerald::Vec2 Origin{};
    Emerald::Vec2 Facing{1.0f, 0.0f};
    AttackShape Shape = AttackShape::ArcSector;
    f32 Reach = 32.0f;
    f32 ArcDot = 0.15f;
    f32 CapsuleWidth = 14.0f;
    f32 ImpactRadius = 48.0f;
    f32 ImpactOffset = 38.0f;
};

struct HitOutcome {
    bool Landed = false;
    bool Blocked = false;
    bool Staggered = false;
    bool Killed = false;
    f32 Damage = 0.0f;
};

[[nodiscard]] Hitbox MakeHitbox(Emerald::Vec2 origin, Emerald::Vec2 facing, const AttackDef& attack);
[[nodiscard]] bool HitboxHits(const Hitbox& hitbox, Emerald::Vec2 target, f32 targetRadius);
[[nodiscard]] f32 HitAngularDeviation(const Hitbox& hitbox, Emerald::Vec2 target);
inline constexpr u16 kPoiseRegenDelayTicks = 180;
inline constexpr u16 kStaggerDurationTicks = 54;
[[nodiscard]] bool FacingToward(Emerald::Vec2 origin, Emerald::Vec2 facing, Emerald::Vec2 point);
[[nodiscard]] f32 ArmorMitigation(f32 defenseRating);

void TickCombatTimers(CombatState& combat, f32 dt, f32& poise, f32 maxPoise, f32 poiseRegen);
void RefreshExhaustion(CombatState& combat, f32 stamina);
void NoteStaminaSpent(CombatState& combat, f32 stamina);
void RegenStamina(CombatState& combat, f32& stamina, f32 maxStamina, f32 dt, const WeightStats& stats,
                  bool blocking, ActionPhase phase);
bool TryStartAttack(CombatState& combat, f32& stamina, const AttackDef& attack,
                    const WeightStats& stats, f32 attackTimingMultiplier = 1.0f);
bool TryStartDodge(CombatState& combat, f32& stamina, Emerald::Vec2& facing, Emerald::Vec2& velocity,
                   Emerald::Vec2 move, const WeightStats& stats);
bool TryStartSwap(CombatState& combat, int swapTicks);
void AdvanceCombat(CombatState& combat, f32 dt);
[[nodiscard]] bool CanDodgeCancel(const CombatState& combat);
[[nodiscard]] bool CanBlockCancel(const CombatState& combat);
[[nodiscard]] bool CanStartAttack(const CombatState& combat);
[[nodiscard]] bool AlreadyHitTarget(const CombatState& combat, u32 targetId);
void RememberHitTarget(CombatState& combat, u32 targetId);

HitOutcome ApplyHit(CombatState& defenderCombat, f32& health, f32& stamina, f32& poise,
                    f32 maxPoise, Emerald::Vec2& defenderVelocity, Emerald::Vec2 defenderPosition,
                    Emerald::Vec2 defenderFacing, Emerald::Vec2 attackerPosition, f32 damage,
                    f32 knockback, f32 poiseDamage, f32 staggerResist, const WeightStats& defenderStats,
                    const Inventory& defenderInventory, bool heavy, f32 guardBreak = 0.0f,
                    f32 guardStaminaMult = 1.0f);

} // namespace Graveweight
