// Deadweight Phase 0: one arena that proves weight-driven combat feel.
// See games/Deadweight/README.md for controls and the three validation scenarios.

#include <string>

#include <Emerald/Emerald.h>

#include "DeadweightApp.h"

int main(int argc, char** argv)
{
    Emerald::ApplicationSpec spec;
    spec.Window.Title = "Deadweight";
    spec.Window.Width = 1280;
    spec.Window.Height = 720;
    spec.ClearColor = {0.06f, 0.05f, 0.05f, 1.0f};
    spec.ShaderFormats = Emerald::ShaderFormatFromMask(EMERALD_SHADER_FORMATS);
    spec.Args = {argv, static_cast<usize>(argc)};
    return DeadweightApp{spec}.Run();
}
