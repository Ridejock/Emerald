// NationUnbornHeadless: load a scenario, run shared AI/simulation, write reports
// and versioned replays. No SDL, window, or Emerald renderer.

#include "NationUnborn/AiProfile.h"
#include "NationUnborn/BattleRunner.h"
#include "NationUnborn/BattleState.h"
#include "NationUnborn/Events.h"
#include "NationUnborn/Hash.h"
#include "NationUnborn/Replay.h"
#include "NationUnborn/Report.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace NationUnborn;

namespace {

struct Options {
    std::string m_Rules = DefaultRulesPath();
    std::string m_Scenario = DefaultScenarioPath();
    std::string m_Ai = DefaultAiPath();
    std::string m_PresetA = "basic";
    std::string m_PresetB = "coordinated";
    std::string m_ReplayIn;
    std::string m_ReplayOut;
    std::string m_ReportOut;
    bool m_HasSeed = false;
    u64 m_Seed = 0;
    bool m_Stress = false;
    bool m_Matrix = false;
    i32 m_HoldTurns = 0;
    bool m_Help = false;
};

void PrintHelp()
{
    std::cout << "NationUnbornHeadless --scenario PATH --rules PATH --seed N\n"
              << "  --preset-a basic|coordinated --preset-b basic|coordinated\n"
              << "  --ai PATH --replay PATH --save-replay PATH --report PATH --stress\n"
              << "  --hold-turns N --matrix\n";
}

bool ParseArgs(int argc, char** argv, Options& options)
{
    for (int i_ = 1; i_ < argc; ++i_) {
        const std::string arg_ = argv[i_];
        auto need_ = [&](const char* name) -> std::string {
            if (i_ + 1 >= argc) {
                std::cerr << "missing value for " << name << "\n";
                return {};
            }
            return argv[++i_];
        };
        if (arg_ == "--help" || arg_ == "-h")
            options.m_Help = true;
        else if (arg_ == "--scenario")
            options.m_Scenario = need_("--scenario");
        else if (arg_ == "--rules")
            options.m_Rules = need_("--rules");
        else if (arg_ == "--ai")
            options.m_Ai = need_("--ai");
        else if (arg_ == "--preset-a")
            options.m_PresetA = need_("--preset-a");
        else if (arg_ == "--preset-b")
            options.m_PresetB = need_("--preset-b");
        else if (arg_ == "--replay")
            options.m_ReplayIn = need_("--replay");
        else if (arg_ == "--save-replay")
            options.m_ReplayOut = need_("--save-replay");
        else if (arg_ == "--report")
            options.m_ReportOut = need_("--report");
        else if (arg_ == "--seed") {
            options.m_HasSeed = true;
            options.m_Seed = static_cast<u64>(std::strtoull(need_("--seed").c_str(), nullptr, 10));
        } else if (arg_ == "--stress")
            options.m_Stress = true;
        else if (arg_ == "--matrix")
            options.m_Matrix = true;
        else if (arg_ == "--hold-turns")
            options.m_HoldTurns = std::atoi(need_("--hold-turns").c_str());
        else {
            std::cerr << "unknown argument " << arg_ << "\n";
            return false;
        }
    }
    return true;
}

Scenario MakeStressScenario(const Scenario& base)
{
    Scenario scenario_ = base;
    scenario_.m_ScenarioId = "synthetic_stress_40";
    scenario_.m_Width = 40;
    scenario_.m_Height = 30;
    scenario_.m_Cells.assign(static_cast<std::size_t>(40 * 30), Terrain::Open);
    scenario_.m_Objective.m_Hex = Hex{20, 15};
    scenario_.m_Objective.m_HoldTurns = 99;
    for (BrigadeDef& brigade_ : scenario_.m_Brigades)
        brigade_.m_Objective = Hex{20, 15};
    scenario_.m_Units.clear();
    i32 idA_ = 1001;
    i32 idB_ = 2001;
    for (i32 i_ = 0; i_ < 20; ++i_) {
        UnitDef a_;
        a_.m_Id = idA_++;
        a_.m_Side = 1;
        a_.m_Brigade = i_ < 10 ? 11 : 12;
        a_.m_Type = UnitType::Infantry;
        a_.m_Hex = Hex{12, 4 + i_};
        a_.m_Facing = 0;
        a_.m_Formation = Formation::Column;
        a_.m_Strength = 220;
        a_.m_Morale = 75;
        a_.m_Cohesion = 80;
        a_.m_Discipline = 70;
        a_.m_Experience = 40;
        a_.m_Ammo = 20;
        a_.m_Leadership = 60;
        scenario_.m_Units.push_back(a_);
        UnitDef b_ = a_;
        b_.m_Id = idB_++;
        b_.m_Side = 2;
        b_.m_Brigade = i_ < 10 ? 21 : 22;
        b_.m_Hex = Hex{27, 4 + i_};
        b_.m_Facing = 3;
        scenario_.m_Units.push_back(b_);
    }
    scenario_.m_ContentHash = ComputeScenarioHash(scenario_);
    return scenario_;
}

void PrintReport(const RunnerResult& result)
{
    std::cout << "hash " << FormatContentHash(result.m_Hash) << "\n";
    std::cout << "result " << BattleResultName(result.m_Report.m_Outcome.m_Result) << " winner "
              << result.m_Report.m_Outcome.m_WinnerSide << " reason "
              << result.m_Report.m_Outcome.m_Reason << "\n";
    std::cout << "turns " << result.m_Turns << " reconciled "
              << (result.m_Report.m_Reconciled ? "yes" : "no") << "\n";
}

} // namespace

int main(int argc, char** argv)
{
    Options options_;
    if (!ParseArgs(argc, argv, options_))
        return 2;
    if (options_.m_Help) {
        PrintHelp();
        return 0;
    }

    RulesLoadResult rules_ = LoadRulesFromFile(options_.m_Rules);
    if (!rules_.m_Ok) {
        std::cerr << "failed to load rules\n";
        return 1;
    }
    if (options_.m_HoldTurns > 0) {
        rules_.m_Rules.m_Objective.m_HoldTurns = options_.m_HoldTurns;
        rules_.m_Rules.m_ContentHash = ComputeRulesHash(rules_.m_Rules);
    }

    if (!options_.m_ReplayIn.empty()) {
        const ReplayLoadResult replay_ = LoadReplayFromFile(options_.m_ReplayIn);
        if (!replay_.m_Ok) {
            std::cerr << "failed to load replay\n";
            return 1;
        }
        const ScenarioLoadResult scenario_ =
            LoadScenarioFromFile(options_.m_Scenario, rules_.m_Rules);
        if (!scenario_.m_Ok) {
            std::cerr << "failed to load scenario\n";
            return 1;
        }
        ApplyScenarioObjectiveHold(rules_.m_Rules, scenario_.m_Scenario);
        const ReplayRunResult ran_ =
            ReplayBattle(rules_.m_Rules, scenario_.m_Scenario, replay_.m_Replay);
        if (!ran_.m_Ok) {
            std::cerr << "replay rejected or hash mismatch\n";
            return 1;
        }
        std::cout << "replay hash " << FormatContentHash(ran_.m_FinalHash) << "\n";
        return 0;
    }

    ScenarioLoadResult scenario_ = LoadScenarioFromFile(options_.m_Scenario, rules_.m_Rules);
    if (!scenario_.m_Ok) {
        std::cerr << "failed to load scenario\n";
        return 1;
    }
    if (options_.m_HasSeed) {
        scenario_.m_Scenario.m_Seed = options_.m_Seed;
        scenario_.m_Scenario.m_ContentHash = ComputeScenarioHash(scenario_.m_Scenario);
    }
    if (options_.m_HoldTurns > 0) {
        scenario_.m_Scenario.m_Objective.m_HoldTurns = options_.m_HoldTurns;
        scenario_.m_Scenario.m_ContentHash = ComputeScenarioHash(scenario_.m_Scenario);
    }
    ApplyScenarioObjectiveHold(rules_.m_Rules, scenario_.m_Scenario);
    if (options_.m_Stress) {
        scenario_.m_Scenario = MakeStressScenario(scenario_.m_Scenario);
        rules_.m_Rules.m_Objective.m_HoldTurns = 99;
        rules_.m_Rules.m_ContentHash = ComputeRulesHash(rules_.m_Rules);
    }

    const AiLoadResult ai_ = LoadAiFromFile(options_.m_Ai);
    if (!ai_.m_Ok) {
        std::cerr << "failed to load AI profile\n";
        return 1;
    }

    if (options_.m_Matrix) {
        const char* presets_[] = {"basic", "coordinated"};
        for (const char* presetA_ : presets_) {
            for (const char* presetB_ : presets_) {
                for (u64 seed_ = 1; seed_ <= 20; ++seed_) {
                    Scenario seeded_ = scenario_.m_Scenario;
                    seeded_.m_Seed = seed_;
                    seeded_.m_ContentHash = ComputeScenarioHash(seeded_);
                    const RunnerResult row_ =
                        RunAiBattle(rules_.m_Rules, seeded_, ai_.m_Profile, presetA_, presetB_,
                                    ControllerKind::Immediate, ControllerKind::Immediate);
                    if (!row_.m_Ok) {
                        std::cerr << row_.m_Error << "\n";
                        return 1;
                    }
                    i32 volleys_ = 0;
                    i32 charges_ = 0;
                    i32 moves_ = 0;
                    i32 stalls_ = 0;
                    i32 blocked_ = 0;
                    i32 routs_ = 0;
                    i32 rallies_ = 0;
                    i32 withdraws_ = 0;
                    for (const BattleEvent& event_ : row_.m_Events) {
                        if (event_.m_Kind == EventKind::VolleyFired)
                            volleys_ += 1;
                        else if (event_.m_Kind == EventKind::ChargeResolved)
                            charges_ += 1;
                        else if (event_.m_Kind == EventKind::MoveAccepted)
                            moves_ += 1;
                        else if (event_.m_Kind == EventKind::Stalled)
                            stalls_ += 1;
                        else if (event_.m_Kind == EventKind::MoveBlocked)
                            blocked_ += 1;
                        else if (event_.m_Kind == EventKind::Routed)
                            routs_ += 1;
                        else if (event_.m_Kind == EventKind::Rallied)
                            rallies_ += 1;
                        else if (event_.m_Kind == EventKind::Withdrawn)
                            withdraws_ += 1;
                    }
                    i32 ammoA_ = 0;
                    i32 ammoB_ = 0;
                    i32 casA_ = 0;
                    i32 casB_ = 0;
                    i32 moraleA_ = 0;
                    i32 moraleB_ = 0;
                    i32 cohesionA_ = 0;
                    i32 cohesionB_ = 0;
                    i32 countA_ = 0;
                    i32 countB_ = 0;
                    for (const UnitBattleSummary& unit_ : row_.m_Report.m_Units) {
                        if (unit_.m_Side == 1) {
                            ammoA_ += unit_.m_AmmoSpent;
                            casA_ += unit_.m_Casualties;
                            moraleA_ += unit_.m_Morale;
                            cohesionA_ += unit_.m_Cohesion;
                            countA_ += 1;
                        } else if (unit_.m_Side == 2) {
                            ammoB_ += unit_.m_AmmoSpent;
                            casB_ += unit_.m_Casualties;
                            moraleB_ += unit_.m_Morale;
                            cohesionB_ += unit_.m_Cohesion;
                            countB_ += 1;
                        }
                    }
                    std::cout << "matrix hold=" << rules_.m_Rules.m_Objective.m_HoldTurns
                              << " a=" << presetA_ << " b=" << presetB_ << " seed=" << seed_
                              << " winner=" << row_.m_Report.m_Outcome.m_WinnerSide
                              << " result=" << BattleResultName(row_.m_Report.m_Outcome.m_Result)
                              << " reason=" << row_.m_Report.m_Outcome.m_Reason
                              << " turns=" << row_.m_Turns << " volleys=" << volleys_
                              << " charges=" << charges_ << " ammoA=" << ammoA_
                              << " ammoB=" << ammoB_ << " casA=" << casA_ << " casB=" << casB_
                              << " routs=" << routs_ << " rallies=" << rallies_
                              << " withdraws=" << withdraws_ << " moves=" << moves_
                              << " stalls=" << stalls_ << " blocked=" << blocked_
                              << " moraleA=" << (countA_ == 0 ? 0 : moraleA_ / countA_)
                              << " moraleB=" << (countB_ == 0 ? 0 : moraleB_ / countB_)
                              << " cohesionA=" << (countA_ == 0 ? 0 : cohesionA_ / countA_)
                              << " cohesionB=" << (countB_ == 0 ? 0 : cohesionB_ / countB_)
                              << " hash=" << FormatContentHash(row_.m_Hash) << "\n";
                }
            }
        }
        return 0;
    }

    const auto start_ = std::chrono::steady_clock::now();
    const RunnerResult result_ =
        RunAiBattle(rules_.m_Rules, scenario_.m_Scenario, ai_.m_Profile, options_.m_PresetA,
                    options_.m_PresetB, ControllerKind::Immediate, ControllerKind::Immediate);
    const auto end_ = std::chrono::steady_clock::now();
    const auto ms_ = std::chrono::duration_cast<std::chrono::milliseconds>(end_ - start_).count();
    if (!result_.m_Ok) {
        std::cerr << result_.m_Error << "\n";
        return 1;
    }
    PrintReport(result_);
    std::cout << "runtime_ms " << ms_ << "\n";
    if (!options_.m_ReplayOut.empty()) {
        std::string error_;
        ReplayFile replay_ = result_.m_Replay;
        replay_.m_RulesHash = rules_.m_Rules.m_ContentHash;
        replay_.m_ScenarioHash = scenario_.m_Scenario.m_ContentHash;
        replay_.m_Seed = scenario_.m_Scenario.m_Seed;
        if (!SaveReplayToFile(replay_, options_.m_ReplayOut, error_)) {
            std::cerr << error_ << "\n";
            return 1;
        }
    }
    return 0;
}
