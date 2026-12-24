#pragma once

// Headless knight animation selection. Frame choice, direction fallback, combat-phase
// sync, and equipment attachment live here so tests can run without a GPU or private art.

#include <string>

#include <Emerald/Math/Vec2.h>

#include "Sim/Combat.h"
#include "Sim/Weight.h"

namespace Graveweight {

enum class KnightClip : u8 {
    Idle,
    HeavyAttack,
    DodgeRoll,
    DodgeHop,
    DodgeBraced,
    Hit,
    Death,
    DropPack,
    PickupPack,
    Block
};

enum class KnightDir : u8 { East, SouthEast, South, SouthWest, West, NorthWest, North, NorthEast };

struct KnightFacing {
    KnightDir Requested = KnightDir::South;
    const char* Suffix = "s";
    bool FlipX = false;
};

struct KnightLayerOrder {
    bool BackpackInFront = false;
    bool ShieldInFront = true;
    bool WeaponInFront = true;
};

struct KnightPose {
    KnightClip Clip = KnightClip::Idle;
    int PlaybackIndex = 0;
    int SourceFrame = 0;
    KnightFacing Facing{};
    Emerald::Vec2 Origin{0.5f, 1.0f};
    bool PixelSnap = true;
    Emerald::Vec2 BackpackOffset{0.0f, -22.0f};
    Emerald::Vec2 ShieldOffset{10.0f, -18.0f};
    Emerald::Vec2 WeaponOffset{12.0f, -16.0f};
    KnightLayerOrder Layers{};
    bool DrawShield = false;
    bool DrawBackpack = false;
    bool DrawWeapon = false;
    std::string FileStem;
};

struct KnightAnimInput {
    ActionPhase Phase = ActionPhase::Idle;
    f32 PhaseTime = 0.0f;
    f32 PhaseDuration = 0.0f;
    f32 ClipTime = 0.0f;
    WeightTier Tier = WeightTier::Medium;
    Emerald::Vec2 Facing{0.0f, 1.0f};
    bool HeavyAttack = false;
    bool Blocking = false;
    bool Alive = true;
    bool PackDropping = false;
    bool PackPickingUp = false;
    bool HasShield = false;
    bool HasBackpack = false;
    bool HasWeapon = false;
};

inline constexpr Emerald::Vec2 kKnightFeetOrigin{0.5f, 1.0f};

[[nodiscard]] KnightDir KnightDirFromFacing(Emerald::Vec2 facing);
[[nodiscard]] KnightFacing ResolveKnightFacing(Emerald::Vec2 facing, KnightClip clip);
[[nodiscard]] KnightClip SelectKnightClip(const KnightAnimInput& input);
[[nodiscard]] KnightClip DodgeClipForTier(WeightTier tier);
[[nodiscard]] int KnightClipFrameCount(KnightClip clip);
[[nodiscard]] f32 KnightClipFps(KnightClip clip);
[[nodiscard]] bool KnightClipHoldsLastFrame(KnightClip clip);
[[nodiscard]] int SelectKnightSourceFrame(KnightClip clip, const KnightAnimInput& input);
[[nodiscard]] KnightPose EvaluateKnightPose(const KnightAnimInput& input);
[[nodiscard]] const char* KnightClipName(KnightClip clip);
[[nodiscard]] std::string KnightFrameFileName(const KnightPose& pose);
[[nodiscard]] std::string KnightIdleSpritePath(bool armored, const KnightFacing& idleFacing);
[[nodiscard]] std::string ResolveKnightBodySprite(const KnightPose& pose, bool localFramePresent,
                                                  bool armored, const KnightFacing& idleFacing);
[[nodiscard]] f32 KnightPhaseDuration(const CombatState& combat, const WeightStats& stats);

} // namespace Graveweight
