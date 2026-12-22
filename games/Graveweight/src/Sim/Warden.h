#pragma once

// The Iron Warden, Graveweight's first-floor boss. Armor stages, attack choice, and telegraphs
// live here. Arena owns the entity, the sealed gate, and the fixed-step update.

#include <vector>

#include <Emerald/Math/Vec2.h>
#include <Emerald/Physics/Collision.h>

#include "Sim/Attacks.h"
#include "Sim/Combat.h"
#include "Sim/Items.h"

namespace Graveweight {

inline constexpr f32 kWardenMaxHealth = 300.0f;
inline constexpr f32 kWardenMaxStamina = 100.0f;
inline constexpr f32 kWardenStageTwoRatio = 0.66f;
inline constexpr f32 kWardenStageThreeRatio = 0.33f;
inline constexpr f32 kWardenShedSeconds = 0.90f;
inline constexpr f32 kWardenResumeStaminaFraction = 0.50f;
// Distance bands along the line to the player. Cleave is in the face, slam is the narrow pocket
// in front of that, and the lunge closes a kite. Shape numbers live on the attack defs.
inline constexpr f32 kWardenCleaveRange = 46.0f;
inline constexpr f32 kWardenSlamRange = 96.0f;
inline constexpr f32 kWardenLungeRange = 130.0f;
// Startup of Lunging Crush moves at encumbered speed along the facing locked at commitment.
inline constexpr f32 kWardenLungeMoveMul = 1.0f;
inline constexpr f32 kBossDoorTouchEpsilon = 0.05f;

enum class WardenMove : u8 { None, Overhead, Cleave, Lunge };

enum class BossEventKind : u8 { Seal, Unseal, Shed, Reward, Defeat };

struct BossEvent {
    BossEventKind Kind = BossEventKind::Seal;
    Emerald::Vec2 Position{};
    ItemId Item = ItemId::None;
    Craftsmanship Quality = Craftsmanship::Standard;
    ArmorTier Armor = ArmorTier::None;
    f32 Amount = 0.0f;
};

struct ShedPlate {
    Emerald::Vec2 Position{};
    ArmorTier Armor = ArmorTier::Heavy;
};

struct BossHudState {
    bool Visible = false;
    bool WarnSeal = false;
    bool Sealed = false;
    bool Shedding = false;
    bool Recovering = false;
    f32 Health = 0.0f;
    f32 MaxHealth = 0.0f;
    f32 Stamina = 0.0f;
    f32 MaxStamina = 0.0f;
    ArmorTier Armor = ArmorTier::None;
};

// Live preview of the committed swing. Shape fields match the hitbox Combat will test.
struct WardenTelegraph {
    bool Visible = false;
    AttackId Attack = AttackId::WardenOverhead;
    AttackShape Shape = AttackShape::ImpactCircle;
    ActionPhase Phase = ActionPhase::Idle;
    Emerald::Vec2 Origin{};
    Emerald::Vec2 Facing{1.0f, 0.0f};
    f32 Reach = 0.0f;
    f32 ArcDeg = 0.0f;
    f32 ArcDot = 0.0f;
    f32 ImpactRadius = 0.0f;
    f32 ImpactOffset = 0.0f;
    f32 CapsuleWidth = 0.0f;
    f32 PhaseTime = 0.0f;
    f32 PhaseDuration = 0.0f;
};

struct Entity;

[[nodiscard]] int WardenStageIndexForHealth(f32 health, f32 maxHealth);
[[nodiscard]] ItemId WardenArmorForStage(int stageIndex);
[[nodiscard]] ArmorTier WardenArmorTierForStage(int stageIndex);
[[nodiscard]] const AttackDef& WardenMoveAttack(WardenMove move);
[[nodiscard]] AttackDef ScaledWardenMove(const Entity& warden, WardenMove move);
[[nodiscard]] f32 WardenMoveStaminaCost(const Entity& warden, WardenMove move);
[[nodiscard]] bool WardenCanAfford(const Entity& warden, WardenMove move);
[[nodiscard]] bool WardenReadyToResume(const Entity& warden, WardenMove move);
[[nodiscard]] WardenMove ChooseWardenMove(Emerald::Vec2 wardenPosition, Emerald::Vec2 playerPosition);
[[nodiscard]] WardenTelegraph MakeWardenTelegraph(const Entity& warden);
[[nodiscard]] bool CircleClearsDoor(Emerald::Vec2 position, f32 radius,
                                    const std::vector<Emerald::Aabb>& doorways);

} // namespace Graveweight
