#include "Anim/KnightAnim.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include <Emerald/Math/Math.h>

namespace Graveweight {

namespace {

using Emerald::Clamp;
using Emerald::Vec2;

constexpr f32 kSector = 0.785398163f;

int DirIndex(KnightDir dir)
{
    return static_cast<int>(dir);
}

KnightDir DirFromIndex(int index)
{
    int wrapped_ = index % 8;
    if (wrapped_ < 0)
        wrapped_ += 8;
    return static_cast<KnightDir>(wrapped_);
}

int CircularDistance(KnightDir a, KnightDir b)
{
    const int delta_ = std::abs(DirIndex(a) - DirIndex(b));
    return std::min(delta_, 8 - delta_);
}

bool Westward(KnightDir dir)
{
    return dir == KnightDir::SouthWest || dir == KnightDir::West || dir == KnightDir::NorthWest;
}

bool CanMirror(const char* suffix)
{
    return std::strcmp(suffix, "e") == 0 || std::strcmp(suffix, "se") == 0 ||
           std::strcmp(suffix, "ne") == 0;
}

KnightDir DirFromSuffix(const char* suffix, bool flipX)
{
    if (suffix[0] == 's' && suffix[1] == 'e')
        return flipX ? KnightDir::SouthWest : KnightDir::SouthEast;
    if (suffix[0] == 's')
        return KnightDir::South;
    if (suffix[0] == 'n' && suffix[1] == 'e')
        return flipX ? KnightDir::NorthWest : KnightDir::NorthEast;
    if (suffix[0] == 'n')
        return KnightDir::North;
    return flipX ? KnightDir::West : KnightDir::East;
}

struct DrawnCandidate {
    const char* Suffix = "s";
    bool FlipX = false;
    KnightDir Presented = KnightDir::South;
};

void ConsiderCandidate(DrawnCandidate& best, int& bestDist, bool& bestFlip, const char* suffix,
                       bool flipX, KnightDir requested)
{
    const KnightDir presented_ = DirFromSuffix(suffix, flipX);
    const int dist_ = CircularDistance(requested, presented_);
    if (dist_ < bestDist || (dist_ == bestDist && bestFlip && !flipX)) {
        best = {suffix, flipX, presented_};
        bestDist = dist_;
        bestFlip = flipX;
    }
}

const char* const* ClipDrawnList(KnightClip clip, int& count)
{
    static constexpr const char* kSouth[] = {"s"};
    static constexpr const char* kEast[] = {"e"};
    static constexpr const char* kSouthEast[] = {"se"};
    static constexpr const char* kBraced[] = {"e", "s"};
    switch (clip) {
    case KnightClip::DodgeRoll:
    case KnightClip::DodgeHop:
        count = 1;
        return kEast;
    case KnightClip::Death:
        count = 1;
        return kSouthEast;
    case KnightClip::DodgeBraced:
    case KnightClip::Block:
        count = 2;
        return kBraced;
    default:
        count = 1;
        return kSouth;
    }
}

f32 PhaseProgress(f32 phaseTime, f32 phaseDuration)
{
    const f32 duration_ = phaseDuration > 0.0001f ? phaseDuration : 0.0001f;
    return Clamp(1.0f - phaseTime / duration_, 0.0f, 0.999f);
}

int FpsFrame(f32 clipTime, f32 fps, int frameCount)
{
    if (frameCount <= 1)
        return 0;
    const int raw_ = static_cast<int>(std::floor(std::max(0.0f, clipTime) * fps));
    if (raw_ >= frameCount)
        return frameCount - 1;
    return std::max(0, raw_);
}

Vec2 MirrorOffset(Vec2 offset, bool flipX)
{
    if (flipX)
        offset.x = -offset.x;
    return offset;
}

} // namespace

KnightDir KnightDirFromFacing(Vec2 facing)
{
    const f32 angle_ = std::atan2(facing.y, facing.x);
    int sector_ = static_cast<int>(std::floor((angle_ + kSector * 0.5f) / kSector));
    if (sector_ < 0)
        sector_ += 8;
    sector_ %= 8;
    return DirFromIndex(sector_);
}

KnightFacing ResolveKnightFacing(Vec2 facing, KnightClip clip)
{
    KnightFacing result_{};
    result_.Requested = KnightDirFromFacing(facing);
    if (clip == KnightClip::Idle) {
        switch (result_.Requested) {
        case KnightDir::East:
            result_.Suffix = "e";
            break;
        case KnightDir::SouthEast:
            result_.Suffix = "se";
            break;
        case KnightDir::South:
            result_.Suffix = "s";
            break;
        case KnightDir::SouthWest:
            result_.Suffix = "se";
            result_.FlipX = true;
            break;
        case KnightDir::West:
            result_.Suffix = "e";
            result_.FlipX = true;
            break;
        case KnightDir::NorthWest:
            result_.Suffix = "ne";
            result_.FlipX = true;
            break;
        case KnightDir::North:
            result_.Suffix = "n";
            break;
        case KnightDir::NorthEast:
            result_.Suffix = "ne";
            break;
        }
        return result_;
    }

    int count_ = 0;
    const char* const* suffixes_ = ClipDrawnList(clip, count_);
    DrawnCandidate best_{suffixes_[0], false, DirFromSuffix(suffixes_[0], false)};
    int bestDist_ = 8;
    bool bestFlip_ = true;
    for (int i_ = 0; i_ < count_; ++i_) {
        ConsiderCandidate(best_, bestDist_, bestFlip_, suffixes_[i_], false, result_.Requested);
        if (CanMirror(suffixes_[i_]))
            ConsiderCandidate(best_, bestDist_, bestFlip_, suffixes_[i_], true, result_.Requested);
    }
    result_.Suffix = best_.Suffix;
    result_.FlipX = best_.FlipX;
    if (!result_.FlipX && Westward(result_.Requested) && result_.Suffix[0] == 's' &&
        result_.Suffix[1] != 'e')
        result_.FlipX = true;
    return result_;
}

KnightClip DodgeClipForTier(WeightTier tier)
{
    switch (tier) {
    case WeightTier::Light:
    case WeightTier::Medium:
        return KnightClip::DodgeRoll;
    case WeightTier::Heavy:
        return KnightClip::DodgeHop;
    case WeightTier::Overloaded:
        return KnightClip::DodgeBraced;
    }
    return KnightClip::DodgeRoll;
}

KnightClip SelectKnightClip(const KnightAnimInput& input)
{
    if (!input.Alive || input.Phase == ActionPhase::Dead)
        return KnightClip::Death;
    if (input.Phase == ActionPhase::Stagger)
        return KnightClip::Hit;
    if (input.PackDropping)
        return KnightClip::DropPack;
    if (input.PackPickingUp)
        return KnightClip::PickupPack;
    if (input.HeavyAttack &&
        (input.Phase == ActionPhase::Startup || input.Phase == ActionPhase::Active ||
         input.Phase == ActionPhase::Recovery))
        return KnightClip::HeavyAttack;
    if (input.Phase == ActionPhase::Brace)
        return KnightClip::DodgeBraced;
    if (input.Phase == ActionPhase::Dodge)
        return DodgeClipForTier(input.Tier);
    if (input.Blocking)
        return KnightClip::Block;
    return KnightClip::Idle;
}

int KnightClipFrameCount(KnightClip clip)
{
    switch (clip) {
    case KnightClip::HeavyAttack:
        return 5;
    case KnightClip::DodgeRoll:
    case KnightClip::Death:
        return 4;
    case KnightClip::DodgeHop:
    case KnightClip::DropPack:
    case KnightClip::PickupPack:
        return 3;
    case KnightClip::DodgeBraced:
    case KnightClip::Hit:
    case KnightClip::Block:
        return 2;
    case KnightClip::Idle:
        return 1;
    }
    return 1;
}

f32 KnightClipFps(KnightClip clip)
{
    switch (clip) {
    case KnightClip::DodgeRoll:
        return 16.0f;
    case KnightClip::DodgeHop:
    case KnightClip::Hit:
        return 12.0f;
    case KnightClip::DodgeBraced:
    case KnightClip::Block:
        return 8.0f;
    case KnightClip::Death:
        return 6.0f;
    case KnightClip::DropPack:
    case KnightClip::PickupPack:
        return 10.0f;
    default:
        return 0.0f;
    }
}

bool KnightClipHoldsLastFrame(KnightClip clip)
{
    return clip == KnightClip::Death || clip == KnightClip::Hit || clip == KnightClip::DodgeRoll ||
           clip == KnightClip::DodgeHop || clip == KnightClip::DodgeBraced ||
           clip == KnightClip::Block || clip == KnightClip::DropPack ||
           clip == KnightClip::PickupPack;
}

int SelectKnightSourceFrame(KnightClip clip, const KnightAnimInput& input)
{
    if (clip == KnightClip::HeavyAttack) {
        const f32 progress_ = PhaseProgress(input.PhaseTime, input.PhaseDuration);
        if (input.Phase == ActionPhase::Startup)
            return progress_ < 0.5f ? 0 : 1;
        if (input.Phase == ActionPhase::Active)
            return 2;
        if (input.Phase == ActionPhase::Recovery)
            return progress_ < 0.5f ? 3 : 0;
        return 0;
    }
    if (clip == KnightClip::Idle)
        return 0;

    const int count_ = KnightClipFrameCount(clip);
    const int playback_ = FpsFrame(input.ClipTime, KnightClipFps(clip), count_);
    if (clip == KnightClip::PickupPack)
        return (count_ - 1) - playback_;
    if (clip == KnightClip::HeavyAttack)
        return playback_;
    return playback_;
}

KnightPose EvaluateKnightPose(const KnightAnimInput& input)
{
    KnightPose pose_{};
    pose_.Clip = SelectKnightClip(input);
    pose_.Facing = ResolveKnightFacing(input.Facing, pose_.Clip);
    pose_.Origin = kKnightFeetOrigin;
    pose_.PixelSnap = true;
    pose_.SourceFrame = SelectKnightSourceFrame(pose_.Clip, input);
    if (pose_.Clip == KnightClip::HeavyAttack) {
        if (input.Phase == ActionPhase::Startup)
            pose_.PlaybackIndex = pose_.SourceFrame;
        else if (input.Phase == ActionPhase::Active)
            pose_.PlaybackIndex = 2;
        else if (input.Phase == ActionPhase::Recovery)
            pose_.PlaybackIndex = pose_.SourceFrame == 0 ? 4 : 3;
        else
            pose_.PlaybackIndex = 0;
    } else if (pose_.Clip == KnightClip::PickupPack) {
        pose_.PlaybackIndex = (KnightClipFrameCount(pose_.Clip) - 1) - pose_.SourceFrame;
    } else {
        pose_.PlaybackIndex = pose_.SourceFrame;
    }

    const bool facingAway_ = input.Facing.y < -0.15f;
    pose_.Layers.BackpackInFront = facingAway_;
    pose_.Layers.ShieldInFront = !facingAway_;
    pose_.Layers.WeaponInFront = !facingAway_;
    pose_.DrawBackpack = input.HasBackpack;
    pose_.DrawWeapon = input.HasWeapon;
    pose_.DrawShield =
        input.HasShield && (input.Blocking || pose_.Clip == KnightClip::DodgeBraced ||
                            pose_.Clip == KnightClip::Block || input.Phase == ActionPhase::Brace);

    pose_.BackpackOffset = MirrorOffset({facingAway_ ? 0.0f : -1.0f, -22.0f}, pose_.Facing.FlipX);
    pose_.WeaponOffset = MirrorOffset({12.0f, -16.0f}, pose_.Facing.FlipX);
    pose_.ShieldOffset = MirrorOffset({10.0f, -18.0f}, pose_.Facing.FlipX);
    if (pose_.DrawShield && pose_.SourceFrame == 1 &&
        (pose_.Clip == KnightClip::DodgeBraced || pose_.Clip == KnightClip::Block))
        pose_.ShieldOffset.y += 2.0f;

    if (pose_.Clip != KnightClip::Idle) {
        char stem_[80] = {};
        const char* family_ = "idle";
        switch (pose_.Clip) {
        case KnightClip::HeavyAttack:
            family_ = "attack_heavy";
            break;
        case KnightClip::DodgeRoll:
            family_ = "dodge_roll";
            break;
        case KnightClip::DodgeHop:
            family_ = "dodge_hop";
            break;
        case KnightClip::DodgeBraced:
        case KnightClip::Block:
            family_ = "dodge_braced";
            break;
        case KnightClip::Hit:
            family_ = "hit";
            break;
        case KnightClip::Death:
            family_ = "death";
            break;
        case KnightClip::DropPack:
        case KnightClip::PickupPack:
            family_ = "drop_pack";
            break;
        case KnightClip::Idle:
            break;
        }
        std::snprintf(stem_, sizeof(stem_), "knight_heavy_%s_%s_%02d", family_, pose_.Facing.Suffix,
                      pose_.SourceFrame);
        pose_.FileStem = stem_;
    }
    return pose_;
}

const char* KnightClipName(KnightClip clip)
{
    switch (clip) {
    case KnightClip::Idle:
        return "IDLE";
    case KnightClip::HeavyAttack:
        return "HEAVY ATTACK";
    case KnightClip::DodgeRoll:
        return "DODGE ROLL";
    case KnightClip::DodgeHop:
        return "HEAVY HOP";
    case KnightClip::DodgeBraced:
        return "BRACED GUARD";
    case KnightClip::Hit:
        return "HIT";
    case KnightClip::Death:
        return "DEATH";
    case KnightClip::DropPack:
        return "DROP PACK";
    case KnightClip::PickupPack:
        return "PICKUP PACK";
    case KnightClip::Block:
        return "BLOCK";
    }
    return "IDLE";
}

std::string KnightFrameFileName(const KnightPose& pose)
{
    if (pose.FileStem.empty())
        return {};
    return pose.FileStem + ".png";
}

std::string KnightIdleSpritePath(bool armored, const KnightFacing& idleFacing)
{
    return std::string("characters/") + (armored ? "knight_heavy_idle_" : "knight_bare_idle_") +
           idleFacing.Suffix + ".png";
}

std::string ResolveKnightBodySprite(const KnightPose& pose, bool localFramePresent, bool armored,
                                    const KnightFacing& idleFacing)
{
    if (pose.Clip != KnightClip::Idle && localFramePresent && !pose.FileStem.empty())
        return pose.FileStem + ".png";
    return KnightIdleSpritePath(armored, idleFacing);
}

f32 KnightPhaseDuration(const CombatState& combat, const WeightStats& stats)
{
    switch (combat.Phase) {
    case ActionPhase::Startup:
        return combat.CurrentAttack.Windup;
    case ActionPhase::Active:
        return combat.CurrentAttack.Active;
    case ActionPhase::Recovery:
        return combat.CurrentAttack.Recovery;
    case ActionPhase::Dodge:
    case ActionPhase::Brace:
        return stats.DodgeDuration;
    case ActionPhase::Stagger:
        return combat.StaggerTime > 0.0f ? combat.StaggerTime : kStaggerStunSeconds;
    default:
        return 0.0f;
    }
}

} // namespace Graveweight
