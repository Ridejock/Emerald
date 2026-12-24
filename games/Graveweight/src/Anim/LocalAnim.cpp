#include "Anim/LocalAnim.h"

#include <algorithm>
#include <cstdlib>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <Emerald/Core/Paths.h>
#include <Emerald/Math/Vec2.h>

#include "Anim/KnightAnim.h"

#ifndef GRAVEWEIGHT_SOURCE_ASSETS
#define GRAVEWEIGHT_SOURCE_ASSETS ""
#endif

namespace Graveweight {

std::string ReadLocalAnimEnvOverride()
{
#if defined(_WIN32)
    char value_[1024] = {};
    const DWORD length_ =
        GetEnvironmentVariableA(kLocalAnimEnvVar, value_, static_cast<DWORD>(sizeof(value_)));
    if (length_ == 0 || length_ >= sizeof(value_))
        return {};
    return value_;
#else
    const char* value_ = std::getenv(kLocalAnimEnvVar);
    if (value_ == nullptr || value_[0] == '\0')
        return {};
    return value_;
#endif
}

std::filesystem::path ResolveLocalAnimDir(std::string_view envOverride,
                                          const std::vector<std::filesystem::path>& candidates)
{
    namespace fs = std::filesystem;
    if (!envOverride.empty())
        return fs::path(envOverride);
    for (const fs::path& candidate_ : candidates) {
        std::error_code error_;
        if (fs::exists(candidate_, error_) && fs::is_directory(candidate_, error_))
            return candidate_;
    }
    if (!candidates.empty())
        return candidates.front();
    return fs::path("assets") / kLocalAnimDirName;
}

std::filesystem::path FindLocalAnimDir()
{
    namespace fs = std::filesystem;
    std::vector<fs::path> candidates_;
    candidates_.push_back(Emerald::Paths::GetBasePath() / "assets" / kLocalAnimDirName);
    candidates_.push_back(fs::current_path() / "assets" / kLocalAnimDirName);
    candidates_.push_back(fs::current_path() / "bin" / "assets" / kLocalAnimDirName);
    candidates_.push_back(fs::current_path() / "build" / "debug" / "bin" / "assets" /
                          kLocalAnimDirName);
    candidates_.push_back(fs::current_path() / "build" / "release" / "bin" / "assets" /
                          kLocalAnimDirName);
    const char* sourceAssets_ = GRAVEWEIGHT_SOURCE_ASSETS;
    if (sourceAssets_ != nullptr && sourceAssets_[0] != '\0')
        candidates_.push_back(fs::path(sourceAssets_) / kLocalAnimDirName);
    return ResolveLocalAnimDir(ReadLocalAnimEnvOverride(), candidates_);
}

bool LocalAnimFramePresent(const std::filesystem::path& dir, std::string_view fileName)
{
    if (dir.empty() || fileName.empty())
        return false;
    std::error_code error_;
    const std::filesystem::path path_ = dir / std::string(fileName);
    return std::filesystem::is_regular_file(path_, error_);
}

std::vector<std::string> ExpectedKnightAnimFiles()
{
    std::vector<std::string> files_;
    KnightAnimInput input_{};
    input_.Alive = true;
    input_.HasShield = true;
    const auto addClip_ = [&](KnightClip clip, ActionPhase phase, bool heavy, WeightTier tier,
                              Emerald::Vec2 facing, bool dropping, bool picking) {
        input_.Phase = phase;
        input_.HeavyAttack = heavy;
        input_.Tier = tier;
        input_.Facing = facing;
        input_.PackDropping = dropping;
        input_.PackPickingUp = picking;
        input_.Blocking = clip == KnightClip::Block;
        input_.Alive = clip != KnightClip::Death;
        const int frames_ = KnightClipFrameCount(clip);
        for (int i_ = 0; i_ < frames_; ++i_) {
            if (clip == KnightClip::HeavyAttack) {
                if (i_ < 2) {
                    input_.Phase = ActionPhase::Startup;
                    input_.PhaseDuration = 1.0f;
                    input_.PhaseTime = i_ == 0 ? 0.75f : 0.25f;
                } else if (i_ == 2) {
                    input_.Phase = ActionPhase::Active;
                    input_.PhaseDuration = 1.0f;
                    input_.PhaseTime = 0.5f;
                } else {
                    input_.Phase = ActionPhase::Recovery;
                    input_.PhaseDuration = 1.0f;
                    input_.PhaseTime = i_ == 3 ? 0.75f : 0.25f;
                }
            } else {
                input_.ClipTime = static_cast<f32>(i_) / std::max(1.0f, KnightClipFps(clip));
            }
            const KnightPose pose_ = EvaluateKnightPose(input_);
            const std::string name_ = KnightFrameFileName(pose_);
            if (!name_.empty())
                files_.push_back(name_);
        }
    };

    addClip_(KnightClip::HeavyAttack, ActionPhase::Startup, true, WeightTier::Medium, {0.0f, 1.0f},
             false, false);
    addClip_(KnightClip::DodgeRoll, ActionPhase::Dodge, false, WeightTier::Light, {1.0f, 0.0f},
             false, false);
    addClip_(KnightClip::DodgeHop, ActionPhase::Dodge, false, WeightTier::Heavy, {1.0f, 0.0f},
             false, false);
    addClip_(KnightClip::DodgeBraced, ActionPhase::Brace, false, WeightTier::Overloaded,
             {1.0f, 0.0f}, false, false);
    addClip_(KnightClip::DodgeBraced, ActionPhase::Brace, false, WeightTier::Overloaded,
             {0.0f, 1.0f}, false, false);
    addClip_(KnightClip::Hit, ActionPhase::Stagger, false, WeightTier::Medium, {0.0f, 1.0f}, false,
             false);
    addClip_(KnightClip::Death, ActionPhase::Dead, false, WeightTier::Medium, {1.0f, 1.0f}, false,
             false);
    addClip_(KnightClip::DropPack, ActionPhase::Idle, false, WeightTier::Medium, {0.0f, 1.0f}, true,
             false);

    files_.push_back("item_shield_kite.png");
    files_.push_back("knight_heavy_shield.png");
    return files_;
}

} // namespace Graveweight
