// Graveweight: weight-driven combat, dungeon floors, and the Phase 1 run loop.
// See games/Graveweight/README.md for controls and the three validation scenarios.

#include <string>

#include <Emerald/Emerald.h>

#include "GraveweightApp.h"

int main(int argc, char** argv)
{
    Emerald::ApplicationSpec spec;
    spec.Window.Title = "Graveweight";
    spec.Window.Width = 1280;
    spec.Window.Height = 720;
    spec.ClearColor = {0.06f, 0.05f, 0.05f, 1.0f};
    spec.ShaderFormats = Emerald::ShaderFormatFromMask(EMERALD_SHADER_FORMATS);
    spec.Args = {argv, static_cast<usize>(argc)};
    return GraveweightApp{spec}.Run();
}
