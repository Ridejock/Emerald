#include "Test.h"

#include "NationUnborn/BattleState.h"
#include "NationUnborn/Sim.h"

#include <fstream>
#include <sstream>
#include <string>

#if defined(SDL_h_) || defined(SDL_MAJOR_VERSION) || defined(SDL_INIT_VIDEO)
#error "NationUnbornTests must not include SDL headers"
#endif

using namespace NationUnborn;

namespace {

std::string ReadAll(const std::string& path)
{
    std::ifstream in_(path);
    std::ostringstream out_;
    out_ << in_.rdbuf();
    return out_.str();
}

} // namespace

TEST(T29_EmeraldGraveweightRegressionGate)
{
    // T29 is the milestone regression gate: Emerald's original suite and
    // GraveweightTests must stay green. This headless test records the gate and
    // checks that NationUnborn still builds as its own zero-SDL library.
    CHECK(std::string(SimLibraryName()) == "NationUnbornSim");
#ifdef NATION_UNBORN_SOURCE_DIR
    const std::string readme_ = ReadAll(std::string(NATION_UNBORN_SOURCE_DIR) + "/README.md");
    CHECK(readme_.find("GraveweightTests") != std::string::npos);
    CHECK(readme_.find("EMERALD_BUILD_NATION_UNBORN") != std::string::npos);
    CHECK(readme_.find("ctest --preset debug") != std::string::npos);
    CHECK(readme_.find("ctest --preset release") != std::string::npos);
#else
    CHECK(false);
#endif
}

TEST(T30_HeadlessHasNoSdlDependency)
{
    CHECK(SimScaffoldRevision() >= 1);
    CHECK(LoadSyntheticBattlefield().m_Ok);
#ifdef NATION_UNBORN_SOURCE_DIR
    const std::string readme_ = ReadAll(std::string(NATION_UNBORN_SOURCE_DIR) + "/README.md");
    CHECK(readme_.find("cmake -S games/NationUnborn -B build/nation-unborn-standalone") !=
          std::string::npos);
    CHECK(readme_.find("NationUnbornTests") != std::string::npos);
    const std::string cmake_ = ReadAll(std::string(NATION_UNBORN_SOURCE_DIR) + "/CMakeLists.txt");
    CHECK(cmake_.find("SDL3::SDL3") == std::string::npos);
    CHECK(cmake_.find("target_link_libraries(NationUnbornSim") == std::string::npos);
    CHECK(cmake_.find("FetchContent_Declare") == std::string::npos);
    CHECK(cmake_.find("nlohmann") == std::string::npos);
    CHECK(cmake_.find(
              "target_link_libraries(NationUnbornTests PRIVATE NationUnbornAi NationUnbornSim)") !=
          std::string::npos);
    CHECK(cmake_.find("NationUnbornHeadless") != std::string::npos);
    CHECK(cmake_.find("NationUnbornAi") != std::string::npos);
    CHECK(
        cmake_.find(
            "target_link_libraries(NationUnbornHeadless PRIVATE NationUnbornAi NationUnbornSim)") !=
        std::string::npos);
    CHECK(cmake_.find("SDL3::SDL3") == std::string::npos);
#else
    CHECK(false);
#endif
}
