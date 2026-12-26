#include "Test.h"

#include "NationUnborn/Sim.h"

#include <cstring>

TEST(NationUnbornSimSmoke)
{
    CHECK(NationUnborn::SimLibraryName() != nullptr);
    CHECK(std::strcmp(NationUnborn::SimLibraryName(), "NationUnbornSim") == 0);
    CHECK(NationUnborn::SimScaffoldRevision() == 0);
}

TEST(NationUnbornSimLinksWithoutGraphics)
{
    // NationUnbornSim is a C++20 static library. This executable is the headless
    // CTest target and must keep running with no window, GPU, or SDL.
    CHECK(NationUnborn::SimScaffoldRevision() >= 0);
}
