#include "Test.h"

#include <cmath>
#include <string>
#include <vector>

#include <Emerald/Math/Math.h>

#include "Sim/Arena.h"
#include "Sim/Dungeon.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Movement.h"

using namespace Graveweight;

namespace {

void CheckFloorInvariants(const DungeonFloor& floor, u64 seed)
{
    const std::string prefix_ = "seed " + std::to_string(seed) + ": ";
    const i32 rooms_ = static_cast<i32>(floor.GetRooms().size());
    if (rooms_ < kDefaultMinRooms || rooms_ > kDefaultMaxRooms)
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "room count");
    if (floor.CountRoomsOfType(RoomType::Start) != 1)
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "start count");
    if (floor.CountRoomsOfType(RoomType::Boss) != 1)
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "boss count");
    if (floor.CountRoomsOfType(RoomType::Loot) < 1)
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "loot count");
    if (floor.RoomsOverlap())
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "overlapping rooms");
    if (!floor.AllRoomsReachable())
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "unreachable rooms or blocked doorways");
    if (!floor.HasWalkablePath(floor.GetStartSpawn(), floor.GetBossSpawn()))
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "no walkable start-to-boss path");
    if (!floor.HasVariedShapes())
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "missing varied room sizes/shapes");
    if (!floor.HasBranch())
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "missing branch");
    if (!floor.HasLoop())
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "missing loop");
    if (floor.GraphDistance(floor.GetStartRoom(), floor.GetBossRoom()) < 1)
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "boss graph distance");

    i32 farthest_ = 0;
    for (const DungeonRoom& room_ : floor.GetRooms())
        farthest_ = std::max(farthest_, floor.GraphDistance(floor.GetStartRoom(), room_.Id));
    if (floor.GraphDistance(floor.GetStartRoom(), floor.GetBossRoom()) != farthest_)
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "boss is not farthest");

    for (const DungeonDoorway& doorway_ : floor.GetDoorways()) {
        if (!floor.IsWalkableTile(doorway_.TileX, doorway_.TileY))
            ::Test::Fail(__FILE__, __LINE__, prefix_ + "blocked doorway");
        if (!floor.AreRoomsAdjacent(doorway_.RoomA, doorway_.RoomB))
            ::Test::Fail(__FILE__, __LINE__, prefix_ + "doorway rooms not adjacent");
    }

    if (!floor.CircleFits(floor.GetStartSpawn(), kPlayerRadius))
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "start spawn does not fit player");
}

bool WalkToward(Arena& arena, Emerald::Vec2 target, int maxSteps)
{
    for (int i_ = 0; i_ < maxSteps; ++i_) {
        const Emerald::Vec2 pos_ = arena.GetPlayer().m_Body.Position;
        const Emerald::Vec2 delta_ = target - pos_;
        if (Emerald::Length(delta_) <= 10.0f)
            return true;
        PlayerCommand command_{};
        command_.Move = Emerald::Normalize(delta_);
        command_.HasAim = true;
        command_.Aim = command_.Move;
        arena.Step(kFixedStep, command_);
        if (!arena.IsWalkable(arena.GetPlayer().m_Body.Position) &&
            !arena.GetDungeon().CircleFits(arena.GetPlayer().m_Body.Position, 4.0f))
            return false;
    }
    return Emerald::Distance(arena.GetPlayer().m_Body.Position, target) <= 16.0f;
}

bool FollowPath(Arena& arena, const std::vector<Emerald::Vec2>& path)
{
    for (usize i_ = 0; i_ < path.size(); i_ += 2) {
        if (!WalkToward(arena, path[i_], 240))
            return false;
    }
    if (!path.empty())
        return WalkToward(arena, path.back(), 240);
    return false;
}

} // namespace

TEST(DWP1003_SameSeedProducesIdenticalFloor)
{
    const DungeonFloor a_ = DungeonFloor::Generate(42);
    const DungeonFloor b_ = DungeonFloor::Generate(42);
    CHECK(a_.LayoutHash() == b_.LayoutHash());
    CHECK(a_.GetRooms().size() == b_.GetRooms().size());
    CHECK(a_.GetWidth() == b_.GetWidth());
    CHECK(a_.GetHeight() == b_.GetHeight());
    CHECK_NEAR(a_.GetStartSpawn().x, b_.GetStartSpawn().x);
    CHECK_NEAR(a_.GetStartSpawn().y, b_.GetStartSpawn().y);
    CHECK_NEAR(a_.GetBossSpawn().x, b_.GetBossSpawn().x);
    CHECK_NEAR(a_.GetBossSpawn().y, b_.GetBossSpawn().y);
    for (usize i_ = 0; i_ < a_.GetRooms().size(); ++i_) {
        CHECK(a_.GetRooms()[i_].Type == b_.GetRooms()[i_].Type);
        CHECK(a_.GetRooms()[i_].Shape == b_.GetRooms()[i_].Shape);
        CHECK(a_.GetRooms()[i_].MinX == b_.GetRooms()[i_].MinX);
        CHECK(a_.GetRooms()[i_].MaxY == b_.GetRooms()[i_].MaxY);
    }
    CHECK(a_.GetEdges().size() == b_.GetEdges().size());
    for (i32 y_ = 0; y_ < a_.GetHeight(); ++y_) {
        for (i32 x_ = 0; x_ < a_.GetWidth(); ++x_)
            CHECK(a_.TileAt(x_, y_) == b_.TileAt(x_, y_));
    }
}

TEST(DWP1003_DifferentSeedsUsuallyDiffer)
{
    const u64 hashA_ = DungeonFloor::Generate(7).LayoutHash();
    const u64 hashB_ = DungeonFloor::Generate(99).LayoutHash();
    CHECK(hashA_ != hashB_);
}

TEST(DWP1003_ThousandSeedSweepStructuralAndWalkableConnectivity)
{
    constexpr u64 kSeedCount = 1000;
    for (u64 seed_ = 1; seed_ <= kSeedCount; ++seed_) {
        const DungeonFloor floor_ = DungeonFloor::Generate(seed_);
        CheckFloorInvariants(floor_, seed_);
        CHECK(floor_.GetSeed() == seed_);
        CHECK(floor_.FindRoomAt(floor_.GetStartSpawn()) == floor_.GetStartRoom());
        CHECK(floor_.FindRoomAt(floor_.GetBossSpawn()) == floor_.GetBossRoom());
        CHECK(floor_.IsWalkable(floor_.GetStartSpawn()));
        CHECK(floor_.IsWalkable(floor_.GetBossSpawn()));
    }
}

TEST(DWP1003_SpatialQueriesExposeRoomsAndDoorways)
{
    const DungeonFloor floor_ = DungeonFloor::Generate(1234);
    CHECK(floor_.FindRoomAt(floor_.GetStartSpawn()) == floor_.GetStartRoom());
    const DungeonRoom& start_ = floor_.GetRooms()[static_cast<usize>(floor_.GetStartRoom())];
    CHECK(!start_.Neighbors.empty());
    const i32 neighbor_ = start_.Neighbors.front();
    CHECK(floor_.AreRoomsAdjacent(floor_.GetStartRoom(), neighbor_));
    const DungeonDoorway* doorway_ = floor_.FindDoorway(floor_.GetStartRoom(), neighbor_);
    CHECK(doorway_ != nullptr);
    if (doorway_ != nullptr) {
        CHECK(floor_.IsWalkable(doorway_->Position));
        CHECK(floor_.HasWalkablePath(floor_.GetStartSpawn(), doorway_->Position));
    }
    CHECK(floor_.FindRoomAt({-8.0f, -8.0f}) == -1);
}

TEST(DWP1003_WallCollisionSlidingAndNoTunneling)
{
    Arena arena_;
    arena_.LoadDungeon(77);
    const DungeonFloor& floor_ = arena_.GetDungeon();
    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());

    Emerald::Vec2 wallPos_ = floor_.GetStartSpawn();
    bool foundWall_ = false;
    for (i32 y_ = 0; y_ < floor_.GetHeight() && !foundWall_; ++y_) {
        for (i32 x_ = 0; x_ < floor_.GetWidth(); ++x_) {
            if (floor_.TileAt(x_, y_) != TileKind::Wall)
                continue;
            if (!floor_.IsWalkableTile(x_ - 1, y_))
                continue;
            wallPos_ = floor_.TileCenter(x_ - 1, y_);
            foundWall_ = true;
            break;
        }
    }
    CHECK(foundWall_);
    arena_.DebugSetPlayerPosition(wallPos_);
    const f32 startX_ = arena_.GetPlayer().m_Body.Position.x;
    const f32 startY_ = arena_.GetPlayer().m_Body.Position.y;

    PlayerCommand intoWall_{};
    intoWall_.Move = {1.0f, 0.35f};
    for (int i_ = 0; i_ < 90; ++i_)
        arena_.Step(kFixedStep, intoWall_);

    CHECK(floor_.CircleFits(arena_.GetPlayer().m_Body.Position, kPlayerRadius - 0.5f) ||
          floor_.IsWalkable(arena_.GetPlayer().m_Body.Position));
    CHECK(arena_.GetPlayer().m_Body.Position.x < startX_ + floor_.GetTileSize());
    CHECK(std::fabs(arena_.GetPlayer().m_Body.Position.y - startY_) > 4.0f);

    PlayerCommand dodge_{};
    dodge_.Move = {1.0f, 0.0f};
    dodge_.HasAim = true;
    dodge_.Aim = {1.0f, 0.0f};
    dodge_.Dodge = true;
    arena_.Step(kFixedStep, dodge_);
    for (int i_ = 0; i_ < 40; ++i_) {
        PlayerCommand idle_{};
        arena_.Step(kFixedStep, idle_);
    }
    CHECK(floor_.IsWalkable(arena_.GetPlayer().m_Body.Position));
}

TEST(DWP1003_StartToBossTraversalThroughCorridorsAndDoorways)
{
    Arena arena_;
    arena_.LoadDungeon(2026);
    CHECK(arena_.GetEnemies().empty());
    CHECK(arena_.GetGroundItems().empty());
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const std::vector<Emerald::Vec2> path_ =
        floor_.FindPath(floor_.GetStartSpawn(), floor_.GetBossSpawn());
    CHECK(!path_.empty());
    CHECK(FollowPath(arena_, path_));
    CHECK(arena_.FindRoomAt(arena_.GetPlayer().m_Body.Position) == floor_.GetBossRoom() ||
          Emerald::Distance(arena_.GetPlayer().m_Body.Position, floor_.GetBossSpawn()) < 48.0f);
}

TEST(DWP1003_DroppedBackpackPersistsAcrossMultiRoomTraversal)
{
    Arena arena_;
    arena_.LoadDungeon(31415);
    arena_.DebugGivePlayerItem(ItemId::GoldIdol);
    const Emerald::Vec2 dropAt_ = arena_.GetPlayer().m_Body.Position;
    PlayerCommand drop_{};
    drop_.DesperateEscape = true;
    arena_.Step(kFixedStep, drop_);
    CHECK(!arena_.GetInventory().HasBackpack());
    CHECK(!arena_.GetGroundPacks().empty());
    const Emerald::Vec2 packPos_ = arena_.GetGroundPacks().front().Position;
    const std::vector<ItemInstance> contents_ = arena_.GetGroundPacks().front().Pack.Contents;
    CHECK(!contents_.empty());

    const DungeonFloor& floor_ = arena_.GetDungeon();
    const DungeonRoom& start_ = floor_.GetRooms()[static_cast<usize>(floor_.GetStartRoom())];
    CHECK(!start_.Neighbors.empty());
    const Emerald::Vec2 other_ =
        floor_.GetRooms()[static_cast<usize>(start_.Neighbors.front())].Spawn;
    const std::vector<Emerald::Vec2> outbound_ = floor_.FindPath(dropAt_, other_);
    CHECK(FollowPath(arena_, outbound_));
    CHECK(arena_.FindRoomAt(arena_.GetPlayer().m_Body.Position) != floor_.GetStartRoom() ||
          Emerald::Distance(arena_.GetPlayer().m_Body.Position, other_) < 40.0f);

    const std::vector<Emerald::Vec2> inbound_ =
        floor_.FindPath(arena_.GetPlayer().m_Body.Position, dropAt_);
    CHECK(FollowPath(arena_, inbound_));
    CHECK(!arena_.GetGroundPacks().empty());
    CHECK(arena_.GetGroundPacks().front().Alive);
    CHECK_NEAR(arena_.GetGroundPacks().front().Position.x, packPos_.x);
    CHECK_NEAR(arena_.GetGroundPacks().front().Position.y, packPos_.y);
    CHECK(arena_.GetGroundPacks().front().Pack.Contents.size() == contents_.size());
    for (usize i_ = 0; i_ < contents_.size(); ++i_)
        CHECK(arena_.GetGroundPacks().front().Pack.Contents[i_] == contents_[i_]);
}

TEST(DWP1003_Phase13SpawnsNoEncountersOrTreasure)
{
    Arena arena_;
    arena_.LoadDungeon(8);
    CHECK(arena_.IsDungeonMode());
    CHECK(arena_.GetEnemies().empty());
    CHECK(arena_.GetGroundItems().empty());
    CHECK(arena_.GetGroundPacks().empty());
    CHECK(arena_.FindRoomAt(arena_.GetPlayer().m_Body.Position) == arena_.GetDungeon().GetStartRoom());
}
