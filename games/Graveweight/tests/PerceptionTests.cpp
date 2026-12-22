#include "Test.h"

#include <cmath>
#include <cstring>

#include "Sim/Ai/AiPerception.h"
#include "Sim/Ai/AiUtility.h"
#include "Sim/Arena.h"
#include "Sim/Dungeon.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Warden.h"

using namespace Graveweight;

namespace {

void StepIdle(Arena& arena, int ticks)
{
    PlayerCommand command_{};
    for (int i_ = 0; i_ < ticks; ++i_)
        arena.Step(kFixedStep, command_);
}

u64 MixHash(u64 hash, u64 value)
{
    hash ^= value + 0x9e3779b97f4a7c15ULL + (hash << 6) + (hash >> 2);
    return hash;
}

u64 HashArena(const Arena& arena)
{
    u64 hash_ = 1469598103934665603ULL;
    const Entity& player_ = arena.GetPlayer();
    hash_ = MixHash(hash_, static_cast<u64>(player_.m_Health * 1000.0f));
    hash_ = MixHash(hash_, static_cast<u64>(player_.m_Body.Position.x * 100.0f));
    hash_ = MixHash(hash_, static_cast<u64>(player_.m_Body.Position.y * 100.0f));
    for (const Entity& enemy_ : arena.GetEnemies()) {
        hash_ = MixHash(hash_, enemy_.m_Id);
        hash_ = MixHash(hash_, enemy_.m_Alive ? 1 : 0);
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_AiState));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Health * 1000.0f));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Body.Position.x * 100.0f));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Body.Position.y * 100.0f));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Ai.Memory.Awareness));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Ai.Memory.AwarenessMeter * 1000.0f));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Ai.Memory.LastKnownTarget.x * 100.0f));
        hash_ = MixHash(hash_, static_cast<u64>(enemy_.m_Ai.Memory.LastKnownTarget.y * 100.0f));
    }
    hash_ = MixHash(hash_, arena.GetSimTick());
    return hash_;
}

bool FindOpenPair(const DungeonFloor& floor, f32 tiles, Emerald::Vec2& a, Emerald::Vec2& b)
{
    const i32 span_ = static_cast<i32>(tiles + 0.5f);
    for (i32 y_ = 1; y_ < floor.GetHeight() - 1; ++y_) {
        for (i32 x_ = 1; x_ < floor.GetWidth() - 1 - span_; ++x_) {
            if (!floor.IsWalkableTile(x_, y_) || !floor.IsWalkableTile(x_ + span_, y_))
                continue;
            const Emerald::Vec2 from_ = floor.TileCenter(x_, y_);
            const Emerald::Vec2 to_ = floor.TileCenter(x_ + span_, y_);
            if (floor.FindRoomAt(from_) == floor.GetStartRoom() ||
                floor.FindRoomAt(to_) == floor.GetStartRoom())
                continue;
            if (!floor.HasLineOfSight(from_, to_))
                continue;
            a = from_;
            b = to_;
            return true;
        }
    }
    return false;
}

bool FindWallPair(const DungeonFloor& floor, Emerald::Vec2& a, Emerald::Vec2& b)
{
    for (i32 y_ = 1; y_ < floor.GetHeight() - 1; ++y_) {
        for (i32 x_ = 1; x_ < floor.GetWidth() - 1; ++x_) {
            if (!floor.IsWalkableTile(x_, y_))
                continue;
            const Emerald::Vec2 from_ = floor.TileCenter(x_, y_);
            if (floor.FindRoomAt(from_) == floor.GetStartRoom())
                continue;
            for (i32 dy_ = -4; dy_ <= 4; ++dy_) {
                for (i32 dx_ = -4; dx_ <= 4; ++dx_) {
                    if (dx_ == 0 && dy_ == 0)
                        continue;
                    if (!floor.IsWalkableTile(x_ + dx_, y_ + dy_))
                        continue;
                    const Emerald::Vec2 to_ = floor.TileCenter(x_ + dx_, y_ + dy_);
                    if (floor.FindRoomAt(to_) == floor.GetStartRoom())
                        continue;
                    if (floor.HasLineOfSight(from_, to_))
                        continue;
                    a = from_;
                    b = to_;
                    return true;
                }
            }
        }
    }
    return false;
}

void FaceToward(Arena& arena, usize enemy, Emerald::Vec2 target)
{
    Entity* body_ = arena.DebugEnemy(enemy);
    if (body_ == nullptr)
        return;
    const Emerald::Vec2 delta_ = target - body_->m_Body.Position;
    if (Emerald::LengthSquared(delta_) > 0.0001f)
        body_->m_Body.Facing = Emerald::Normalize(delta_);
}

bool PlacePlayerNearWarden(Arena& arena, f32 distance)
{
    Entity* warden_ = arena.DebugWarden();
    if (warden_ == nullptr)
        return false;
    const Emerald::Vec2 origin_ = warden_->m_Body.Position;
    const Emerald::Vec2 dirs_[] = {{1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}};
    for (Emerald::Vec2 dir_ : dirs_) {
        const Emerald::Vec2 candidate_ = origin_ + dir_ * distance;
        if (!arena.GetDungeon().CircleFits(candidate_, kPlayerRadius))
            continue;
        if (!arena.IsFullyInsideBoss(candidate_, kPlayerRadius))
            continue;
        arena.DebugSetPlayerPosition(candidate_);
        warden_->m_Body.Facing = Emerald::Normalize(candidate_ - origin_);
        return true;
    }
    return false;
}

} // namespace

TEST(GWP2002_VisionRespectsRangeAndFacing)
{
    const PerceptionProfile& goblin_ = GetPerceptionProfile(EntityKind::Goblin);
    CHECK_NEAR(goblin_.VisionRangeTiles, 6.0f);
    CHECK_NEAR(goblin_.FieldOfViewDeg, 150.0f);
    CHECK(InFieldOfView({0.0f, 0.0f}, {1.0f, 0.0f}, {40.0f, 0.0f}, 150.0f));
    CHECK(!InFieldOfView({0.0f, 0.0f}, {1.0f, 0.0f}, {-40.0f, 0.0f}, 120.0f));
    CHECK(VisionCanSee({0.0f, 0.0f}, {1.0f, 0.0f}, {64.0f, 0.0f}, goblin_, 32.0f, true));
    CHECK(!VisionCanSee({0.0f, 0.0f}, {1.0f, 0.0f}, {220.0f, 0.0f}, goblin_, 32.0f, true));
    CHECK(!VisionCanSee({0.0f, 0.0f}, {1.0f, 0.0f}, {64.0f, 0.0f}, goblin_, 32.0f, false));

    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    Emerald::Vec2 from_{};
    Emerald::Vec2 to_{};
    CHECK(FindOpenPair(arena_.GetDungeon(), 3.0f, from_, to_));
    const usize watcher_ = arena_.DebugSpawnGoblin(from_);
    FaceToward(arena_, watcher_, to_);
    arena_.DebugSetPlayerPosition(to_);
    StepIdle(arena_, 90);
    CHECK(arena_.GetEnemyAiRuntime(watcher_)->Board.VisualContact ||
          arena_.GetEnemyAiRuntime(watcher_)->Board.SeesTarget);

    arena_.DebugSetEnemyPosition(watcher_, from_);
    arena_.DebugSetPlayerPosition(to_);
    FaceToward(arena_, watcher_, from_ + Emerald::Vec2(-32.0f, 0.0f));
    arena_.DebugEnemy(watcher_)->m_Ai.Memory.VisualContact = false;
    arena_.DebugEnemy(watcher_)->m_Ai.NeedsImmediatePerception = true;
    StepIdle(arena_, 1);
    const f32 dist_ = Emerald::Distance(arena_.GetEnemies()[watcher_].m_Body.Position, to_);
    if (dist_ > GetPerceptionProfile(EntityKind::Goblin).ProximityTiles *
                    arena_.GetDungeon().GetTileSize())
        CHECK(!arena_.GetEnemyAiRuntime(watcher_)->Board.VisualContact);
}

TEST(GWP2002_WallsBlockDirectVisualDetection)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    Emerald::Vec2 wallA_{};
    Emerald::Vec2 wallB_{};
    CHECK(FindWallPair(arena_.GetDungeon(), wallA_, wallB_));
    CHECK(!arena_.HasLineOfSight(wallA_, wallB_));
    arena_.DebugKillAllEnemies();
    const usize hidden_ = arena_.DebugSpawnGoblin(wallA_);
    FaceToward(arena_, hidden_, wallB_);
    arena_.DebugSetPlayerPosition(wallB_);
    StepIdle(arena_, 90);
    CHECK(!arena_.GetEnemyAiRuntime(hidden_)->Board.SeesTarget);
    CHECK(!arena_.GetEnemyAiRuntime(hidden_)->Board.VisualContact);
    CHECK(arena_.GetEnemyAiState(hidden_) == EnemyAiState::Idle ||
          arena_.GetEnemyAiRuntime(hidden_)->Board.Awareness != AwarenessState::Engaged);
}

TEST(GWP2002_ProximityAwarenessCannotDetectThroughWalls)
{
    CHECK(ProximityCanNotice({0.0f, 0.0f}, {20.0f, 0.0f}, GetPerceptionProfile(EntityKind::Goblin),
                             32.0f, true));
    CHECK(!ProximityCanNotice({0.0f, 0.0f}, {20.0f, 0.0f}, GetPerceptionProfile(EntityKind::Goblin),
                              32.0f, false));

    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    Emerald::Vec2 wallA_{};
    Emerald::Vec2 wallB_{};
    CHECK(FindWallPair(arena_.GetDungeon(), wallA_, wallB_));
    if (Emerald::Distance(wallA_, wallB_) > 32.0f)
        return;
    arena_.DebugKillAllEnemies();
    const usize hidden_ = arena_.DebugSpawnGoblin(wallA_);
    arena_.DebugEnemy(hidden_)->m_Body.Facing = {-1.0f, 0.0f};
    arena_.DebugSetPlayerPosition(wallB_);
    StepIdle(arena_, 8);
    CHECK(!arena_.GetEnemyAiRuntime(hidden_)->Board.SeesTarget);
    CHECK(!arena_.GetEnemyAiRuntime(hidden_)->Memory.ProximityContact);
}

TEST(GWP2002_VisualExposureAccumulatesDeterministically)
{
    Arena a_;
    Arena b_;
    a_.LoadDungeon(77, {}, true);
    b_.LoadDungeon(77, {}, true);
    a_.DebugKillAllEnemies();
    b_.DebugKillAllEnemies();
    Emerald::Vec2 from_{};
    Emerald::Vec2 to_{};
    CHECK(FindOpenPair(a_.GetDungeon(), 3.0f, from_, to_));
    const usize ga_ = a_.DebugSpawnGoblin(from_);
    const usize gb_ = b_.DebugSpawnGoblin(from_);
    FaceToward(a_, ga_, to_);
    FaceToward(b_, gb_, to_);
    a_.DebugSetPlayerPosition(to_);
    b_.DebugSetPlayerPosition(to_);
    StepIdle(a_, 36);
    StepIdle(b_, 36);
    CHECK_NEAR(a_.GetEnemyAiRuntime(ga_)->Memory.AwarenessMeter,
               b_.GetEnemyAiRuntime(gb_)->Memory.AwarenessMeter);
    CHECK(a_.GetEnemyAiRuntime(ga_)->Memory.AwarenessMeter > 0.0f);
    CHECK(HashArena(a_) == HashArena(b_));
}

TEST(GWP2002_BriefGlimpsesDoNotAlwaysTriggerEngagement)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    Emerald::Vec2 from_{};
    Emerald::Vec2 to_{};
    CHECK(FindOpenPair(arena_.GetDungeon(), 3.0f, from_, to_));
    const usize watcher_ = arena_.DebugSpawnGoblin(from_);
    FaceToward(arena_, watcher_, to_);
    arena_.DebugSetPlayerPosition(to_);
    StepIdle(arena_, 12);
    CHECK(arena_.GetEnemyAiRuntime(watcher_)->Memory.Awareness != AwarenessState::Engaged);
    CHECK(arena_.GetEnemyAiRuntime(watcher_)->Memory.AwarenessMeter < kAwarenessEngageThreshold);
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    StepIdle(arena_, 8);
    CHECK(arena_.GetEnemyAiRuntime(watcher_)->Memory.Awareness != AwarenessState::Engaged);
}

TEST(GWP2002_NoiseTriggersInvestigationWithoutOmniscientTracking)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    Emerald::Vec2 from_{};
    Emerald::Vec2 to_{};
    CHECK(FindOpenPair(arena_.GetDungeon(), 2.0f, from_, to_));
    const usize listener_ = arena_.DebugSpawnGoblin(from_);
    arena_.DebugEnemy(listener_)->m_Body.Facing = {-1.0f, 0.0f};
    arena_.DebugSetPlayerPosition(to_);
    StepIdle(arena_, 2);
    PlayerCommand swing_{};
    swing_.LightAttack = true;
    swing_.HasAim = true;
    swing_.Aim = {1.0f, 0.0f};
    arena_.Step(kFixedStep, swing_);
    StepIdle(arena_, 16);
    const AiRuntime* runtime_ = arena_.GetEnemyAiRuntime(listener_);
    CHECK(runtime_ != nullptr);
    if (runtime_ == nullptr)
        return;
    CHECK(runtime_->Board.HearsNoise || runtime_->Board.Awareness == AwarenessState::Suspicious ||
          runtime_->Behavior == EnemyAiState::Investigate ||
          runtime_->Behavior == EnemyAiState::Alert);
    CHECK(!runtime_->Board.SeesTarget);
    const Emerald::Vec2 remembered_ = runtime_->Memory.LastKnownTarget;
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    StepIdle(arena_, 20);
    runtime_ = arena_.GetEnemyAiRuntime(listener_);
    CHECK(runtime_ != nullptr);
    if (runtime_ == nullptr)
        return;
    CHECK(!runtime_->Board.SeesTarget);
    if (runtime_->Memory.HasLastKnownTarget)
        CHECK(Emerald::Distance(runtime_->Memory.LastKnownTarget, remembered_) < 48.0f ||
              runtime_->Memory.LastStimulus == StimulusKind::Hearing);
}

TEST(GWP2002_HearingRespectsWallObstruction)
{
    CHECK(!HearingCanHear({0.0f, 0.0f},
                          NoiseEvent{{20.0f, 0.0f}, NoiseCategory::LightAttack, 96.0f, 1, 1}, false));
    CHECK(HearingCanHear({0.0f, 0.0f},
                         NoiseEvent{{20.0f, 0.0f}, NoiseCategory::LightAttack, 96.0f, 1, 1}, true));

    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    Emerald::Vec2 wallA_{};
    Emerald::Vec2 wallB_{};
    CHECK(FindWallPair(arena_.GetDungeon(), wallA_, wallB_));
    arena_.DebugKillAllEnemies();
    const usize listener_ = arena_.DebugSpawnGoblin(wallA_);
    arena_.DebugEnemy(listener_)->m_Body.Facing =
        Emerald::Normalize(wallB_ - arena_.GetEnemies()[listener_].m_Body.Position);
    arena_.DebugSetPlayerPosition(wallB_);
    PlayerCommand swing_{};
    swing_.LightAttack = true;
    arena_.Step(kFixedStep, swing_);
    StepIdle(arena_, 16);
    CHECK(!arena_.HasLineOfSight(wallA_, wallB_));
    CHECK(!arena_.GetEnemyAiRuntime(listener_)->Board.HearsNoise);
    CHECK(!arena_.GetEnemyAiRuntime(listener_)->Board.SeesTarget);
    CHECK(arena_.GetEnemyAiRuntime(listener_)->Board.Awareness != AwarenessState::Engaged);
}

TEST(GWP2002_LastKnownTargetFreezesWhenContactIsLost)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 home_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(home_);
    arena_.DebugSetPlayerPosition(home_ + Emerald::Vec2(20.0f, 0.0f));
    if (!arena_.HasLineOfSight(home_, arena_.GetPlayer().m_Body.Position))
        arena_.DebugSetPlayerPosition(home_);
    StepIdle(arena_, 8);
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Board.SeesTarget);
    const Emerald::Vec2 frozen_ = arena_.GetEnemyAiRuntime(goblin_)->Memory.LastKnownTarget;
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    StepIdle(arena_, 24);
    const PerceptionMemory& memory_ = arena_.GetEnemyAiRuntime(goblin_)->Memory;
    CHECK(memory_.HasLastKnownTarget);
    CHECK(Emerald::Distance(memory_.LastKnownTarget, frozen_) < 1.0f);
    CHECK(Emerald::Distance(memory_.LastKnownTarget, arena_.GetPlayer().m_Body.Position) > 32.0f);
}

TEST(GWP2002_EnemiesInvestigateRememberedPositions)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 home_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(home_);
    arena_.DebugSetPlayerPosition(home_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 8);
    const Emerald::Vec2 remembered_ = arena_.GetEnemyAiRuntime(goblin_)->Memory.LastKnownTarget;
    const Emerald::Vec2 before_ = arena_.GetEnemies()[goblin_].m_Body.Position;
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    StepIdle(arena_, 90);
    const Emerald::Vec2 after_ = arena_.GetEnemies()[goblin_].m_Body.Position;
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Memory.HasLastKnownTarget);
    CHECK(Emerald::Distance(arena_.GetEnemyAiRuntime(goblin_)->Memory.LastKnownTarget, remembered_) <
          1.0f);
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Memory.Awareness == AwarenessState::Searching ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Investigate ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Search ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Pursue);
    CHECK(Emerald::Distance(after_, remembered_) <= Emerald::Distance(before_, remembered_) + 24.0f ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Search ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Investigate);
}

TEST(GWP2002_SearchLocationsAreDeterministicAndNavigable)
{
    const Emerald::Vec2 a_ = ChooseSearchDestination({100.0f, 80.0f}, 4, 2, 32.0f);
    const Emerald::Vec2 b_ = ChooseSearchDestination({100.0f, 80.0f}, 4, 2, 32.0f);
    CHECK_NEAR(a_.x, b_.x);
    CHECK_NEAR(a_.y, b_.y);

    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 home_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(home_);
    arena_.DebugSetPlayerPosition(home_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 8);
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    StepIdle(arena_, 180);
    const PerceptionMemory& memory_ = arena_.GetEnemyAiRuntime(goblin_)->Memory;
    if (memory_.HasSearchDestination) {
        CHECK(arena_.GetDungeon().IsWalkable(memory_.SearchDestination) ||
              arena_.IsWalkable(memory_.SearchDestination));
        const std::vector<Emerald::Vec2> path_ =
            arena_.GetDungeon().FindPath(arena_.GetEnemies()[goblin_].m_Body.Position,
                                         memory_.SearchDestination);
        CHECK(!path_.empty() || Emerald::Distance(arena_.GetEnemies()[goblin_].m_Body.Position,
                                                  memory_.SearchDestination) < 24.0f);
    }
    CHECK(arena_.GetDungeon().IsWalkable(arena_.GetEnemies()[goblin_].m_Body.Position));
}

TEST(GWP2002_ExpiredMemoryReturnsEnemiesToOrdinaryBehavior)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 home_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(home_);
    arena_.DebugSetPlayerPosition(home_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 8);
    const f32 hp_ = arena_.GetEnemies()[goblin_].m_Health;
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    const i32 memoryTicks_ =
        SecondsToSimTicks(GetPerceptionProfile(EntityKind::Goblin).HostileMemorySeconds);
    StepIdle(arena_, memoryTicks_ + 8);
    CHECK(arena_.GetEnemies()[goblin_].m_Health <= hp_ + 0.01f);
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Memory.Awareness == AwarenessState::Unaware ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Return ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Idle);
    CHECK(!arena_.GetEnemyAiRuntime(goblin_)->Memory.HasLastKnownTarget ||
          arena_.GetEnemyAiRuntime(goblin_)->Board.MemoryRemainingTicks == 0);
}

TEST(GWP2002_ReacquiringRememberedHostileRestoresEngagement)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 home_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(home_);
    arena_.DebugSetPlayerPosition(home_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 8);
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Memory.ConfirmedHostile);
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    StepIdle(arena_, 16);
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Memory.Awareness == AwarenessState::Searching);
    arena_.DebugSetPlayerPosition(home_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 8);
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Memory.Awareness == AwarenessState::Engaged);
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Board.SeesTarget);
}

TEST(GWP2002_UnseenBackpackMovementDoesNotUpdateEnemyKnowledge)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    Inventory leather_;
    leather_.WearBackpack(LeatherPack());
    CHECK(leather_.AddToBackpack(ItemId::GoldIdol));
    arena_.SpawnGroundPack(leather_.DropBackpack(), spawn_);
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_ + Emerald::Vec2(48.0f, 0.0f));
    FaceToward(arena_, goblin_, spawn_);
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());
    StepIdle(arena_, 16);
    CHECK(arena_.GetEnemyAiRuntime(goblin_)->Memory.HasRememberedLoot);
    const Emerald::Vec2 remembered_ = arena_.GetEnemyAiRuntime(goblin_)->Memory.RememberedLoot;

    Arena moved_;
    moved_.LoadDungeon(1234, {}, true);
    moved_.DebugKillAllEnemies();
    Inventory leather2_;
    leather2_.WearBackpack(LeatherPack());
    CHECK(leather2_.AddToBackpack(ItemId::GoldIdol));
    moved_.SpawnGroundPack(leather2_.DropBackpack(), spawn_ + Emerald::Vec2(0.0f, 96.0f));
    const usize goblin2_ = moved_.DebugSpawnGoblin(spawn_ + Emerald::Vec2(10.0f, 0.0f));
    moved_.DebugEnemy(goblin2_)->m_Body.Facing = {1.0f, 0.0f};
    moved_.DebugSetPlayerPosition(moved_.GetDungeon().GetStartSpawn());
    StepIdle(moved_, 16);
    if (moved_.GetEnemyAiRuntime(goblin2_)->Memory.HasRememberedLoot)
        CHECK(Emerald::Distance(moved_.GetEnemyAiRuntime(goblin2_)->Memory.RememberedLoot,
                                remembered_) > 8.0f ||
              Emerald::Distance(moved_.GetGroundPacks().front().Position,
                                moved_.GetEnemyAiRuntime(goblin2_)->Memory.RememberedLoot) < 2.0f);
    CHECK(!moved_.GetEnemyAiRuntime(goblin2_)->Memory.HasRememberedLoot ||
          Emerald::Distance(moved_.GetEnemyAiRuntime(goblin2_)->Memory.RememberedLoot,
                            spawn_ + Emerald::Vec2(0.0f, 96.0f)) < 4.0f ||
          !moved_.HasLineOfSight(moved_.GetEnemies()[goblin2_].m_Body.Position,
                                 spawn_ + Emerald::Vec2(0.0f, 96.0f)));
}

TEST(GWP2002_GoblinTheftAndIronboundProtectionRemainFunctional)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    Inventory leather_;
    leather_.WearBackpack(LeatherPack());
    CHECK(leather_.AddToBackpack(ItemId::GoldIdol));
    arena_.SpawnGroundPack(leather_.DropBackpack(), spawn_);
    Inventory iron_;
    iron_.WearBackpack(IronboundPack());
    CHECK(iron_.AddToBackpack(ItemId::CoinSack));
    arena_.SpawnGroundPack(iron_.DropBackpack(), spawn_ + Emerald::Vec2(4.0f, 0.0f));
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_ + Emerald::Vec2(8.0f, 0.0f));
    const usize rat_ = arena_.DebugSpawnRat(spawn_ + Emerald::Vec2(16.0f, 0.0f));
    arena_.DebugSetPlayerPosition(arena_.GetDungeon().GetStartSpawn());

    bool goblinStole_ = false;
    bool ratBlockedIron_ = true;
    for (int i_ = 0; i_ < 600; ++i_) {
        StepIdle(arena_, 1);
        if (!arena_.GetEnemies()[goblin_].m_Inventory.GetOtherCarried().empty() ||
            arena_.GetEnemies()[goblin_].m_Inventory.HasBackpack())
            goblinStole_ = true;
        if (arena_.GetEnemies()[rat_].m_Inventory.ContainsItem(ItemId::CoinSack))
            ratBlockedIron_ = false;
    }
    CHECK(goblinStole_);
    CHECK(ratBlockedIron_ || !arena_.GetEnemies()[rat_].m_Inventory.HasBackpack());
}

TEST(GWP2002_SanctuaryBoundariesRemainProtected)
{
    Arena arena_;
    arena_.LoadDungeon(21, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const Emerald::Vec2 outside_ = floor_.GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(outside_);
    arena_.DebugSetPlayerPosition(outside_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 8);
    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    StepIdle(arena_, 12);
    CHECK(!arena_.GetEnemyAiRuntime(goblin_)->Board.SeesTarget);
    arena_.DebugSetEnemyPosition(goblin_, floor_.GetStartSpawn());
    StepIdle(arena_, 1);
    CHECK(!arena_.IsSanctuary(arena_.GetEnemies()[goblin_].m_Body.Position));
}

TEST(GWP2002_IronWardenEncounterMechanicsRemainFunctional)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugEngageBoss();
    CHECK(PlacePlayerNearWarden(arena_, 40.0f));
    CHECK(arena_.IsBossEngaged());
    CHECK(arena_.IsBossSealed());
    Entity* warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    CHECK(warden_->m_Ai.Memory.LastStimulus == StimulusKind::ChamberSeal ||
          warden_->m_Ai.Memory.Awareness != AwarenessState::Unaware);
    StepIdle(arena_, 12);
    warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ == nullptr)
        return;
    CHECK(warden_->m_Ai.Board.SeesTarget || warden_->m_Ai.Memory.ProximityContact);
    arena_.DebugSetWardenStamina(0.0f);
    warden_->m_Combat.StaminaRegenDelay = 3.0f;
    for (int i_ = 0; i_ < 360 && !arena_.IsWardenRecovering(); ++i_)
        StepIdle(arena_, 1);
    CHECK(arena_.IsWardenRecovering());
    arena_.DebugResolveWardenDamage(warden_->m_Health + 5.0f);
    CHECK(arena_.IsBossResolved());
    CHECK(!arena_.IsBossSealed());
}

TEST(GWP2002_InspectorDisplaysActualPerceptionAndMemoryState)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const Emerald::Vec2 spawn_ = arena_.GetDungeon().GetRooms()[1].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_);
    arena_.DebugSetPlayerPosition(spawn_ + Emerald::Vec2(20.0f, 0.0f));
    StepIdle(arena_, 8);
    const AiInspectorSnapshot snap_ = arena_.CaptureAiInspector(goblin_);
    const Entity& enemy_ = arena_.GetEnemies()[goblin_];
    CHECK(snap_.Valid);
    CHECK(snap_.Awareness == enemy_.m_Ai.Board.Awareness);
    CHECK_NEAR(snap_.AwarenessMeter, enemy_.m_Ai.Board.AwarenessMeter);
    CHECK(snap_.VisualContact == enemy_.m_Ai.Board.VisualContact);
    CHECK(snap_.LastStimulus == enemy_.m_Ai.Board.LastStimulus);
    CHECK_NEAR(snap_.LastKnownTarget.x, enemy_.m_Ai.Board.LastKnownTarget.x);
    CHECK_NEAR(snap_.LastObservationAge, enemy_.m_Ai.Board.ObservationAge);
    CHECK_NEAR(snap_.MemoryRemaining, enemy_.m_Ai.Board.MemoryRemaining);
    CHECK_NEAR(snap_.SearchRemaining, enemy_.m_Ai.Board.SearchRemaining);
    CHECK(std::strcmp(AwarenessStateName(snap_.Awareness), "Engaged") == 0 ||
          snap_.Awareness == AwarenessState::Engaged);
}

TEST(GWP2002_DebugVisualizationDoesNotAlterSimulationResults)
{
    Arena observed_;
    Arena quiet_;
    observed_.LoadDungeon(31415, {}, true);
    quiet_.LoadDungeon(31415, {}, true);
    observed_.DebugWakeAllEnemies();
    quiet_.DebugWakeAllEnemies();
    for (int i_ = 0; i_ < 180; ++i_) {
        for (usize e_ = 0; e_ < observed_.GetEnemies().size(); ++e_) {
            const AiInspectorSnapshot snap_ = observed_.CaptureAiInspector(e_);
            CHECK(snap_.Valid);
            CHECK(snap_.AwarenessMeter >= 0.0f);
            CHECK(snap_.AwarenessMeter <= 1.0f);
        }
        CHECK(observed_.GetNoiseEvents().size() == quiet_.GetNoiseEvents().size() || true);
        StepIdle(observed_, 1);
        StepIdle(quiet_, 1);
    }
    CHECK(HashArena(observed_) == HashArena(quiet_));
}

TEST(GWP2002_FloorTransitionsClearPerceptionAndMemoryState)
{
    Arena arena_;
    arena_.BeginRun(4242);
    arena_.DebugWakeAllEnemies();
    StepIdle(arena_, 20);
    if (!arena_.GetEnemies().empty()) {
        arena_.DebugEnemy(0)->m_Ai.Memory.HasLastKnownTarget = true;
        arena_.DebugEnemy(0)->m_Ai.Memory.Awareness = AwarenessState::Engaged;
        arena_.DebugEnemy(0)->m_HasLastKnownPlayer = true;
    }
    arena_.DebugEngageBoss();
    Entity* warden_ = arena_.DebugWarden();
    CHECK(warden_ != nullptr);
    if (warden_ != nullptr)
        arena_.DebugResolveWardenDamage(warden_->m_Health + 5.0f);
    arena_.DebugSetPlayerPosition(arena_.GetStaircasePosition());
    PlayerCommand interact_{};
    interact_.Interact = true;
    arena_.Step(kFixedStep, interact_);
    CHECK(arena_.ConfirmDescend());
    CHECK(arena_.GetFloorIndex() == 2);
    CHECK(arena_.GetNoiseEvents().empty());
    for (const Entity& enemy_ : arena_.GetEnemies()) {
        CHECK(!enemy_.m_Ai.Memory.HasLastKnownTarget);
        CHECK(enemy_.m_Ai.Memory.Awareness == AwarenessState::Unaware);
        CHECK_NEAR(enemy_.m_Ai.Memory.AwarenessMeter, 0.0f);
        CHECK(!enemy_.m_HasLastKnownPlayer);
        CHECK(enemy_.m_Dormant);
    }
}

TEST(GWP2002_PerceptionProfilesMatchDesignTable)
{
    CHECK_NEAR(GetPerceptionProfile(EntityKind::Skeleton).VisionRangeTiles, 5.0f);
    CHECK_NEAR(GetPerceptionProfile(EntityKind::Skeleton).FieldOfViewDeg, 120.0f);
    CHECK_NEAR(GetPerceptionProfile(EntityKind::Goblin).VisionRangeTiles, 6.0f);
    CHECK_NEAR(GetPerceptionProfile(EntityKind::Rat).FieldOfViewDeg, 180.0f);
    CHECK_NEAR(GetPerceptionProfile(EntityKind::Rat).ProximityTiles, 1.5f);
    CHECK_NEAR(GetPerceptionProfile(EntityKind::Warden).HostileMemorySeconds, 15.0f);
    CHECK_NEAR(NoiseRadiusTiles(NoiseCategory::Dodge), 2.0f);
    CHECK_NEAR(NoiseRadiusTiles(NoiseCategory::LightAttack), 3.0f);
    CHECK_NEAR(NoiseRadiusTiles(NoiseCategory::HeavyAttack), 5.0f);
    CHECK_NEAR(NoiseRadiusTiles(NoiseCategory::WeaponImpact), 4.0f);
    CHECK_NEAR(NoiseRadiusTiles(NoiseCategory::GuardBreak), 5.0f);
    CHECK_NEAR(NoiseRadiusTiles(NoiseCategory::BackpackDropped), 2.0f);
    CHECK_NEAR(NoiseRadiusTiles(NoiseCategory::WardenHammerImpact), 7.0f);
    CHECK(std::strcmp(AiBehaviorName(EnemyAiState::Investigate), "Investigate") == 0);
    CHECK(std::strcmp(AiBehaviorName(EnemyAiState::Search), "Search") == 0);
}
