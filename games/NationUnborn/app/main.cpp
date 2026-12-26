// A Nation Unborn playable tactical prototype. The simulation stays in
// NationUnbornSim; this executable is the Emerald adapter.

#include <cstring>
#include <iostream>
#include <string>

#include <Emerald/Emerald.h>

#include "NationUnborn/BattleState.h"
#include "NationUnbornApp.h"

namespace {

bool ParseSide(const std::string& text, NationUnborn::i32& side)
{
    if (text == "1" || text == "patriot" || text == "Patriot") {
        side = 1;
        return true;
    }
    if (text == "2" || text == "crown" || text == "Crown") {
        side = 2;
        return true;
    }
    return false;
}

} // namespace

int main(int argc, char** argv)
{
    NationUnbornApp::LaunchOptions launch_;
    launch_.Session.m_Fixture = NationUnborn::SessionFixture::Playtest;
    launch_.Session.m_ContentRoot = NationUnborn::DefaultContentRoot();

    for (int i_ = 1; i_ < argc; ++i_) {
        const std::string arg_ = argv[i_];
        auto need_ = [&](const char* name) -> std::string {
            if (i_ + 1 >= argc) {
                std::cerr << "missing value for " << name << "\n";
                return {};
            }
            return argv[++i_];
        };
        if (arg_ == "--side") {
            if (!ParseSide(need_("--side"), launch_.Session.m_PlayerSide))
                return 2;
            launch_.AutoStart = true;
        } else if (arg_ == "--delegated") {
            launch_.Session.m_PlayerDelegated = true;
        } else if (arg_ == "--synthetic") {
            launch_.Session.m_Fixture = NationUnborn::SessionFixture::Synthetic;
        } else if (arg_ == "--playtest") {
            launch_.Session.m_Fixture = NationUnborn::SessionFixture::Playtest;
        } else if (arg_ == "--auto-complete") {
            launch_.AutoComplete = true;
            launch_.AutoStart = true;
            launch_.Session.m_PlayerDelegated = true;
        } else if (arg_ == "--metrics") {
            launch_.RecordMetrics = true;
        } else if (arg_ == "--metrics-out") {
            launch_.RecordMetrics = true;
            launch_.MetricsPath = need_("--metrics-out");
        } else if (arg_ == "--save-replay") {
            launch_.ReplayOut = need_("--save-replay");
        } else if (arg_ == "--content") {
            launch_.Session.m_ContentRoot = need_("--content");
        } else if (arg_ == "--seed") {
            launch_.Session.m_HasSeed = true;
            launch_.Session.m_Seed =
                static_cast<NationUnborn::u64>(std::strtoull(need_("--seed").c_str(), nullptr, 10));
        }
    }

    Emerald::ApplicationSpec spec;
    spec.Window.Title = "A Nation Unborn";
    spec.Window.Width = 1280;
    spec.Window.Height = 720;
    spec.ClearColor = {0.07f, 0.09f, 0.08f, 1.0f};
    spec.ShaderFormats = Emerald::ShaderFormatFromMask(EMERALD_SHADER_FORMATS);
    spec.Args = {argv, static_cast<usize>(argc)};
    return NationUnbornApp{spec, launch_}.Run();
}
