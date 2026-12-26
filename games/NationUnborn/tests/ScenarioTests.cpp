#include "Test.h"

#include "NationUnborn/BattleState.h"
#include "NationUnborn/RulesProfile.h"
#include "NationUnborn/Scenario.h"

#include <fstream>
#include <sstream>
#include <string>

using namespace NationUnborn;

namespace {

std::string ReadAll(const std::string& path)
{
    std::ifstream in_(path);
    std::ostringstream out_;
    out_ << in_.rdbuf();
    return out_.str();
}

std::string ReplaceOnce(std::string text, const std::string& from, const std::string& to)
{
    const std::size_t pos_ = text.find(from);
    if (pos_ != std::string::npos)
        text.replace(pos_, from.size(), to);
    return text;
}

} // namespace

TEST(T04_InvalidScenarioFailsValidation)
{
    const RulesLoadResult rules_ = LoadRulesFromFile(DefaultRulesPath());
    CHECK(rules_.m_Ok);
    if (!rules_.m_Ok)
        return;
    const std::string valid_ = ReadAll(DefaultScenarioPath());
    CHECK(!valid_.empty());

    const ScenarioLoadResult good_ = LoadScenarioFromJson(valid_, rules_.m_Rules);
    CHECK(good_.m_Ok);

    const std::string duplicateId_ = ReplaceOnce(valid_, "\"id\": 102", "\"id\": 101");
    const ScenarioLoadResult dupId_ = LoadScenarioFromJson(duplicateId_, rules_.m_Rules);
    CHECK(!dupId_.m_Ok);
    CHECK(dupId_.m_Report.HasCode("duplicate_id"));

    const std::string duplicateHex_ =
        ReplaceOnce(valid_, "\"hex\": {\n        \"q\": 2,\n        \"r\": 8\n      }",
                    "\"hex\": {\n        \"q\": 2,\n        \"r\": 6\n      }");
    const ScenarioLoadResult dupHex_ = LoadScenarioFromJson(duplicateHex_, rules_.m_Rules);
    CHECK(!dupHex_.m_Ok);
    CHECK(dupHex_.m_Report.HasCode("duplicate_occupancy"));

    const std::string negative_ = ReplaceOnce(valid_, "\"strength\": 220", "\"strength\": -5");
    const ScenarioLoadResult neg_ = LoadScenarioFromJson(negative_, rules_.m_Rules);
    CHECK(!neg_.m_Ok);
    CHECK(neg_.m_Report.HasCode("negative_value"));

    const std::string unknown_ =
        ReplaceOnce(valid_, "\"type\": \"infantry\"", "\"type\": \"cavalry\"");
    const ScenarioLoadResult unk_ = LoadScenarioFromJson(unknown_, rules_.m_Rules);
    CHECK(!unk_.m_Ok);
    CHECK(unk_.m_Report.HasCode("unknown_enum"));

    const std::string badTerrain_ =
        ReplaceOnce(valid_, "\"terrain\": \"water\"", "\"terrain\": \"lava\"");
    const ScenarioLoadResult lava_ = LoadScenarioFromJson(badTerrain_, rules_.m_Rules);
    CHECK(!lava_.m_Ok);
    CHECK(lava_.m_Report.HasCode("unknown_enum"));

    const RulesLoadResult badRules_ = LoadRulesFromJson("{");
    CHECK(!badRules_.m_Ok);
    CHECK(badRules_.m_Report.HasCode("json_parse"));
}

TEST(SyntheticBattlefieldFixtureLoads)
{
    const BattleLoadResult loaded_ = LoadSyntheticBattlefield();
    CHECK(loaded_.m_Ok);
    if (!loaded_.m_Ok)
        return;

    const BattleState& state_ = loaded_.m_State;
    CHECK(state_.GetTurn() == 0);
    CHECK(state_.GetTick() == 0);
    CHECK(state_.GetPhase() == BattlePhase::Planning);
    CHECK(state_.GetSeed() == 1);
    CHECK(state_.GetRulesHash() != 0);
    CHECK(state_.GetScenarioHash() != 0);
    CHECK(state_.GetRulesHash() == state_.GetRules().m_ContentHash);
    CHECK(state_.GetScenarioHash() == state_.GetScenario().m_ContentHash);
    CHECK(state_.GetUnits().size() == 10);
    CHECK(state_.GetBrigades().size() == 4);
    CHECK(state_.GetScenario().m_Width == 24);
    CHECK(state_.GetScenario().m_Height == 18);
    CHECK((state_.GetObjective().m_Hex == Hex{12, 9}));

    const UnitState* patriot_ = state_.FindUnit(101);
    const UnitState* crown_ = state_.FindUnit(201);
    CHECK(patriot_ != nullptr);
    CHECK(crown_ != nullptr);
    if (patriot_ != nullptr) {
        CHECK((patriot_->m_Hex == Hex{2, 6}));
        CHECK(patriot_->m_Facing == 0);
        CHECK(patriot_->m_Strength == 220);
        CHECK(!patriot_->m_Routed);
    }
    if (crown_ != nullptr)
        CHECK(crown_->m_Facing == 3);

    CHECK((state_.UnitAt(Hex{2, 6}) != nullptr));
    CHECK((state_.UnitAt(Hex{5, 5}) == nullptr));

    bool sawRoad_ = false;
    bool sawWoods_ = false;
    bool sawHill_ = false;
    bool sawWater_ = false;
    bool sawOpen_ = false;
    for (i32 r_ = 0; r_ < state_.GetScenario().m_Height; ++r_) {
        for (i32 q_ = 0; q_ < state_.GetScenario().m_Width; ++q_) {
            switch (state_.GetScenario().TerrainAt(Hex{q_, r_})) {
            case Terrain::Road:
                sawRoad_ = true;
                break;
            case Terrain::Woods:
                sawWoods_ = true;
                break;
            case Terrain::Hill:
                sawHill_ = true;
                break;
            case Terrain::Water:
                sawWater_ = true;
                break;
            case Terrain::Open:
                sawOpen_ = true;
                break;
            }
        }
    }
    CHECK(sawRoad_ && sawWoods_ && sawHill_ && sawWater_ && sawOpen_);

    const BattleLoadResult again_ = LoadSyntheticBattlefield();
    CHECK(again_.m_Ok);
    CHECK(again_.m_State.GetRulesHash() == state_.GetRulesHash());
    CHECK(again_.m_State.GetScenarioHash() == state_.GetScenarioHash());
}
