#include "Test.h"

#include <algorithm>
#include <string>
#include <vector>

#include <Emerald/Math/Math.h>

#include "Sim/Arena.h"
#include "Sim/Dungeon.h"
#include "Sim/Encounters.h"
#include "Sim/Inventory.h"
#include "Sim/Items.h"
#include "Sim/Rng.h"

using namespace Graveweight;

namespace {

std::vector<EntityKind> RoomKinds(const FloorPopulation& population, i32 roomId)
{
    std::vector<EntityKind> kinds_;
    for (const EncounterSpawn& enemy_ : population.Enemies) {
        if (enemy_.RoomId == roomId)
            kinds_.push_back(enemy_.Kind);
    }
    return kinds_;
}

void CheckPopulation(const DungeonFloor& floor, const FloorPopulation& population, u64 seed)
{
    const std::string prefix_ = "seed " + std::to_string(seed) + ": ";
    for (const EncounterSpawn& enemy_ : population.Enemies) {
        if (enemy_.RoomId < 0 || static_cast<usize>(enemy_.RoomId) >= floor.GetRooms().size())
            ::Test::Fail(__FILE__, __LINE__, prefix_ + "enemy room id");
        const RoomType type_ = floor.GetRooms()[static_cast<usize>(enemy_.RoomId)].Type;
        if (type_ == RoomType::Start || type_ == RoomType::Boss)
            ::Test::Fail(__FILE__, __LINE__, prefix_ + "enemy in start/boss");
        const f32 radius_ = enemy_.Kind == EntityKind::Rat ? 7.0f
                            : enemy_.Kind == EntityKind::Goblin ? 10.0f
                                                                : 13.0f;
        if (!IsValidEncounterTile(floor, enemy_.RoomId, enemy_.Position, radius_))
            ::Test::Fail(__FILE__, __LINE__, prefix_ + "invalid enemy spawn");
        if (!floor.IsWalkable(enemy_.Position) || !floor.CircleFits(enemy_.Position, radius_))
            ::Test::Fail(__FILE__, __LINE__, prefix_ + "enemy not on walkable floor");
        if (!IsClearOfDoorways(floor, enemy_.Position))
            ::Test::Fail(__FILE__, __LINE__, prefix_ + "enemy too close to doorway");
        for (const EncounterSpawn& other_ : population.Enemies) {
            if (&other_ == &enemy_)
                continue;
            if (Emerald::Distance(enemy_.Position, other_.Position) < 8.0f)
                ::Test::Fail(__FILE__, __LINE__, prefix_ + "overlapping enemy spawns");
        }
    }

    i32 chests_ = 0;
    for (const DungeonRoom& room_ : floor.GetRooms()) {
        const std::vector<EntityKind> kinds_ = RoomKinds(population, room_.Id);
        const i32 count_ = static_cast<i32>(kinds_.size());
        if (room_.Type == RoomType::Start || room_.Type == RoomType::Boss) {
            if (count_ != 0)
                ::Test::Fail(__FILE__, __LINE__, prefix_ + "start/boss populated");
        } else if (room_.Type == RoomType::Combat) {
            if (count_ < 2 || count_ > 4)
                ::Test::Fail(__FILE__, __LINE__, prefix_ + "combat room enemy count");
            if (!MatchesCombatTemplate(kinds_))
                ::Test::Fail(__FILE__, __LINE__, prefix_ + "combat room missed encounter template");
        } else if (room_.Type == RoomType::Loot) {
            if (count_ > 2)
                ::Test::Fail(__FILE__, __LINE__, prefix_ + "loot room has too many guards");
            if (ClassifyLootGuard(kinds_) == EncounterTemplate::None)
                ::Test::Fail(__FILE__, __LINE__, prefix_ + "loot guard subset invalid");
            bool hasChest_ = false;
            for (const ChestSpawn& chest_ : population.Chests) {
                if (chest_.RoomId != room_.Id)
                    continue;
                hasChest_ = true;
                if (chest_.Contents.empty())
                    ::Test::Fail(__FILE__, __LINE__, prefix_ + "loot chest contents must not be empty");
                if (!IsValidEncounterTile(floor, room_.Id, chest_.Position, 8.0f) &&
                    Emerald::Distance(chest_.Position, room_.Spawn) > 1.0f)
                    ::Test::Fail(__FILE__, __LINE__, prefix_ + "invalid chest tile");
            }
            if (!hasChest_)
                ::Test::Fail(__FILE__, __LINE__, prefix_ + "loot room missing treasure chest");
            ++chests_;
        }
    }
    if (chests_ < 1)
        ::Test::Fail(__FILE__, __LINE__, prefix_ + "floor missing loot chest");

    for (const LootSpawn& loot_ : population.Loot) {
        if (loot_.RoomId == floor.GetStartRoom() || loot_.RoomId == floor.GetBossRoom())
            ::Test::Fail(__FILE__, __LINE__, prefix_ + "loot in start/boss");
        if (!IsValidEncounterTile(floor, loot_.RoomId, loot_.Position, 8.0f))
            ::Test::Fail(__FILE__, __LINE__, prefix_ + "invalid loot spawn");
    }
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

bool WalkUntil(Arena& arena, Emerald::Vec2 target, int maxSteps, auto pred)
{
    for (int i_ = 0; i_ < maxSteps; ++i_) {
        if (pred())
            return true;
        const Emerald::Vec2 delta_ = target - arena.GetPlayer().m_Body.Position;
        PlayerCommand command_{};
        if (Emerald::Length(delta_) > 1.0f)
            command_.Move = Emerald::Normalize(delta_);
        command_.HasAim = true;
        command_.Aim = command_.Move;
        arena.Step(kFixedStep, command_);
    }
    return pred();
}

i32 FirstNeighbor(const DungeonFloor& floor)
{
    const DungeonRoom& start_ = floor.GetRooms()[static_cast<usize>(floor.GetStartRoom())];
    return start_.Neighbors.empty() ? -1 : start_.Neighbors.front();
}

i32 FindRoomOfType(const DungeonFloor& floor, RoomType type)
{
    for (const DungeonRoom& room_ : floor.GetRooms()) {
        if (room_.Type == type)
            return room_.Id;
    }
    return -1;
}

void StepIdle(Arena& arena, int steps)
{
    PlayerCommand idle_{};
    for (int i_ = 0; i_ < steps; ++i_)
        arena.Step(kFixedStep, idle_);
}

void StepInteract(Arena& arena)
{
    PlayerCommand interact_{};
    interact_.Interact = true;
    arena.Step(kFixedStep, interact_);
    StepIdle(arena, 1);
}

} // namespace

TEST(DWP1004_ThousandSeedEncounterAndLootPlacementSweep)
{
    constexpr u64 kSeedCount = 1000;
    for (u64 seed_ = 1; seed_ <= kSeedCount; ++seed_) {
        const DungeonFloor floor_ = DungeonFloor::Generate(seed_);
        const FloorPopulation a_ = PopulateFloor(floor_);
        const FloorPopulation b_ = PopulateFloor(DungeonFloor::Generate(seed_));
        CHECK(a_.Hash() == b_.Hash());
        CheckPopulation(floor_, a_, seed_);

        Arena arena_;
        arena_.LoadDungeon(seed_, {}, true);
        CHECK(arena_.IsDungeonMode());
        CHECK(arena_.FindRoomAt(arena_.GetPlayer().m_Body.Position) == floor_.GetStartRoom());
        CHECK(arena_.IsSanctuary(arena_.GetPlayer().m_Body.Position));
        for (const Entity& enemy_ : arena_.GetEnemies()) {
            CHECK(enemy_.m_HomeRoom != floor_.GetStartRoom());
            CHECK(enemy_.m_HomeRoom != floor_.GetBossRoom());
            CHECK(arena_.IsWalkable(enemy_.m_Body.Position));
            CHECK(IsClearOfDoorways(floor_, enemy_.m_Body.Position));
        }
        CHECK(arena_.GetRoomState(floor_.GetStartRoom()) == RoomState::Discovered);
        CHECK(arena_.GetRoomState(floor_.GetBossRoom()) == RoomState::Undiscovered);
        CHECK(!arena_.GetChests().empty());
    }
}

TEST(DWP1004_CombatRoomsUseExactEncounterTemplates)
{
    bool sawBone_ = false;
    bool sawRats_ = false;
    bool sawAmbush_ = false;
    bool sawMixed_ = false;
    bool sawInfested_ = false;
    bool sawRaiders_ = false;
    for (u64 seed_ = 1; seed_ <= 200; ++seed_) {
        const DungeonFloor floor_ = DungeonFloor::Generate(seed_);
        const FloorPopulation population_ = PopulateFloor(floor_);
        for (const RoomEncounter& room_ : population_.Rooms) {
            const std::vector<EntityKind> kinds_ = RoomKinds(population_, room_.RoomId);
            if (floor_.GetRooms()[static_cast<usize>(room_.RoomId)].Type != RoomType::Combat)
                continue;
            CHECK(MatchesCombatTemplate(kinds_));
            CHECK(static_cast<i32>(kinds_.size()) >= 2);
            CHECK(static_cast<i32>(kinds_.size()) <= 4);
            if (room_.Template == EncounterTemplate::BonePatrol)
                sawBone_ = true;
            if (room_.Template == EncounterTemplate::RatNest)
                sawRats_ = true;
            if (room_.Template == EncounterTemplate::GoblinAmbush)
                sawAmbush_ = true;
            if (room_.Template == EncounterTemplate::MixedPatrol)
                sawMixed_ = true;
            if (room_.Template == EncounterTemplate::InfestedGuardroom)
                sawInfested_ = true;
            if (room_.Template == EncounterTemplate::TreasureRaiders)
                sawRaiders_ = true;
        }
    }
    CHECK(sawBone_);
    CHECK(sawRats_);
    CHECK(sawAmbush_);
    CHECK(sawMixed_);
    CHECK(sawInfested_);
    CHECK(sawRaiders_);
}

TEST(DWP1004_LootRoomsHaveTreasureChestsAndLightGuards)
{
    Arena arena_;
    arena_.LoadDungeon(31415, {}, true);
    const i32 lootRoom_ = FindRoomOfType(arena_.GetDungeon(), RoomType::Loot);
    CHECK(lootRoom_ >= 0);
    CHECK(!arena_.GetChests().empty());
    const ChestSpawn* chest_ = nullptr;
    for (const ChestSpawn& candidate_ : arena_.GetChests()) {
        if (candidate_.RoomId == lootRoom_)
            chest_ = &candidate_;
    }
    CHECK(chest_ != nullptr);
    if (chest_ == nullptr)
        return;
    CHECK(chest_->Closed);
    CHECK(!chest_->Contents.empty());
    i32 guards_ = 0;
    for (const Entity& enemy_ : arena_.GetEnemies()) {
        if (enemy_.m_HomeRoom == lootRoom_) {
            ++guards_;
            CHECK(enemy_.m_Kind != EntityKind::Skeleton);
        }
    }
    CHECK(guards_ <= 2);

    arena_.DebugKillAllEnemies();
    const f32 before_ = arena_.GetPlayerWeight();
    arena_.DebugSetPlayerPosition(chest_->Position);
    StepInteract(arena_);
    bool opened_ = false;
    for (const ChestSpawn& candidate_ : arena_.GetChests()) {
        if (candidate_.RoomId == lootRoom_ && !candidate_.Closed)
            opened_ = true;
    }
    CHECK(opened_);
    CHECK(arena_.GetPlayerWeight() > before_);
    bool foundLoot_ = false;
    for (ItemInstance item_ : chest_->Contents) {
        if (arena_.GetInventory().ContainsItem(item_.Id) || IsTreasure(item_.Id) || IsGear(item_.Id) ||
            IsArtifact(item_.Id))
            foundLoot_ = true;
    }
    CHECK(foundLoot_);
    CHECK(!chest_->Contents.empty());

    const f32 loaded_ = arena_.GetPlayerWeight();
    CHECK(FollowPath(arena_, arena_.GetDungeon().FindPath(arena_.GetPlayer().m_Body.Position,
                                                          arena_.GetDungeon().GetStartSpawn())));
    CHECK(arena_.GetPlayerWeight() >= loaded_ - 0.1f);
}

TEST(DWP1004_SanctuaryBlocksEnemyEntryThenReturnAfterLostTarget)
{
    Arena arena_;
    arena_.LoadDungeon(21, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 start_ = floor_.GetStartRoom();
    const i32 neighbor_ = FirstNeighbor(floor_);
    CHECK(neighbor_ >= 0);
    const DungeonDoorway* doorway_ = floor_.FindDoorway(start_, neighbor_);
    CHECK(doorway_ != nullptr);
    if (doorway_ == nullptr)
        return;

    const Emerald::Vec2 outside_ = floor_.GetRooms()[static_cast<usize>(neighbor_)].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(outside_);
    arena_.DebugSetPlayerPosition(outside_ + Emerald::Vec2(24.0f, 0.0f));
    arena_.DebugEnemy(goblin_)->m_Body.Facing = Emerald::Normalize(
        arena_.GetPlayer().m_Body.Position - arena_.GetEnemies()[goblin_].m_Body.Position);
    StepIdle(arena_, 8);
    CHECK(arena_.GetEnemyAiState(goblin_) == EnemyAiState::Pursue ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Alert ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Attack);

    arena_.DebugSetEnemyPosition(goblin_, doorway_->Position);
    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    StepIdle(arena_, 8);
    CHECK(!arena_.IsSanctuary(arena_.GetEnemies()[goblin_].m_Body.Position));
    CHECK(arena_.FindRoomAt(arena_.GetEnemies()[goblin_].m_Body.Position) != start_);

    arena_.DebugSetEnemyPosition(goblin_, floor_.GetStartSpawn());
    StepIdle(arena_, 1);
    CHECK(!arena_.IsSanctuary(arena_.GetEnemies()[goblin_].m_Body.Position));

    StepIdle(arena_, kLostTargetTicks + 4);
    CHECK(!arena_.IsSanctuary(arena_.GetEnemies()[goblin_].m_Body.Position));
    CHECK(arena_.GetEnemyAiState(goblin_) == EnemyAiState::Return ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Idle ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Scavenge);
}

TEST(DWP1004_SanctuaryBlocksAttacksAcrossBoundary)
{
    Arena arena_;
    arena_.LoadDungeon(21, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 neighbor_ = FirstNeighbor(floor_);
    CHECK(neighbor_ >= 0);
    const Emerald::Vec2 outside_ = floor_.GetRooms()[static_cast<usize>(neighbor_)].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(outside_);

    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    arena_.DebugSetEnemyPosition(goblin_, outside_);
    const f32 enemyHp_ = arena_.GetEnemies()[goblin_].m_Health;
    CHECK(!arena_.DebugForcePlayerHit(goblin_));
    CHECK_NEAR(arena_.GetEnemies()[goblin_].m_Health, enemyHp_);

    arena_.DebugSetPlayerPosition(outside_);
    arena_.DebugSetEnemyPosition(goblin_, floor_.GetStartSpawn());
    const f32 playerHp_ = arena_.GetPlayer().m_Health;
    arena_.DebugEnemy(goblin_)->m_Combat.CurrentAttack =
        arena_.GetEnemies()[goblin_].LightAttack();
    arena_.DebugEnemy(goblin_)->m_Combat.Phase = ActionPhase::Active;
    arena_.DebugEnemy(goblin_)->m_Combat.HitTargets.clear();
    StepIdle(arena_, 1);
    CHECK_NEAR(arena_.GetPlayer().m_Health, playerHp_);
    CHECK(!arena_.IsSanctuary(arena_.GetEnemies()[goblin_].m_Body.Position));
}

TEST(DWP1004_SanctuaryRetreatDoesNotHealResetHpOrMoveLoot)
{
    Arena arena_;
    arena_.LoadDungeon(77, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 neighbor_ = FirstNeighbor(floor_);
    CHECK(neighbor_ >= 0);
    const Emerald::Vec2 outside_ = floor_.GetRooms()[static_cast<usize>(neighbor_)].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(outside_);
    arena_.DebugSetPlayerPosition(outside_);
    arena_.DebugForcePlayerHit(goblin_);
    const f32 enemyHp_ = arena_.GetEnemies()[goblin_].m_Health;
    CHECK(enemyHp_ < arena_.GetEnemies()[goblin_].m_MaxHealth);

    arena_.DebugHurtPlayer(17.0f, outside_ + Emerald::Vec2(8.0f, 0.0f));
    const f32 playerHp_ = arena_.GetPlayer().m_Health;
    CHECK(playerHp_ < arena_.GetPlayer().m_MaxHealth);

    Inventory owner_;
    owner_.WearBackpack(LeatherPack());
    CHECK(owner_.AddToBackpack(ItemId::GoldIdol));
    arena_.SpawnGroundPack(owner_.DropBackpack(), outside_);
    arena_.DebugKillEnemy(goblin_);
    arena_.SpawnGroundItem(ItemId::Draught, outside_);
    CHECK(!arena_.GetGroundPacks().empty());
    const Emerald::Vec2 packPos_ = arena_.GetGroundPacks().back().Position;
    Emerald::Vec2 itemPos_{};
    bool foundItem_ = false;
    for (const GroundItem& item_ : arena_.GetGroundItems()) {
        if (item_.Alive && item_.Id == ItemId::Draught) {
            itemPos_ = item_.Position;
            foundItem_ = true;
        }
    }
    CHECK(foundItem_);

    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    StepIdle(arena_, 4);
    CHECK_NEAR(arena_.GetPlayer().m_Health, playerHp_);
    CHECK(arena_.GetEnemies()[goblin_].m_Health <= enemyHp_ + 0.01f);
    CHECK(arena_.GetEnemies()[goblin_].m_Health < arena_.GetEnemies()[goblin_].m_MaxHealth);
    CHECK(!arena_.GetGroundPacks().empty());
    CHECK(Emerald::Distance(arena_.GetGroundPacks().back().Position, packPos_) < 2.0f);
    bool itemStill_ = false;
    for (const GroundItem& item_ : arena_.GetGroundItems()) {
        if (item_.Alive && item_.Id == ItemId::Draught &&
            Emerald::Distance(item_.Position, itemPos_) < 2.0f)
            itemStill_ = true;
    }
    CHECK(itemStill_);
}

TEST(DWP1004_RoomStateCycleUndiscoveredDiscoveredContestedCleared)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 combat_ = FindRoomOfType(floor_, RoomType::Combat);
    const i32 boss_ = floor_.GetBossRoom();
    CHECK(combat_ >= 0);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Undiscovered);
    CHECK(arena_.GetRoomState(boss_) == RoomState::Undiscovered);

    arena_.DebugKillAllEnemies();
    arena_.DebugSetPlayerPosition(floor_.GetRooms()[static_cast<usize>(boss_)].Spawn);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(boss_) == RoomState::Discovered);

    arena_.LoadDungeon(2026, {}, true);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Undiscovered);
    arena_.DebugSetPlayerPosition(floor_.GetRooms()[static_cast<usize>(combat_)].Spawn);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Discovered ||
          arena_.GetRoomState(combat_) == RoomState::Contested);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Contested);
    CHECK(arena_.LivingEnemiesInRoom(combat_) > 0);

    const DungeonRoom& combatRoom_ = floor_.GetRooms()[static_cast<usize>(combat_)];
    CHECK(!combatRoom_.Neighbors.empty());
    const DungeonDoorway* doorway_ = floor_.FindDoorway(combat_, combatRoom_.Neighbors.front());
    CHECK(doorway_ != nullptr);
    if (doorway_ != nullptr)
        CHECK(floor_.IsWalkable(doorway_->Position));

    for (usize i_ = 0; i_ < arena_.GetEnemies().size(); ++i_) {
        if (arena_.FindRoomAt(arena_.GetEnemies()[i_].m_Body.Position) == combat_ ||
            arena_.GetEnemies()[i_].m_HomeRoom == combat_)
            arena_.DebugKillEnemy(i_);
    }
    StepIdle(arena_, 1);
    CHECK(arena_.LivingEnemiesInRoom(combat_) == 0);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Cleared);

    const usize returner_ = arena_.DebugSpawnGoblin(combatRoom_.Spawn);
    StepIdle(arena_, 1);
    CHECK(arena_.DebugEnemy(returner_) != nullptr);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Contested);

    arena_.DebugKillEnemy(returner_);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Cleared);
}

TEST(DWP1004_CorridorPursuitDoesNotResetFightProgress)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 combat_ = FindRoomOfType(floor_, RoomType::Combat);
    CHECK(combat_ >= 0);
    const Emerald::Vec2 combatSpawn_ = floor_.GetRooms()[static_cast<usize>(combat_)].Spawn;
    arena_.DebugSetPlayerPosition(combatSpawn_);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Contested);

    usize target_ = arena_.GetEnemies().size();
    for (usize i_ = 0; i_ < arena_.GetEnemies().size(); ++i_) {
        if (arena_.GetEnemies()[i_].m_Alive && arena_.GetEnemies()[i_].m_HomeRoom == combat_ &&
            arena_.GetEnemies()[i_].m_Kind != EntityKind::Rat) {
            target_ = i_;
            break;
        }
    }
    if (target_ >= arena_.GetEnemies().size())
        target_ = arena_.DebugSpawnGoblin(combatSpawn_ + Emerald::Vec2(20.0f, 0.0f));
    CHECK(target_ < arena_.GetEnemies().size());
    if (target_ >= arena_.GetEnemies().size())
        return;

    arena_.DebugSetEnemyPosition(target_, combatSpawn_ + Emerald::Vec2(20.0f, 0.0f));
    arena_.DebugSetPlayerPosition(combatSpawn_);
    CHECK(arena_.DebugForcePlayerHit(target_));
    const f32 wounded_ = arena_.GetEnemies()[target_].m_Health;
    const f32 maxHealth_ = arena_.GetEnemies()[target_].m_MaxHealth;
    CHECK(wounded_ < maxHealth_);
    CHECK(arena_.GetEnemies()[target_].m_Alive);

    const i32 neighbor_ = floor_.GetRooms()[static_cast<usize>(combat_)].Neighbors.front();
    const DungeonDoorway* doorway_ = floor_.FindDoorway(combat_, neighbor_);
    CHECK(doorway_ != nullptr);
    if (doorway_ != nullptr)
        arena_.DebugSetPlayerPosition(doorway_->Position);
    CHECK(WalkUntil(arena_, floor_.GetStartSpawn(), 360, [&]() {
        return arena_.FindRoomAt(arena_.GetPlayer().m_Body.Position) < 0;
    }));

    bool enteredCorridor_ = false;
    for (int i_ = 0; i_ < 480; ++i_) {
        StepIdle(arena_, 1);
        const Entity& enemy_ = arena_.GetEnemies()[target_];
        CHECK(enemy_.m_Alive);
        CHECK(enemy_.m_Health <= wounded_ + 0.01f);
        CHECK(enemy_.m_Health < maxHealth_);
        if (arena_.FindRoomAt(enemy_.m_Body.Position) < 0)
            enteredCorridor_ = true;
    }
    CHECK(arena_.GetEnemies()[target_].m_Health < maxHealth_);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Contested || enteredCorridor_ ||
          arena_.LivingEnemiesInRoom(combat_) > 0);

    arena_.DebugSetPlayerPosition(combatSpawn_);
    StepIdle(arena_, 1);
    CHECK(arena_.GetEnemies()[target_].m_Alive);
    CHECK(arena_.GetEnemies()[target_].m_Health < maxHealth_);
    CHECK(arena_.GetEnemies()[target_].m_Health <= wounded_ + 0.01f);
}

TEST(DWP1004_GoblinStealsFleesThroughDoorwayAndDropsLootOnDeath)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();

    i32 roomA_ = -1;
    i32 roomB_ = -1;
    for (const DungeonRoom& room_ : floor_.GetRooms()) {
        if (room_.Type == RoomType::Start)
            continue;
        for (i32 neighbor_ : room_.Neighbors) {
            if (neighbor_ == floor_.GetStartRoom())
                continue;
            roomA_ = room_.Id;
            roomB_ = neighbor_;
            break;
        }
        if (roomA_ >= 0)
            break;
    }
    CHECK(roomA_ >= 0);
    CHECK(roomB_ >= 0);

    const Emerald::Vec2 roomASpawn_ = floor_.GetRooms()[static_cast<usize>(roomA_)].Spawn;
    Inventory owner_;
    owner_.WearBackpack(LeatherPack());
    CHECK(owner_.AddToBackpack(ItemId::CoinSack));
    CHECK(owner_.AddToBackpack(ItemId::Draught));
    arena_.SpawnGroundPack(owner_.DropBackpack(), roomASpawn_);
    CHECK(!arena_.GetGroundPacks().empty());
    const usize packIndex_ = arena_.GetGroundPacks().size() - 1;
    const Emerald::Vec2 packPos_ = arena_.GetGroundPacks()[packIndex_].Position;

    const usize goblin_ = arena_.DebugSpawnGoblin(roomASpawn_ + Emerald::Vec2(12.0f, 0.0f));
    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());

    bool stole_ = false;
    bool fled_ = false;
    for (int i_ = 0; i_ < 2400; ++i_) {
        StepIdle(arena_, 1);
        const Entity* enemy_ = arena_.DebugEnemy(goblin_);
        CHECK(enemy_ != nullptr);
        if (enemy_ == nullptr)
            break;
        if (!enemy_->m_Inventory.GetOtherCarried().empty())
            stole_ = true;
        const i32 goblinRoom_ = arena_.FindRoomAt(enemy_->m_Body.Position);
        if (stole_ && goblinRoom_ == roomB_) {
            fled_ = true;
            break;
        }
        if (stole_ && goblinRoom_ >= 0 && goblinRoom_ != roomA_ &&
            goblinRoom_ != floor_.GetStartRoom()) {
            fled_ = true;
            roomB_ = goblinRoom_;
            break;
        }
    }
    CHECK(stole_);
    CHECK(fled_);
    CHECK(arena_.GetGroundPacks()[packIndex_].Alive);
    CHECK(Emerald::Distance(arena_.GetGroundPacks()[packIndex_].Position, packPos_) < 2.0f);
    bool packStillHasIdol_ = false;
    for (ItemId item_ : arena_.GetGroundPacks()[packIndex_].Pack.Contents) {
        if (item_ == ItemId::GoldIdol)
            packStillHasIdol_ = true;
    }
    CHECK(!packStillHasIdol_);

    const Entity* carrier_ = arena_.DebugEnemy(goblin_);
    CHECK(carrier_ != nullptr);
    if (carrier_ != nullptr)
        CHECK(!carrier_->m_Inventory.GetOtherCarried().empty());

    arena_.DebugKillEnemy(goblin_);
    bool droppedIdol_ = false;
    for (const GroundItem& item_ : arena_.GetGroundItems()) {
        if (item_.Alive && item_.Id == ItemId::GoldIdol)
            droppedIdol_ = true;
    }
    CHECK(droppedIdol_);
    CHECK(arena_.GetGroundPacks()[packIndex_].Alive);
}

TEST(DWP1004_RoomTransitionsNeverRespawnOrRestoreEnemyHp)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 combat_ = FindRoomOfType(floor_, RoomType::Combat);
    CHECK(combat_ >= 0);
    const Emerald::Vec2 spawn_ = floor_.GetRooms()[static_cast<usize>(combat_)].Spawn;
    arena_.DebugSetPlayerPosition(spawn_);
    StepIdle(arena_, 1);

    usize wounded_ = arena_.GetEnemies().size();
    usize victim_ = arena_.GetEnemies().size();
    for (usize i_ = 0; i_ < arena_.GetEnemies().size(); ++i_) {
        if (!arena_.GetEnemies()[i_].m_Alive || arena_.GetEnemies()[i_].m_HomeRoom != combat_)
            continue;
        if (wounded_ >= arena_.GetEnemies().size() &&
            arena_.GetEnemies()[i_].m_Kind != EntityKind::Rat)
            wounded_ = i_;
        else if (victim_ >= arena_.GetEnemies().size())
            victim_ = i_;
    }
    if (wounded_ >= arena_.GetEnemies().size())
        wounded_ = arena_.DebugSpawnGoblin(spawn_);
    CHECK(wounded_ < arena_.GetEnemies().size());
    if (victim_ >= arena_.GetEnemies().size())
        victim_ = wounded_;
    arena_.DebugSetPlayerPosition(arena_.GetEnemies()[wounded_].m_Body.Position + Emerald::Vec2(-18.0f, 0.0f));
    CHECK(arena_.DebugForcePlayerHit(wounded_));
    const f32 hp_ = arena_.GetEnemies()[wounded_].m_Health;
    CHECK(hp_ < arena_.GetEnemies()[wounded_].m_MaxHealth);
    if (victim_ != wounded_)
        arena_.DebugKillEnemy(victim_);
    const usize livingBefore_ = arena_.LivingEnemyCount();

    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    StepIdle(arena_, 2);
    arena_.DebugSetPlayerPosition(spawn_);
    StepIdle(arena_, 2);
    CHECK(arena_.GetEnemies()[wounded_].m_Alive);
    CHECK(arena_.GetEnemies()[wounded_].m_Health <= hp_ + 0.01f);
    CHECK(arena_.GetEnemies()[wounded_].m_Health < arena_.GetEnemies()[wounded_].m_MaxHealth);
    if (victim_ != wounded_)
        CHECK(!arena_.GetEnemies()[victim_].m_Alive);
    CHECK(arena_.LivingEnemyCount() <= livingBefore_);
}

TEST(DWP1004_LineOfSightAndCombatNoiseDetection)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const f32 tile_ = floor_.GetTileSize();

    Emerald::Vec2 openA_{};
    Emerald::Vec2 openB_{};
    bool foundOpen_ = false;
    Emerald::Vec2 wallA_{};
    Emerald::Vec2 wallB_{};
    bool foundWall_ = false;
    for (i32 y_ = 1; y_ < floor_.GetHeight() - 1 && !(foundOpen_ && foundWall_); ++y_) {
        for (i32 x_ = 1; x_ < floor_.GetWidth() - 1; ++x_) {
            if (!floor_.IsWalkableTile(x_, y_))
                continue;
            const Emerald::Vec2 a_ = floor_.TileCenter(x_, y_);
            if (floor_.FindRoomAt(a_) == floor_.GetStartRoom())
                continue;
            if (!foundOpen_ && floor_.IsWalkableTile(x_ + 4, y_)) {
                const Emerald::Vec2 b_ = floor_.TileCenter(x_ + 4, y_);
                if (floor_.FindRoomAt(b_) != floor_.GetStartRoom() && floor_.HasLineOfSight(a_, b_) &&
                    floor_.WalkableTileDistance(a_, b_) == 4) {
                    openA_ = a_;
                    openB_ = b_;
                    foundOpen_ = true;
                }
            }
            for (i32 dy_ = -5; dy_ <= 5 && !foundWall_; ++dy_) {
                for (i32 dx_ = -5; dx_ <= 5; ++dx_) {
                    if (dx_ == 0 && dy_ == 0)
                        continue;
                    if (!floor_.IsWalkableTile(x_ + dx_, y_ + dy_))
                        continue;
                    const Emerald::Vec2 b_ = floor_.TileCenter(x_ + dx_, y_ + dy_);
                    if (floor_.FindRoomAt(b_) == floor_.GetStartRoom())
                        continue;
                    if (!floor_.HasLineOfSight(a_, b_)) {
                        wallA_ = a_;
                        wallB_ = b_;
                        foundWall_ = true;
                        break;
                    }
                }
            }
        }
    }
    CHECK(foundOpen_);
    CHECK(foundWall_);
    CHECK(floor_.HasLineOfSight(openA_, openB_));
    CHECK(Emerald::Distance(openA_, openB_) <= 5.0f * tile_ + 0.1f);

    arena_.DebugKillAllEnemies();
    const usize watcher_ = arena_.DebugSpawnGoblin(openA_);
    arena_.DebugSetPlayerPosition(openB_);
    arena_.DebugEnemy(watcher_)->m_Body.Facing =
        Emerald::Normalize(openB_ - arena_.GetEnemies()[watcher_].m_Body.Position);
    StepIdle(arena_, 90);
    CHECK(arena_.GetEnemyAiState(watcher_) == EnemyAiState::Pursue ||
          arena_.GetEnemyAiState(watcher_) == EnemyAiState::Alert ||
          arena_.GetEnemyAiState(watcher_) == EnemyAiState::Attack);

    if (foundWall_) {
        CHECK(!floor_.HasLineOfSight(wallA_, wallB_));
        Arena blocked_;
        blocked_.LoadDungeon(1234, {}, true);
        blocked_.DebugKillAllEnemies();
        const usize hidden_ = blocked_.DebugSpawnGoblin(wallA_);
        blocked_.DebugSetPlayerPosition(wallB_);
        blocked_.DebugEnemy(hidden_)->m_Body.Facing =
            Emerald::Normalize(wallB_ - blocked_.GetEnemies()[hidden_].m_Body.Position);
        StepIdle(blocked_, 90);
        CHECK(blocked_.GetEnemyAiState(hidden_) == EnemyAiState::Idle ||
              blocked_.GetEnemyAiState(hidden_) == EnemyAiState::Scavenge);
        CHECK(!blocked_.GetEnemyAiRuntime(hidden_)->Board.SeesTarget);
        CHECK(blocked_.WalkableTileDistance(wallA_, wallB_) < 0 ||
              blocked_.WalkableTileDistance(wallA_, wallB_) > kCombatNoiseTiles ||
              !blocked_.HasLineOfSight(wallA_, wallB_));
    }

    // Direct hearing is blocked by walls for this milestone; noise does not travel around corners.
    Emerald::Vec2 noiseEnemy_{};
    Emerald::Vec2 noiseSrc_{};
    bool foundNoise_ = false;
    for (i32 y_ = 1; y_ < floor_.GetHeight() - 2 && !foundNoise_; ++y_) {
        for (i32 x_ = 1; x_ < floor_.GetWidth() - 2; ++x_) {
            if (!floor_.IsWalkableTile(x_, y_))
                continue;
            const Emerald::Vec2 a_ = floor_.TileCenter(x_, y_);
            if (floor_.FindRoomAt(a_) == floor_.GetStartRoom())
                continue;
            for (i32 yy_ = y_ - 3; yy_ <= y_ + 3 && !foundNoise_; ++yy_) {
                for (i32 xx_ = x_ - 3; xx_ <= x_ + 3; ++xx_) {
                    if (!floor_.IsWalkableTile(xx_, yy_))
                        continue;
                    const Emerald::Vec2 b_ = floor_.TileCenter(xx_, yy_);
                    if (floor_.FindRoomAt(b_) == floor_.GetStartRoom())
                        continue;
                    const i32 walk_ = floor_.WalkableTileDistance(a_, b_);
                    if (walk_ < 2 || walk_ > kCombatNoiseTiles)
                        continue;
                    if (!floor_.HasLineOfSight(a_, b_))
                        continue;
                    noiseEnemy_ = a_;
                    noiseSrc_ = b_;
                    foundNoise_ = true;
                    break;
                }
            }
        }
    }
    CHECK(foundNoise_);
    Arena noise_;
    noise_.LoadDungeon(1234, {}, true);
    noise_.DebugKillAllEnemies();
    const usize listener_ = noise_.DebugSpawnGoblin(noiseEnemy_);
    noise_.DebugSetPlayerPosition(noiseSrc_);
    noise_.DebugEnemy(listener_)->m_Body.Facing =
        Emerald::Normalize(noiseEnemy_ - noiseSrc_);
    StepIdle(noise_, 1);
    CHECK(noise_.GetEnemyAiState(listener_) == EnemyAiState::Idle);
    PlayerCommand swing_{};
    swing_.LightAttack = true;
    swing_.HasAim = true;
    swing_.Aim = {1.0f, 0.0f};
    noise_.Step(kFixedStep, swing_);
    CHECK(noise_.WalkableTileDistance(noiseEnemy_, noiseSrc_) <= kCombatNoiseTiles);
    CHECK(noise_.HasLineOfSight(noiseEnemy_, noiseSrc_));
    StepIdle(noise_, 16);
    CHECK(noise_.GetEnemyAiState(listener_) == EnemyAiState::Alert ||
          noise_.GetEnemyAiState(listener_) == EnemyAiState::Pursue ||
          noise_.GetEnemyAiState(listener_) == EnemyAiState::Attack ||
          noise_.GetEnemyAiState(listener_) == EnemyAiState::Investigate ||
          noise_.GetEnemyAiRuntime(listener_)->Board.HearsNoise);

    if (foundWall_) {
        Arena wallNoise_;
        wallNoise_.LoadDungeon(1234, {}, true);
        wallNoise_.DebugKillAllEnemies();
        const usize blockedListener_ = wallNoise_.DebugSpawnGoblin(wallA_);
        wallNoise_.DebugSetPlayerPosition(wallB_);
        PlayerCommand bang_{};
        bang_.LightAttack = true;
        wallNoise_.Step(kFixedStep, bang_);
        const i32 walk_ = wallNoise_.WalkableTileDistance(wallA_, wallB_);
        if (walk_ < 0 || walk_ > kCombatNoiseTiles) {
            CHECK(wallNoise_.GetEnemyAiState(blockedListener_) == EnemyAiState::Idle ||
                  wallNoise_.GetEnemyAiState(blockedListener_) == EnemyAiState::Scavenge);
        }
        CHECK(!wallNoise_.GetEnemyAiRuntime(blockedListener_)->Board.HearsNoise);
    }
}

TEST(DWP1004_LostTargetMemoryReturnsWithoutHealingOrTeleporting)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 combat_ = FindRoomOfType(floor_, RoomType::Combat);
    CHECK(combat_ >= 0);
    const Emerald::Vec2 home_ = floor_.GetRooms()[static_cast<usize>(combat_)].Spawn;
    const usize goblin_ = arena_.DebugSpawnGoblin(home_);
    arena_.DebugSetPlayerPosition(home_ + Emerald::Vec2(48.0f, 0.0f));
    if (!arena_.HasLineOfSight(home_, arena_.GetPlayer().m_Body.Position))
        arena_.DebugSetPlayerPosition(home_ + Emerald::Vec2(0.0f, 48.0f));
    arena_.DebugEnemy(goblin_)->m_Body.Facing = Emerald::Normalize(
        arena_.GetPlayer().m_Body.Position - arena_.GetEnemies()[goblin_].m_Body.Position);
    StepIdle(arena_, 90);
    CHECK(arena_.GetEnemyAiState(goblin_) == EnemyAiState::Pursue ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Alert ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Attack);

    arena_.DebugForcePlayerHit(goblin_);
    const f32 hp_ = arena_.GetEnemies()[goblin_].m_Health;
    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    StepIdle(arena_, kLostTargetTicks - 2);
    CHECK(arena_.GetEnemies()[goblin_].m_Health <= hp_ + 0.01f);
    CHECK(arena_.GetEnemyAiState(goblin_) != EnemyAiState::Return);

    StepIdle(arena_, 8);
    CHECK(arena_.GetEnemyAiState(goblin_) == EnemyAiState::Return ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Idle ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Scavenge ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Escape);
    CHECK(arena_.GetEnemies()[goblin_].m_Health <= hp_ + 0.01f);

    const Emerald::Vec2 before_ = arena_.GetEnemies()[goblin_].m_Body.Position;
    StepIdle(arena_, 30);
    const Emerald::Vec2 after_ = arena_.GetEnemies()[goblin_].m_Body.Position;
    CHECK(Emerald::Distance(before_, after_) < 80.0f);
    CHECK(floor_.IsWalkable(after_));
    const std::vector<Emerald::Vec2> path_ = floor_.FindPath(after_, home_);
    CHECK(!path_.empty());
    CHECK(floor_.PathIsCornerSafe(path_));

    Entity laden_ = MakeGoblin(home_);
    CHECK(laden_.m_Inventory.AddCarried(ItemId::GoldIdol));
    laden_.RefreshWeight();
    Entity light_ = MakeGoblin(home_);
    CHECK(laden_.Stats().MoveSpeed < light_.Stats().MoveSpeed);
}

TEST(DWP1004_OverlappingContestedRoomsAndLocalOnlyAwareness)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    const DungeonFloor& floor_ = arena_.GetDungeon();

    i32 roomA_ = -1;
    i32 roomB_ = -1;
    i32 bestDist_ = -1;
    for (const DungeonRoom& a_ : floor_.GetRooms()) {
        if (a_.Type != RoomType::Combat)
            continue;
        for (const DungeonRoom& b_ : floor_.GetRooms()) {
            if (b_.Type != RoomType::Combat || b_.Id == a_.Id)
                continue;
            const i32 dist_ = floor_.GraphDistance(a_.Id, b_.Id);
            if (dist_ > bestDist_) {
                bestDist_ = dist_;
                roomA_ = a_.Id;
                roomB_ = b_.Id;
            }
        }
    }
    CHECK(roomA_ >= 0);
    CHECK(roomB_ >= 0);
    if (roomA_ < 0 || roomB_ < 0)
        return;

    const Emerald::Vec2 spawnA_ = floor_.GetRooms()[static_cast<usize>(roomA_)].Spawn;
    const Emerald::Vec2 spawnB_ = floor_.GetRooms()[static_cast<usize>(roomB_)].Spawn;

    usize enemyA_ = arena_.GetEnemies().size();
    usize enemyB_ = arena_.GetEnemies().size();
    for (usize i_ = 0; i_ < arena_.GetEnemies().size(); ++i_) {
        if (arena_.GetEnemies()[i_].m_HomeRoom == roomA_ &&
            arena_.GetEnemies()[i_].m_Kind != EntityKind::Rat &&
            enemyA_ >= arena_.GetEnemies().size())
            enemyA_ = i_;
        if (arena_.GetEnemies()[i_].m_HomeRoom == roomB_ &&
            arena_.GetEnemies()[i_].m_Kind != EntityKind::Rat &&
            enemyB_ >= arena_.GetEnemies().size())
            enemyB_ = i_;
    }
    if (enemyA_ >= arena_.GetEnemies().size())
        enemyA_ = arena_.DebugSpawnGoblin(spawnA_);
    if (enemyB_ >= arena_.GetEnemies().size())
        enemyB_ = arena_.DebugSpawnGoblin(spawnB_);
    CHECK(enemyA_ < arena_.GetEnemies().size());
    CHECK(enemyB_ < arena_.GetEnemies().size());
    if (enemyA_ >= arena_.GetEnemies().size() || enemyB_ >= arena_.GetEnemies().size())
        return;

    arena_.DebugSetPlayerPosition(spawnA_);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(roomA_) == RoomState::Contested);
    CHECK(arena_.GetEnemies()[enemyB_].m_Dormant);
    CHECK(arena_.GetEnemyAiState(enemyB_) == EnemyAiState::Idle);

    arena_.DebugSetEnemyPosition(enemyA_, spawnA_ + Emerald::Vec2(20.0f, 0.0f));
    arena_.DebugSetPlayerPosition(spawnA_);
    arena_.DebugForcePlayerHit(enemyA_);
    const f32 hpA_ = arena_.GetEnemies()[enemyA_].m_Health;
    const f32 staminaA_ = arena_.GetEnemies()[enemyA_].m_Stamina;
    CHECK(hpA_ < arena_.GetEnemies()[enemyA_].m_MaxHealth);

    arena_.DebugSetPlayerPosition(spawnB_);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(roomA_) == RoomState::Contested);
    CHECK(arena_.GetRoomState(roomB_) == RoomState::Contested);
    CHECK(arena_.LivingEnemiesInRoom(roomA_) > 0);
    CHECK(arena_.LivingEnemiesInRoom(roomB_) > 0);

    arena_.DebugSetEnemyPosition(enemyB_, spawnB_ + Emerald::Vec2(20.0f, 0.0f));
    arena_.DebugSetPlayerPosition(spawnB_);
    arena_.DebugForcePlayerHit(enemyB_);
    const f32 hpB_ = arena_.GetEnemies()[enemyB_].m_Health;
    CHECK(hpB_ < arena_.GetEnemies()[enemyB_].m_MaxHealth);
    CHECK(arena_.GetRoomState(roomA_) == RoomState::Contested);
    CHECK(arena_.GetRoomState(roomB_) == RoomState::Contested);

    Entity* carrier_ = arena_.DebugEnemy(enemyA_);
    CHECK(carrier_ != nullptr);
    if (carrier_ != nullptr) {
        CHECK(carrier_->m_Inventory.AddCarried(ItemId::GoldIdol));
        carrier_->RefreshWeight();
    }
    arena_.DebugSetEnemyPosition(enemyA_, spawnB_);
    StepIdle(arena_, 1);
    CHECK(arena_.GetEnemies()[enemyA_].m_Alive);
    CHECK(arena_.GetEnemies()[enemyA_].m_Health <= hpA_ + 0.01f);
    CHECK(arena_.GetEnemies()[enemyA_].m_Stamina <= arena_.GetEnemies()[enemyA_].m_MaxStamina);
    CHECK(arena_.GetEnemies()[enemyA_].m_Stamina + 0.05f >= staminaA_ - 1.0f);
    CHECK(arena_.GetEnemies()[enemyA_].m_Inventory.ContainsItem(ItemId::GoldIdol));
    CHECK(arena_.FindRoomAt(arena_.GetEnemies()[enemyA_].m_Body.Position) == roomB_ ||
          Emerald::Distance(arena_.GetEnemies()[enemyA_].m_Body.Position, spawnB_) < 48.0f);
    CHECK(arena_.GetEnemies()[enemyB_].m_Health <= hpB_ + 0.01f);
    CHECK(arena_.GetRoomState(roomB_) == RoomState::Contested);

    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    StepIdle(arena_, 2);
    CHECK(arena_.GetEnemies()[enemyA_].m_Health <= hpA_ + 0.01f);
    CHECK(arena_.GetEnemies()[enemyB_].m_Health <= hpB_ + 0.01f);
    CHECK(arena_.GetEnemies()[enemyA_].m_Inventory.ContainsItem(ItemId::GoldIdol));

    // Local-only awareness: alerting a nearby enemy must not wake a distant unheard enemy.
    Arena local_;
    local_.LoadDungeon(2026, {}, true);
    local_.DebugKillAllEnemies();
    const usize near_ = local_.DebugSpawnGoblin(spawnA_);
    const usize far_ = local_.DebugSpawnGoblin(spawnB_);
    local_.DebugEnemy(near_)->m_Dormant = true;
    local_.DebugEnemy(far_)->m_Dormant = true;
    local_.DebugSetPlayerPosition(spawnA_ + Emerald::Vec2(32.0f, 0.0f));
    if (!local_.HasLineOfSight(local_.GetEnemies()[near_].m_Body.Position,
                               local_.GetPlayer().m_Body.Position))
        local_.DebugSetPlayerPosition(spawnA_);
    StepIdle(local_, 3);
    CHECK(!local_.GetEnemies()[near_].m_Dormant ||
          local_.GetEnemyAiState(near_) != EnemyAiState::Idle);
    CHECK(local_.GetEnemies()[far_].m_Dormant);
    CHECK(local_.GetEnemyAiState(far_) == EnemyAiState::Idle);
    const i32 walk_ = local_.WalkableTileDistance(local_.GetEnemies()[far_].m_Body.Position,
                                                 local_.GetPlayer().m_Body.Position);
    CHECK(walk_ < 0 || walk_ > kCombatNoiseTiles ||
          !local_.HasLineOfSight(local_.GetEnemies()[far_].m_Body.Position,
                                 local_.GetPlayer().m_Body.Position));
}

TEST(DWP1004_ScavengerStolenTreasureIncreasesWeightAndSlowsEscape)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    i32 roomA_ = -1;
    for (const DungeonRoom& room_ : floor_.GetRooms()) {
        if (room_.Type != RoomType::Start) {
            roomA_ = room_.Id;
            break;
        }
    }
    CHECK(roomA_ >= 0);
    const Emerald::Vec2 spawn_ = floor_.GetRooms()[static_cast<usize>(roomA_)].Spawn;
    Inventory owner_;
    owner_.WearBackpack(LeatherPack());
    CHECK(owner_.AddToBackpack(ItemId::GoldIdol));
    arena_.SpawnGroundPack(owner_.DropBackpack(), spawn_);

    const usize goblin_ = arena_.DebugSpawnGoblin(spawn_ + Emerald::Vec2(10.0f, 0.0f));
    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    const f32 weightBefore_ = arena_.GetEnemies()[goblin_].CurrentWeight();
    const f32 speedBefore_ = arena_.GetEnemies()[goblin_].Stats().MoveSpeed;

    bool stole_ = false;
    for (int i_ = 0; i_ < 600; ++i_) {
        StepIdle(arena_, 1);
        if (!arena_.GetEnemies()[goblin_].m_Inventory.GetOtherCarried().empty()) {
            stole_ = true;
            break;
        }
    }
    CHECK(stole_);
    CHECK(arena_.GetEnemies()[goblin_].m_Inventory.ContainsItem(ItemId::GoldIdol));
    CHECK(arena_.GetEnemies()[goblin_].CurrentWeight() >
          weightBefore_ + GetItem(ItemId::GoldIdol).Weight - 0.1f);
    CHECK(arena_.GetEnemies()[goblin_].Stats().MoveSpeed < speedBefore_);
    CHECK(arena_.GetEnemyAiState(goblin_) == EnemyAiState::Escape ||
          arena_.GetEnemyAiState(goblin_) == EnemyAiState::Scavenge);
}

TEST(DWP1004_DungeonIronboundPacksRemainRatProof)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    i32 roomA_ = -1;
    for (const DungeonRoom& room_ : floor_.GetRooms()) {
        if (room_.Type != RoomType::Start) {
            roomA_ = room_.Id;
            break;
        }
    }
    CHECK(roomA_ >= 0);
    const Emerald::Vec2 spawn_ = floor_.GetRooms()[static_cast<usize>(roomA_)].Spawn;

    Inventory owner_;
    owner_.WearBackpack(IronboundPack());
    CHECK(owner_.AddToBackpack(ItemId::Draught));
    arena_.SpawnGroundPack(owner_.DropBackpack(), spawn_);
    CHECK(!arena_.GetGroundPacks().empty());
    const usize packIndex_ = arena_.GetGroundPacks().size() - 1;

    const usize rat_ = arena_.DebugSpawnRat(spawn_);
    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    StepIdle(arena_, 90);
    CHECK(arena_.GetEnemies()[rat_].m_Alive);
    CHECK(arena_.GetEnemies()[rat_].m_Inventory.GetOtherCarried().empty());
    bool packHasDraught_ = false;
    for (ItemId item_ : arena_.GetGroundPacks()[packIndex_].Pack.Contents) {
        if (item_ == ItemId::Draught)
            packHasDraught_ = true;
    }
    CHECK(packHasDraught_);
    CHECK(IronboundPack().m_RatProof);
}

TEST(DWP1004_FleeingGoblinPersistsOffCameraAndDropsLootWhenKilled)
{
    Arena arena_;
    arena_.LoadDungeon(1234, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();

    i32 roomA_ = -1;
    i32 roomB_ = -1;
    for (const DungeonRoom& room_ : floor_.GetRooms()) {
        if (room_.Type == RoomType::Start)
            continue;
        for (i32 neighbor_ : room_.Neighbors) {
            if (neighbor_ == floor_.GetStartRoom())
                continue;
            roomA_ = room_.Id;
            roomB_ = neighbor_;
            break;
        }
        if (roomA_ >= 0)
            break;
    }
    CHECK(roomA_ >= 0);
    CHECK(roomB_ >= 0);

    const Emerald::Vec2 roomASpawn_ = floor_.GetRooms()[static_cast<usize>(roomA_)].Spawn;
    Inventory owner_;
    owner_.WearBackpack(LeatherPack());
    CHECK(owner_.AddToBackpack(ItemId::GoldIdol));
    arena_.SpawnGroundPack(owner_.DropBackpack(), roomASpawn_);
    const usize goblin_ = arena_.DebugSpawnGoblin(roomASpawn_ + Emerald::Vec2(12.0f, 0.0f));
    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    const usize enemyCount_ = arena_.GetEnemies().size();

    bool fled_ = false;
    for (int i_ = 0; i_ < 2400; ++i_) {
        StepIdle(arena_, 1);
        CHECK(goblin_ < arena_.GetEnemies().size());
        CHECK(arena_.GetEnemies().size() == enemyCount_);
        const Entity& enemy_ = arena_.GetEnemies()[goblin_];
        CHECK(enemy_.m_Alive);
        const i32 goblinRoom_ = arena_.FindRoomAt(enemy_.m_Body.Position);
        if (!enemy_.m_Inventory.GetOtherCarried().empty() && goblinRoom_ >= 0 &&
            goblinRoom_ != roomA_ && goblinRoom_ != floor_.GetStartRoom()) {
            fled_ = true;
            roomB_ = goblinRoom_;
            break;
        }
    }
    CHECK(fled_);

    // Player stays in Start, so the fleeing goblin is out of the current room / camera.
    arena_.DebugSetPlayerPosition(floor_.GetStartSpawn());
    StepIdle(arena_, 240);
    CHECK(arena_.GetEnemies().size() == enemyCount_);
    CHECK(arena_.GetEnemies()[goblin_].m_Alive);
    CHECK(arena_.GetEnemies()[goblin_].m_Inventory.ContainsItem(ItemId::GoldIdol));
    CHECK(arena_.FindRoomAt(arena_.GetEnemies()[goblin_].m_Body.Position) != floor_.GetStartRoom());

    arena_.DebugKillEnemy(goblin_);
    CHECK(!arena_.GetEnemies()[goblin_].m_Alive);
    bool droppedIdol_ = false;
    for (const GroundItem& item_ : arena_.GetGroundItems()) {
        if (item_.Alive && item_.Id == ItemId::GoldIdol)
            droppedIdol_ = true;
    }
    CHECK(droppedIdol_);
}

TEST(DWP1004_OpenedChestsStayOpenAndDoNotRespawnLoot)
{
    Arena arena_;
    arena_.LoadDungeon(31415, {}, true);
    arena_.DebugKillAllEnemies();
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 lootRoom_ = FindRoomOfType(floor_, RoomType::Loot);
    CHECK(lootRoom_ >= 0);
    CHECK(!arena_.GetChests().empty());

    usize chestIndex_ = arena_.GetChests().size();
    for (usize i_ = 0; i_ < arena_.GetChests().size(); ++i_) {
        if (arena_.GetChests()[i_].RoomId == lootRoom_)
            chestIndex_ = i_;
    }
    CHECK(chestIndex_ < arena_.GetChests().size());
    if (chestIndex_ >= arena_.GetChests().size())
        return;

    CHECK(arena_.GetChests()[chestIndex_].Closed);
    const Emerald::Vec2 chestAt_ = arena_.GetChests()[chestIndex_].Position;
    arena_.DebugSetPlayerPosition(chestAt_);
    StepInteract(arena_);
    CHECK(!arena_.GetChests()[chestIndex_].Closed);

    auto countTreasure_ = [&]() {
        u32 total_ = 0;
        for (ItemInstance item_ : arena_.GetInventory().GetBackpack()) {
            if (IsTreasure(item_.Id))
                ++total_;
        }
        for (ItemInstance item_ : arena_.GetInventory().GetOtherCarried()) {
            if (IsTreasure(item_.Id))
                ++total_;
        }
        for (const GroundItem& item_ : arena_.GetGroundItems()) {
            if (item_.Alive && IsTreasure(item_.Id))
                ++total_;
        }
        for (const GroundPack& pack_ : arena_.GetGroundPacks()) {
            if (!pack_.Alive)
                continue;
            for (ItemInstance item_ : pack_.Pack.Contents) {
                if (IsTreasure(item_.Id))
                    ++total_;
            }
        }
        return total_;
    };
    const u32 treasureTotal_ = countTreasure_();

    CHECK(FollowPath(arena_, floor_.FindPath(arena_.GetPlayer().m_Body.Position, floor_.GetStartSpawn())));
    CHECK(FollowPath(arena_, floor_.FindPath(arena_.GetPlayer().m_Body.Position, chestAt_)));
    CHECK(!arena_.GetChests()[chestIndex_].Closed);
    StepInteract(arena_);
    CHECK(!arena_.GetChests()[chestIndex_].Closed);
    CHECK(countTreasure_() == treasureTotal_);
}

TEST(DWP1004_RoomCompletionTracksSurvivingOriginalEnemies)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 combat_ = FindRoomOfType(floor_, RoomType::Combat);
    CHECK(combat_ >= 0);
    CHECK(arena_.SurvivingOriginalEnemies(combat_) > 0);
    arena_.DebugSetPlayerPosition(floor_.GetRooms()[static_cast<usize>(combat_)].Spawn);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Contested);

    usize original_ = arena_.GetEnemies().size();
    for (usize i_ = 0; i_ < arena_.GetEnemies().size(); ++i_) {
        if (arena_.GetEnemies()[i_].m_HomeRoom == combat_) {
            original_ = i_;
            break;
        }
    }
    CHECK(original_ < arena_.GetEnemies().size());
    const DungeonRoom& room_ = floor_.GetRooms()[static_cast<usize>(combat_)];
    CHECK(!room_.Neighbors.empty());
    const i32 fleeRoom_ = room_.Neighbors.front();
    arena_.DebugSetEnemyPosition(original_, floor_.GetRooms()[static_cast<usize>(fleeRoom_)].Spawn);
    StepIdle(arena_, 1);
    CHECK(arena_.SurvivingOriginalEnemies(combat_) > 0);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Contested);

    for (usize i_ = 0; i_ < arena_.GetEnemies().size(); ++i_) {
        if (arena_.GetEnemies()[i_].m_HomeRoom == combat_)
            arena_.DebugKillEnemy(i_);
    }
    StepIdle(arena_, 1);
    CHECK(arena_.SurvivingOriginalEnemies(combat_) == 0);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Cleared);
}

TEST(DWP1004_CombatRoomsNeverLockDuringEncounter)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 combat_ = FindRoomOfType(floor_, RoomType::Combat);
    CHECK(combat_ >= 0);
    arena_.DebugSetPlayerPosition(floor_.GetRooms()[static_cast<usize>(combat_)].Spawn);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Contested);
    const DungeonRoom& room_ = floor_.GetRooms()[static_cast<usize>(combat_)];
    CHECK(!room_.Neighbors.empty());
    const DungeonDoorway* doorway_ = floor_.FindDoorway(combat_, room_.Neighbors.front());
    CHECK(doorway_ != nullptr);
    if (doorway_ != nullptr) {
        CHECK(floor_.IsWalkable(doorway_->Position));
        CHECK(floor_.HasWalkablePath(room_.Spawn,
                                     floor_.GetRooms()[static_cast<usize>(room_.Neighbors.front())].Spawn));
        arena_.DebugSetPlayerPosition(doorway_->Position);
        CHECK(arena_.IsWalkable(arena_.GetPlayer().m_Body.Position));
    }
}

TEST(DWP1004_MinimapDiscoveryAndEncounterStatesUpdate)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    const DungeonFloor& floor_ = arena_.GetDungeon();
    const i32 start_ = floor_.GetStartRoom();
    const i32 combat_ = FindRoomOfType(floor_, RoomType::Combat);
    const i32 loot_ = FindRoomOfType(floor_, RoomType::Loot);
    const i32 boss_ = floor_.GetBossRoom();
    CHECK(arena_.GetRoomState(start_) == RoomState::Discovered);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Undiscovered);
    CHECK(arena_.GetRoomState(loot_) == RoomState::Undiscovered);
    CHECK(arena_.GetRoomState(boss_) == RoomState::Undiscovered);

    arena_.DebugSetPlayerPosition(floor_.GetRooms()[static_cast<usize>(combat_)].Spawn);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Contested);

    for (usize i_ = 0; i_ < arena_.GetEnemies().size(); ++i_) {
        if (arena_.GetEnemies()[i_].m_HomeRoom == combat_)
            arena_.DebugKillEnemy(i_);
    }
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Cleared);

    arena_.DebugSpawnGoblin(floor_.GetRooms()[static_cast<usize>(combat_)].Spawn);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(combat_) == RoomState::Contested);

    arena_.DebugKillAllEnemies();
    arena_.DebugSetPlayerPosition(floor_.GetRooms()[static_cast<usize>(loot_)].Spawn);
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(loot_) == RoomState::Discovered ||
          arena_.GetRoomState(loot_) == RoomState::Cleared ||
          arena_.GetRoomState(loot_) == RoomState::Contested);
    arena_.DebugSetPlayerPosition(floor_.GetBossSpawn());
    StepIdle(arena_, 1);
    CHECK(arena_.GetRoomState(boss_) == RoomState::Discovered);
}

TEST(DWP1004_Phase13LayoutPathStillSpawnsNothing)
{
    Arena arena_;
    arena_.LoadDungeon(8, {}, false);
    CHECK(!arena_.PopulatesEncounters());
    CHECK(arena_.GetEnemies().empty());
    CHECK(arena_.GetGroundItems().empty());
    CHECK(arena_.GetChests().empty());
}

TEST(DWP1004_F6SandboxRemainsIsolatedFromDungeonEncounters)
{
    Arena arena_;
    arena_.LoadDungeon(2026, {}, true);
    CHECK(arena_.IsDungeonMode());
    CHECK(arena_.PopulatesEncounters());
    CHECK(!arena_.GetEnemies().empty());
    CHECK(!arena_.GetChests().empty());

    arena_.EnterSandbox();
    CHECK(!arena_.IsDungeonMode());
    CHECK(!arena_.GetEnemies().empty());
    CHECK(arena_.GetChests().empty());
    CHECK(arena_.GetDungeon().GetRooms().empty());

    arena_.LoadDungeon(2026, {}, true);
    CHECK(arena_.IsDungeonMode());
    CHECK(arena_.PopulatesEncounters());
    CHECK(!arena_.GetEnemies().empty());
    CHECK(arena_.IsSanctuary(arena_.GetPlayer().m_Body.Position));
}
