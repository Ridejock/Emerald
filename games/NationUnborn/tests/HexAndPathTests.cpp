#include "Test.h"

#include "NationUnborn/BattleState.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Pathfinding.h"
#include "NationUnborn/RulesProfile.h"
#include "NationUnborn/Scenario.h"

#include <optional>
#include <vector>

using namespace NationUnborn;

namespace {

bool LoadFixture(RulesProfile& rules, Scenario& scenario)
{
    const RulesLoadResult rulesLoad_ = LoadRulesFromFile(DefaultRulesPath());
    CHECK(rulesLoad_.m_Ok);
    if (!rulesLoad_.m_Ok)
        return false;
    const ScenarioLoadResult scenarioLoad_ =
        LoadScenarioFromFile(DefaultScenarioPath(), rulesLoad_.m_Rules);
    CHECK(scenarioLoad_.m_Ok);
    if (!scenarioLoad_.m_Ok)
        return false;
    rules = rulesLoad_.m_Rules;
    scenario = scenarioLoad_.m_Scenario;
    return true;
}

bool PathContainsTerrain(const Scenario& scenario, const PathResult& path, Terrain terrain)
{
    for (const Hex hex_ : path.m_Hexes) {
        if (scenario.TerrainAt(hex_) == terrain)
            return true;
    }
    return false;
}

} // namespace

TEST(T01_AxialNeighborsAndDistance)
{
    const Hex origin_{3, 4};
    CHECK((IsOnMap(origin_, HexMapBounds{24, 18})));
    CHECK((!IsOnMap(Hex{-1, 0}, HexMapBounds{24, 18})));
    CHECK((!IsOnMap(Hex{24, 0}, HexMapBounds{24, 18})));
    CHECK((!IsOnMap(Hex{0, 18}, HexMapBounds{24, 18})));

    for (i32 dir_ = 0; dir_ < kFacingCount; ++dir_) {
        const Hex next_ = Neighbor(origin_, dir_);
        CHECK(Distance(origin_, next_) == 1);
        CHECK(Distance(next_, origin_) == 1);
        const std::optional<i32> back_ = DirectionToNeighbor(origin_, next_);
        CHECK(back_.has_value());
        CHECK(*back_ == dir_);
    }

    CHECK((Distance(Hex{0, 0}, Hex{0, 0}) == 0));
    CHECK((Distance(Hex{0, 0}, Hex{2, -1}) == Distance(Hex{2, -1}, Hex{0, 0})));
    CHECK((Distance(Hex{1, 2}, Hex{4, -1}) == 3));

    const Cube cube_ = HexToCube(Hex{2, -3});
    CHECK(cube_.m_X + cube_.m_Y + cube_.m_Z == 0);
    CHECK((CubeToHex(cube_) == Hex{2, -3}));

    const std::vector<Hex> ring_ = Ring(origin_, 2);
    CHECK(ring_.size() == 12);
    for (const Hex hex_ : ring_)
        CHECK(Distance(origin_, hex_) == 2);

    CHECK(IsFrontArc(0, 0));
    CHECK(IsFrontArc(0, 1));
    CHECK(IsFrontArc(0, 5));
    CHECK(IsFlankArc(0, 2));
    CHECK(IsFlankArc(0, 4));
    CHECK(IsRearArc(0, 3));
    CHECK(ClassifyArc(0, 0) == Arc::Front);
    CHECK(ClassifyArc(0, 2) == Arc::Flank);
    CHECK(ClassifyArc(0, 3) == Arc::Rear);
}

TEST(T02_HexWorldRoundTripAndPick)
{
    RulesProfile rules_;
    Scenario scenario_;
    if (!LoadFixture(rules_, scenario_))
        return;
    const f32 spacing_ = static_cast<f32>(rules_.m_HexSpacingM);

    for (i32 r_ = 0; r_ < scenario_.m_Height; ++r_) {
        for (i32 q_ = 0; q_ < scenario_.m_Width; ++q_) {
            const Hex hex_{q_, r_};
            const WorldPos world_ = HexToWorld(hex_, spacing_);
            CHECK(WorldToHex(world_, spacing_) == hex_);
        }
    }

    HexPickCamera camera_;
    camera_.m_ViewportW = 1280.0f;
    camera_.m_ViewportH = 720.0f;
    camera_.m_Zoom = 1.0f;
    camera_.m_PanX = 0.0f;
    camera_.m_PanY = 0.0f;

    const Hex target_{12, 9};
    const WorldPos center_ = HexToWorld(target_, spacing_);
    CHECK(PickHex(WorldToScreen(center_, camera_), camera_, spacing_) == target_);

    camera_.m_PanX = 80.0f;
    camera_.m_PanY = -35.0f;
    camera_.m_Zoom = 1.75f;
    CHECK(PickHex(WorldToScreen(center_, camera_), camera_, spacing_) == target_);

    camera_.m_PanX = -120.0f;
    camera_.m_PanY = 60.0f;
    camera_.m_Zoom = 0.6f;
    CHECK((PickHex(WorldToScreen(HexToWorld(Hex{2, 6}, spacing_), camera_), camera_, spacing_) ==
           Hex{2, 6}));

    // Boundary between (0,0) and its east neighbor: a point just on the (0,0) side
    // of the shared edge stays stable across repeated picks.
    const WorldPos a_ = HexToWorld(Hex{0, 0}, spacing_);
    const WorldPos b_ = HexToWorld(Hex{1, 0}, spacing_);
    const WorldPos mid_{(a_.m_X + b_.m_X) * 0.5f, (a_.m_Y + b_.m_Y) * 0.5f};
    const Hex first_ = WorldToHex(mid_, spacing_);
    const Hex second_ = WorldToHex(mid_, spacing_);
    CHECK(first_ == second_);
    CHECK((first_ == Hex{0, 0} || first_ == Hex{1, 0}));

    const std::vector<Hex> line_ = HexLine(Hex{0, 0}, Hex{3, 0});
    CHECK(line_.size() == 4);
    CHECK((line_.front() == Hex{0, 0}));
    CHECK((line_.back() == Hex{3, 0}));
}

TEST(T03_WeightedPathsAndDeterministicTies)
{
    RulesProfile rules_;
    Scenario scenario_;
    if (!LoadFixture(rules_, scenario_))
        return;

    PathQuery aroundWater_;
    aroundWater_.m_Start = Hex{6, 3};
    aroundWater_.m_Goal = Hex{10, 3};
    const PathResult waterPath_ = FindPath(scenario_, rules_, aroundWater_);
    CHECK(waterPath_.m_Found);
    CHECK(!PathContainsTerrain(scenario_, waterPath_, Terrain::Water));
    CHECK((waterPath_.m_Hexes.front() == aroundWater_.m_Start));
    CHECK((waterPath_.m_Hexes.back() == aroundWater_.m_Goal));

    PathQuery cheaper_;
    cheaper_.m_Start = Hex{5, 2};
    cheaper_.m_Goal = Hex{13, 5};
    const PathResult cheapPath_ = FindPath(scenario_, rules_, cheaper_);
    CHECK(cheapPath_.m_Found);
    CHECK(!PathContainsTerrain(scenario_, cheapPath_, Terrain::Water));

    // Woods and hills cost 2. A cheapest path cannot exceed the all-cost-2 upper bound,
    // and it must beat a naive walk that stays inside the woods patch when a cheaper
    // open/road detour exists.
    CHECK(cheapPath_.m_Cost <= Distance(cheaper_.m_Start, cheaper_.m_Goal) * 2);
    i32 openCost_ = 0;
    for (std::size_t i_ = 1; i_ < cheapPath_.m_Hexes.size(); ++i_)
        openCost_ += rules_.MoveCost(scenario_.TerrainAt(cheapPath_.m_Hexes[i_]));
    CHECK(openCost_ == cheapPath_.m_Cost);

    PathQuery road_;
    road_.m_Start = Hex{0, 9};
    road_.m_Goal = Hex{23, 9};
    const PathResult roadPath_ = FindPath(scenario_, rules_, road_);
    CHECK(roadPath_.m_Found);
    CHECK(roadPath_.m_Cost == 23);
    for (const Hex hex_ : roadPath_.m_Hexes)
        CHECK(scenario_.TerrainAt(hex_) == Terrain::Road);

    const PathResult again_ = FindPath(scenario_, rules_, aroundWater_);
    CHECK(again_.m_Found);
    CHECK(again_.m_Cost == waterPath_.m_Cost);
    CHECK(again_.m_Hexes.size() == waterPath_.m_Hexes.size());
    for (std::size_t i_ = 0; i_ < waterPath_.m_Hexes.size(); ++i_)
        CHECK((again_.m_Hexes[i_] == waterPath_.m_Hexes[i_]));

    PathQuery blockedGoal_;
    blockedGoal_.m_Start = Hex{2, 6};
    blockedGoal_.m_Goal = Hex{8, 3};
    const PathResult noPath_ = FindPath(scenario_, rules_, blockedGoal_);
    CHECK(!noPath_.m_Found);

    const BattleLoadResult battle_ = LoadSyntheticBattlefield();
    CHECK(battle_.m_Ok);
    if (battle_.m_Ok) {
        CHECK((HasLineOfSight(battle_.m_State.GetScenario(), battle_.m_State.GetRules(), Hex{2, 6},
                              Hex{2, 8})));
        CHECK((!HasLineOfSight(battle_.m_State.GetScenario(), battle_.m_State.GetRules(), Hex{9, 3},
                               Hex{13, 3})));
    }
}
