#pragma once

// Locates the private, gitignored animation folder. Public builds never require these files.

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Graveweight {

inline constexpr const char* kLocalAnimDirName = "local_anim";
inline constexpr const char* kLocalAnimEnvVar = "GRAVEWEIGHT_ANIM_DIR";

[[nodiscard]] std::string ReadLocalAnimEnvOverride();
[[nodiscard]] std::filesystem::path
ResolveLocalAnimDir(std::string_view envOverride,
                    const std::vector<std::filesystem::path>& candidates);
[[nodiscard]] std::filesystem::path FindLocalAnimDir();
[[nodiscard]] bool LocalAnimFramePresent(const std::filesystem::path& dir,
                                         std::string_view fileName);
[[nodiscard]] std::vector<std::string> ExpectedKnightAnimFiles();

} // namespace Graveweight
