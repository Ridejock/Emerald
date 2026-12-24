#include "Test.h"

#include <filesystem>
#include <fstream>
#include <string>

#include "Anim/KnightAnim.h"
#include "Anim/LocalAnim.h"
#include "Sim/Attacks.h"
#include "Sim/Combat.h"
#include "Sim/Weight.h"

using namespace Graveweight;

namespace {

KnightAnimInput BaseInput()
{
    KnightAnimInput input_{};
    input_.Alive = true;
    input_.Facing = {0.0f, 1.0f};
    input_.Tier = WeightTier::Medium;
    input_.HasBackpack = true;
    input_.HasWeapon = true;
    input_.HasShield = true;
    return input_;
}

} // namespace

TEST(KnightAnimHeavyAttackFollowsCombatPhases)
{
    KnightAnimInput input_ = BaseInput();
    input_.HeavyAttack = true;
    input_.Phase = ActionPhase::Startup;
    input_.PhaseDuration = 0.24f;

    input_.PhaseTime = 0.20f;
    KnightPose pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.Clip == KnightClip::HeavyAttack);
    CHECK(pose_.SourceFrame == 0);
    CHECK(pose_.FileStem == "knight_heavy_attack_heavy_s_00");

    input_.PhaseTime = 0.05f;
    pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.SourceFrame == 1);
    CHECK(pose_.FileStem == "knight_heavy_attack_heavy_s_01");

    input_.Phase = ActionPhase::Active;
    input_.PhaseDuration = 0.11f;
    input_.PhaseTime = 0.04f;
    pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.SourceFrame == 2);
    CHECK(pose_.FileStem == "knight_heavy_attack_heavy_s_02");

    input_.Phase = ActionPhase::Recovery;
    input_.PhaseDuration = 0.28f;
    input_.PhaseTime = 0.20f;
    pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.SourceFrame == 3);
    CHECK(pose_.FileStem == "knight_heavy_attack_heavy_s_03");

    input_.PhaseTime = 0.05f;
    pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.SourceFrame == 0);
    CHECK(pose_.PlaybackIndex == 4);
    CHECK(pose_.FileStem == "knight_heavy_attack_heavy_s_00");
}

TEST(KnightAnimPickupPackPlaysInReverse)
{
    KnightAnimInput input_ = BaseInput();
    input_.PackPickingUp = true;
    input_.ClipTime = 0.0f;
    KnightPose pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.Clip == KnightClip::PickupPack);
    CHECK(pose_.SourceFrame == 2);
    CHECK(pose_.FileStem == "knight_heavy_drop_pack_s_02");

    input_.ClipTime = 0.10f;
    pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.SourceFrame == 1);

    input_.ClipTime = 0.20f;
    pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.SourceFrame == 0);
    CHECK(pose_.FileStem == "knight_heavy_drop_pack_s_00");
}

TEST(KnightAnimDropPackPlaysForward)
{
    KnightAnimInput input_ = BaseInput();
    input_.PackDropping = true;
    input_.ClipTime = 0.0f;
    CHECK(EvaluateKnightPose(input_).SourceFrame == 0);
    input_.ClipTime = 0.10f;
    CHECK(EvaluateKnightPose(input_).SourceFrame == 1);
    input_.ClipTime = 0.20f;
    CHECK(EvaluateKnightPose(input_).SourceFrame == 2);
}

TEST(KnightAnimDodgeFollowsWeightTier)
{
    CHECK(DodgeClipForTier(WeightTier::Light) == KnightClip::DodgeRoll);
    CHECK(DodgeClipForTier(WeightTier::Medium) == KnightClip::DodgeRoll);
    CHECK(DodgeClipForTier(WeightTier::Heavy) == KnightClip::DodgeHop);
    CHECK(DodgeClipForTier(WeightTier::Overloaded) == KnightClip::DodgeBraced);

    KnightAnimInput input_ = BaseInput();
    input_.Phase = ActionPhase::Dodge;
    input_.Tier = WeightTier::Light;
    CHECK(EvaluateKnightPose(input_).Clip == KnightClip::DodgeRoll);
    input_.Tier = WeightTier::Heavy;
    CHECK(EvaluateKnightPose(input_).Clip == KnightClip::DodgeHop);
    input_.Phase = ActionPhase::Brace;
    input_.Tier = WeightTier::Overloaded;
    CHECK(EvaluateKnightPose(input_).Clip == KnightClip::DodgeBraced);
}

TEST(KnightAnimDirectionFallbackAndMirroring)
{
    const KnightFacing westRoll_ = ResolveKnightFacing({-1.0f, 0.0f}, KnightClip::DodgeRoll);
    CHECK(std::string(westRoll_.Suffix) == "e");
    CHECK(westRoll_.FlipX);

    const KnightFacing southWestHop_ = ResolveKnightFacing({-1.0f, 1.0f}, KnightClip::DodgeHop);
    CHECK(std::string(southWestHop_.Suffix) == "e");
    CHECK(southWestHop_.FlipX);

    const KnightFacing northWestRoll_ = ResolveKnightFacing({-1.0f, -1.0f}, KnightClip::DodgeRoll);
    CHECK(std::string(northWestRoll_.Suffix) == "e");
    CHECK(northWestRoll_.FlipX);

    const KnightFacing southAttack_ = ResolveKnightFacing({0.0f, 1.0f}, KnightClip::HeavyAttack);
    CHECK(std::string(southAttack_.Suffix) == "s");
    CHECK(!southAttack_.FlipX);

    const KnightFacing westAttack_ = ResolveKnightFacing({-1.0f, 0.0f}, KnightClip::HeavyAttack);
    CHECK(std::string(westAttack_.Suffix) == "s");
    CHECK(westAttack_.FlipX);

    const KnightFacing deathSouth_ = ResolveKnightFacing({0.0f, 1.0f}, KnightClip::Death);
    CHECK(std::string(deathSouth_.Suffix) == "se");
    CHECK(!deathSouth_.FlipX);

    const KnightFacing deathWest_ = ResolveKnightFacing({-1.0f, 0.0f}, KnightClip::Death);
    CHECK(std::string(deathWest_.Suffix) == "se");
    CHECK(deathWest_.FlipX);

    const KnightFacing bracedSouth_ = ResolveKnightFacing({0.0f, 1.0f}, KnightClip::DodgeBraced);
    CHECK(std::string(bracedSouth_.Suffix) == "s");
    const KnightFacing bracedEast_ = ResolveKnightFacing({1.0f, 0.0f}, KnightClip::DodgeBraced);
    CHECK(std::string(bracedEast_.Suffix) == "e");
    CHECK(!bracedEast_.FlipX);
}

TEST(KnightAnimFeetPivotAndNativeScaleContract)
{
    KnightAnimInput input_ = BaseInput();
    input_.HeavyAttack = true;
    input_.Phase = ActionPhase::Active;
    input_.PhaseDuration = 0.11f;
    input_.PhaseTime = 0.05f;
    const KnightPose pose_ = EvaluateKnightPose(input_);
    CHECK_NEAR(pose_.Origin.x, 0.5f);
    CHECK_NEAR(pose_.Origin.y, 1.0f);
    CHECK(pose_.PixelSnap);
}

TEST(KnightAnimShieldSinksOnBracedGuardFrame1)
{
    KnightAnimInput input_ = BaseInput();
    input_.Blocking = true;
    input_.HasShield = true;
    input_.ClipTime = 0.0f;
    KnightPose pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.DrawShield);
    CHECK(pose_.SourceFrame == 0);
    const f32 firstY_ = pose_.ShieldOffset.y;

    input_.ClipTime = 0.13f;
    pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.SourceFrame == 1);
    CHECK(pose_.ShieldOffset.y > firstY_);
    CHECK_NEAR(pose_.ShieldOffset.y - firstY_, 2.0f);
}

TEST(KnightAnimLayerOrderFollowsFacing)
{
    KnightAnimInput input_ = BaseInput();
    input_.Facing = {0.0f, 1.0f};
    KnightPose south_ = EvaluateKnightPose(input_);
    CHECK(!south_.Layers.BackpackInFront);
    CHECK(south_.Layers.ShieldInFront);
    CHECK(south_.Layers.WeaponInFront);

    input_.Facing = {0.0f, -1.0f};
    KnightPose north_ = EvaluateKnightPose(input_);
    CHECK(north_.Layers.BackpackInFront);
    CHECK(!north_.Layers.ShieldInFront);
    CHECK(!north_.Layers.WeaponInFront);
}

TEST(KnightAnimFallsBackToIdleWhenLocalArtIsAbsent)
{
    KnightAnimInput input_ = BaseInput();
    input_.HeavyAttack = true;
    input_.Phase = ActionPhase::Active;
    input_.PhaseDuration = 0.11f;
    input_.PhaseTime = 0.02f;
    const KnightPose pose_ = EvaluateKnightPose(input_);
    const KnightFacing idle_ = ResolveKnightFacing(input_.Facing, KnightClip::Idle);
    const std::string missing_ = ResolveKnightBodySprite(pose_, false, true, idle_);
    CHECK(missing_ == "characters/knight_heavy_idle_s.png");
    const std::string present_ = ResolveKnightBodySprite(pose_, true, true, idle_);
    CHECK(present_ == "knight_heavy_attack_heavy_s_02.png");
}

TEST(KnightAnimLocalDirHonorsEnvAndMissingFiles)
{
    namespace fs = std::filesystem;
    const fs::path temp_ = fs::temp_directory_path() / "graveweight_anim_test";
    fs::remove_all(temp_);
    fs::create_directories(temp_);

    const fs::path resolved_ =
        ResolveLocalAnimDir(temp_.string(), {fs::path("assets") / "local_anim"});
    CHECK(resolved_ == temp_);
    CHECK(!LocalAnimFramePresent(temp_, "knight_heavy_attack_heavy_s_00.png"));

    const fs::path missingDir_ = ResolveLocalAnimDir("", {temp_ / "does_not_exist", temp_});
    CHECK(missingDir_ == temp_);

    fs::remove_all(temp_);
}

TEST(KnightAnimHitAndDeathUseApprovedFps)
{
    CHECK_NEAR(KnightClipFps(KnightClip::Hit), 12.0f);
    CHECK_NEAR(KnightClipFps(KnightClip::Death), 6.0f);
    CHECK(KnightClipHoldsLastFrame(KnightClip::Death));
    CHECK(KnightClipFrameCount(KnightClip::Death) == 4);

    KnightAnimInput input_ = BaseInput();
    input_.Alive = false;
    input_.Phase = ActionPhase::Dead;
    input_.ClipTime = 10.0f;
    const KnightPose pose_ = EvaluateKnightPose(input_);
    CHECK(pose_.Clip == KnightClip::Death);
    CHECK(pose_.SourceFrame == 3);
}
