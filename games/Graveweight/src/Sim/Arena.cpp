#include "Sim/Arena.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include <Emerald/Math/Math.h>

#include "Sim/Ai/AiCombat.h"
#include "Sim/Ai/AiPerception.h"
#include "Sim/Ai/AiPersonality.h"
#include "Sim/Ai/AiTactics.h"
#include "Sim/Ai/AiUtility.h"
#include "Sim/Economy.h"
#include "Sim/Encounters.h"
#include "Sim/Merchant.h"
#include "Sim/Movement.h"
#include "Sim/Rng.h"

namespace Graveweight {

namespace {

using Emerald::Distance;
using Emerald::Length;
using Emerald::LengthSquared;
using Emerald::Max;
using Emerald::Normalize;
using Emerald::Vec2;
using Emerald::Vec4;

} // namespace

Arena::Arena()
{
    Reset();
}

void Arena::Reset()
{
    if (m_PlayMode == PlayMode::Dungeon) {
        // Debug restart keeps the run identity. A new run is BeginRun.
        if (m_Run.Status != RunStatus::Inactive)
            DebugRestartFloor();
        else
            LoadDungeon(m_DungeonSeed, m_DungeonConfig, m_PopulateEncounters);
        return;
    }
    m_Scenario = Scenario::Organic;
    SetupOrganic();
}

void Arena::EnterSandbox()
{
    ClearRun();
    m_PlayMode = PlayMode::Sandbox;
    m_Dungeon = {};
    m_PopulateEncounters = false;
    ClearBossState();
    m_Chests.clear();
    m_Population = {};
    m_RoomStates.clear();
    m_ClearRewardSpawned.clear();
    Reset();
}

void Arena::LoadDungeon(u64 seed, DungeonConfig config, bool populateEncounters)
{
    ClearRun();
    m_PlayMode = PlayMode::Dungeon;
    m_DungeonSeed = seed;
    m_DungeonConfig = config;
    m_PopulateEncounters = populateEncounters;
    m_Dungeon = DungeonFloor::Generate(seed, config);
    m_Scenario = Scenario::Organic;
    SetupDungeon();
}

void Arena::RerollDungeon()
{
    LoadDungeon(MixSeed(m_DungeonSeed, 0xA11CEu), m_DungeonConfig, m_PopulateEncounters);
}

void Arena::LoadScenario(Scenario scenario)
{
    if (m_PlayMode == PlayMode::Dungeon) {
        ApplyDungeonLoadout(scenario);
        return;
    }
    SetupOrganic();
    m_Scenario = scenario;
    m_Player.m_Inventory.Clear();
    m_Loot.Clear();
    m_ChestClosed = true;

    auto giveGear_ = [this](bool equip) {
        // Heavy armor is 40W, so geared scenarios wear an Expedition pack (capacity 60).
        m_Player.m_Inventory.WearBackpack(ExpeditionPack());
        const ItemId gear_[] = {ItemId::Sword, ItemId::Shield, ItemId::HeavyArmor};
        for (ItemId item_ : gear_) {
            m_Player.m_Inventory.AddToBackpack(item_);
            if (equip)
                m_Player.m_Inventory.EquipFromBackpack(item_);
        }
    };

    switch (scenario) {
    case Scenario::Organic:
        SetupOrganic();
        return;
    case Scenario::Light:
        // Almost nothing carried: gear sits on the floor so Light stays Light.
        m_Loot.Spawn(ItemId::Sword, {120.0f, 200.0f});
        m_Loot.Spawn(ItemId::Shield, {120.0f, 240.0f});
        m_Loot.Spawn(ItemId::HeavyArmor, {120.0f, 280.0f});
        break;
    case Scenario::HeavyArmor:
        giveGear_(true);
        break;
    case Scenario::Overloaded:
        giveGear_(true);
        m_ChestClosed = false;
        for (ItemId item_ : kChestLoot) {
            if (!m_Player.m_Inventory.AddToBackpack(item_))
                m_Player.m_Inventory.AddOtherCarried(item_);
        }
        break;
    case Scenario::Skirmisher:
        m_Player.m_Inventory.WearBackpack(LeatherPack());
        m_Player.m_Inventory.AddToBackpack(ItemId::Dagger);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::Dagger);
        m_Player.m_Inventory.AddToBackpack(ItemId::LightArmor);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::LightArmor);
        break;
    case Scenario::Adventurer:
        m_Player.m_Inventory.WearBackpack(ExpeditionPack());
        m_Player.m_Inventory.AddToBackpack(ItemId::Sword);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::Sword);
        m_Player.m_Inventory.AddToBackpack(ItemId::Shield);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::Shield);
        m_Player.m_Inventory.AddToBackpack(ItemId::MediumArmor);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::MediumArmor);
        break;
    case Scenario::Juggernaut:
        m_Player.m_Inventory.WearBackpack(ExpeditionPack());
        m_Player.m_Inventory.AddToBackpack(ItemId::Warhammer);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::Warhammer);
        m_Player.m_Inventory.AddToBackpack(ItemId::HeavyArmor);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::HeavyArmor);
        break;
    }

    if (!m_Player.m_Inventory.AddToBackpack(ItemId::Draught))
        m_Player.m_Inventory.AddOtherCarried(ItemId::Draught);
    m_Player.RefreshWeight();
    m_Player.m_Health = m_Player.m_MaxHealth;
    m_Player.m_Stamina = m_Player.m_MaxStamina;
    m_Player.m_Poise = m_Player.m_MaxPoise;
    m_Player.m_Combat = {};
    m_Player.m_Alive = true;
    m_InventoryOpen = false;
    m_InventoryTimeBank = 0.0f;
}

void Arena::SetupDungeon()
{
    m_Player = MakePlayer();
    m_Player.m_Body.Position = m_Dungeon.GetStartSpawn();
    m_Player.m_Body.Velocity = {};
    m_Gold = 0.0f;
    m_Player.RefreshWeight();
    RebuildFloorContents();
    NotePeakWeight();
}

void Arena::RebuildFloorContents()
{
    m_Loot.Clear();
    m_Enemies.clear();
    m_SimTick = 0;
    m_SimTime = 0.0f;
    m_Chests.clear();
    m_FloatingTexts.clear();
    m_Events.clear();
    ClearPerceptionWorld();
    m_ChestClosed = true;
    m_ChestPosition = {-1000.0f, -1000.0f};
    m_HitStop = 0.0f;
    m_Shake = 0.0f;
    m_QueuedSwap = false;
    m_SwapPending = false;
    m_SwapFrom = ItemId::None;
    m_InventoryOpen = false;
    m_InventoryTimeBank = 0.0f;
    m_OpenService = ServiceKind::None;
    m_DescentOpen = false;
    ResetFloorProgress();
    ClearBossState();
    CacheBossEntrance();
    PopulateDungeonFloor();
    PlaceSanctuaryServices();
    m_Merchant.Generate(m_DungeonSeed);
    if (m_Run.Status != RunStatus::Inactive)
        PlaceStaircase();
    else {
        m_StairsPresent = false;
        m_StairsUnlocked = false;
        m_StairPosition = {};
    }
}

void Arena::ResetFloorProgress()
{
    m_RoomStates.assign(m_Dungeon.GetRooms().size(), RoomState::Undiscovered);
    m_ClearRewardSpawned.assign(m_Dungeon.GetRooms().size(), 0);
}

void Arena::PopulateDungeonFloor()
{
    m_Enemies.clear();
    m_Chests.clear();
    m_Population = {};
    if (!m_PopulateEncounters) {
        DiscoverRoom(m_Dungeon.GetStartRoom());
        return;
    }
    m_Population = PopulateFloor(m_Dungeon);
    u32 nextId_ = 1;
    for (const EncounterSpawn& spawn_ : m_Population.Enemies) {
        Entity enemy_ = MakeEncounterEnemy(spawn_.Kind, spawn_.Position, ItemId::None);
        EquipCreatureGear(enemy_, spawn_.Weapon, spawn_.Offhand,
                          spawn_.ArmorItem.Empty() ? ItemInstance{spawn_.Armor} : spawn_.ArmorItem);
        enemy_.m_DeathLoot = spawn_.DeathLoot;
        enemy_.m_Id = nextId_++;
        enemy_.m_HomeRoom = spawn_.RoomId;
        enemy_.m_HomePosition = spawn_.Position;
        enemy_.m_Dormant = true;
        enemy_.m_AiState = EnemyAiState::Idle;
        InitEnemyAi(enemy_);
        m_Enemies.push_back(enemy_);
    }
    for (const LootSpawn& loot_ : m_Population.Loot) {
        if (loot_.ClearReward)
            continue;
        m_Loot.Spawn(loot_.Item.Empty() ? ItemInstance{loot_.Id} : loot_.Item, loot_.Position,
                     false);
    }
    m_Chests = m_Population.Chests;
    DiscoverRoom(m_Dungeon.GetStartRoom());
}

void Arena::ApplyDungeonLoadout(Scenario scenario)
{
    const u64 seed_ = m_DungeonSeed;
    const DungeonConfig config_ = m_DungeonConfig;
    LoadDungeon(seed_, config_, m_PopulateEncounters);
    m_Scenario = scenario;
    if (scenario == Scenario::Organic)
        return;
    m_Player.m_Inventory.Clear();

    switch (scenario) {
    case Scenario::Organic:
        return;
    case Scenario::Light:
    case Scenario::HeavyArmor:
    case Scenario::Overloaded:
        break;
    case Scenario::Skirmisher:
        m_Player.m_Inventory.WearBackpack(LeatherPack());
        m_Player.m_Inventory.AddToBackpack(ItemId::Dagger);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::Dagger);
        m_Player.m_Inventory.AddToBackpack(ItemId::LightArmor);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::LightArmor);
        break;
    case Scenario::Adventurer:
        m_Player.m_Inventory.WearBackpack(ExpeditionPack());
        m_Player.m_Inventory.AddToBackpack(ItemId::Sword);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::Sword);
        m_Player.m_Inventory.AddToBackpack(ItemId::Shield);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::Shield);
        m_Player.m_Inventory.AddToBackpack(ItemId::MediumArmor);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::MediumArmor);
        break;
    case Scenario::Juggernaut:
        m_Player.m_Inventory.WearBackpack(ExpeditionPack());
        m_Player.m_Inventory.AddToBackpack(ItemId::Warhammer);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::Warhammer);
        m_Player.m_Inventory.AddToBackpack(ItemId::HeavyArmor);
        m_Player.m_Inventory.EquipFromBackpack(ItemId::HeavyArmor);
        break;
    }

    if (!m_Player.m_Inventory.HasBackpack())
        m_Player.m_Inventory.WearBackpack(ExpeditionPack());
    if (!m_Player.m_Inventory.AddToBackpack(ItemId::Draught))
        m_Player.m_Inventory.AddOtherCarried(ItemId::Draught);
    m_Player.RefreshWeight();
    m_Player.m_Health = m_Player.m_MaxHealth;
    m_Player.m_Stamina = m_Player.m_MaxStamina;
    m_Player.m_Poise = m_Player.m_MaxPoise;
    m_Player.m_Combat = {};
    m_Player.m_Alive = true;
    m_Player.m_Body.Position = m_Dungeon.GetStartSpawn();
}

void Arena::SetupOrganic()
{
    m_PlayMode = PlayMode::Sandbox;
    m_Player = MakePlayer();
    m_Loot.Clear();
    m_Loot.Spawn(ItemId::Dagger, {96.0f, 168.0f});
    m_Loot.Spawn(ItemId::Sword, {128.0f, 168.0f});
    m_Loot.Spawn(ItemId::Axe, {146.0f, 148.0f});
    m_Loot.Spawn(ItemId::Warhammer, {192.0f, 168.0f});
    m_Loot.Spawn(ItemId::Shield, {118.0f, 200.0f});
    m_Loot.Spawn(ItemId::LightArmor, {96.0f, 248.0f});
    m_Loot.Spawn(ItemId::MediumArmor, {128.0f, 248.0f});
    m_Loot.Spawn(ItemId::HeavyArmor, {160.0f, 280.0f});
    m_Loot.Spawn(ItemId::CursedIdol, {200.0f, 300.0f});
    m_Loot.Spawn(ItemId::BloodCharm, {232.0f, 300.0f});
    m_Loot.Spawn(ItemId::GreedAmulet, {264.0f, 300.0f});

    DroppedBackpack pouch_{};
    pouch_.Dropped = true;
    pouch_.Spec = PouchPack();
    m_Loot.SpawnPack(pouch_, {96.0f, 340.0f});
    DroppedBackpack leather_{};
    leather_.Dropped = true;
    leather_.Spec = LeatherPack();
    m_Loot.SpawnPack(leather_, {136.0f, 340.0f});
    DroppedBackpack expedition_{};
    expedition_.Dropped = true;
    expedition_.Spec = EnchantPack(ExpeditionPack());
    m_Loot.SpawnPack(expedition_, {176.0f, 340.0f});
    DroppedBackpack iron_{};
    iron_.Dropped = true;
    iron_.Spec = IronboundPack();
    m_Loot.SpawnPack(iron_, {216.0f, 340.0f});

    m_FloatingTexts.clear();
    m_Events.clear();
    m_Chests.clear();
    m_Population = {};
    m_RoomStates.clear();
    m_ClearRewardSpawned.clear();
    m_ChestClosed = true;
    m_ChestPosition = {680.0f, 110.0f};
    m_HitStop = 0.0f;
    m_Shake = 0.0f;
    m_QueuedSwap = false;
    m_SwapPending = false;
    m_InventoryOpen = false;
    m_InventoryTimeBank = 0.0f;
    m_SwapFrom = ItemId::None;
    m_Gold = 0.0f;
    m_OpenService = ServiceKind::None;
    m_Merchant.Clear();
    m_MerchantPosition = {};
    m_SmelterPosition = {};
    SpawnEnemies();
}

void Arena::BeginWeaponSwap(ItemId incoming)
{
    if (incoming == ItemId::None || incoming == m_Player.m_Inventory.GetActiveWeapon())
        return;
    if (!TryStartSwap(m_Player.m_Combat, WeaponSwapTicks(incoming)))
        return;
    m_SwapPending = true;
    m_SwapFrom = m_Player.m_Inventory.GetActiveWeapon();
    m_QueuedSwap = false;
    PushEvent(SimEventKind::Drop, m_Player.m_Body.Position);
    PushText(m_Player.m_Body.Position, "SWAP", {0.75f, 0.85f, 1.0f, 1.0f});
}

void Arena::FinishWeaponSwap()
{
    if (!m_SwapPending)
        return;
    if (!m_Player.m_Inventory.SwapWeapons()) {
        AbortWeaponSwap();
        return;
    }
    m_SwapPending = false;
    m_SwapFrom = ItemId::None;
    m_Player.RefreshWeight();
}

void Arena::AbortWeaponSwap()
{
    if (!m_SwapPending)
        return;
    m_SwapPending = false;
    m_QueuedSwap = false;
    m_Player.m_Combat.SwapTicksLeft = 0;
    m_Player.m_Combat.SwapTime = 0.0f;
    if (m_Player.m_Combat.Phase == ActionPhase::Swap)
        m_Player.m_Combat.Phase = ActionPhase::Idle;
    // Original weapon stays equipped; the incoming weapon never became active.
    if (m_Player.m_Inventory.GetActiveWeapon() != m_SwapFrom && m_SwapFrom != ItemId::None)
        m_Player.m_Inventory.SwapWeapons();
    m_SwapFrom = ItemId::None;
}

void Arena::SpawnEnemies()
{
    m_Enemies.clear();
    m_Enemies.push_back(MakeSkeleton({520.0f, 170.0f}));
    m_Enemies.push_back(MakeSkeleton({560.0f, 330.0f}));
    m_Enemies.push_back(MakeGoblin({430.0f, 360.0f}));
    m_Enemies.push_back(MakeGoblin({620.0f, 250.0f}));
    for (usize i_ = 0; i_ < m_Enemies.size(); ++i_) {
        m_Enemies[i_].m_Id = static_cast<u32>(i_ + 1);
        m_Enemies[i_].m_HomePosition = m_Enemies[i_].m_Body.Position;
        InitEnemyAi(m_Enemies[i_]);
    }
}

void Arena::Step(f32 dt, const PlayerCommand& command)
{
    if (dt <= 0.0f)
        return;

    HandleMetaCommands(command);
    if (command.Reset || command.LoadLight || command.LoadHeavy || command.LoadOverloaded)
        return;

    // A finished run and the descent confirmation both hold the floor still.
    if (m_Run.Status == RunStatus::Deceased)
        return;
    if (m_DescentOpen)
        return;

    // Service panels freeze the whole simulation and discard this frame's dt.
    if (m_OpenService != ServiceKind::None)
        return;

    if (command.Interact && TryOpenNearbyService())
        return;
    if (command.Interact && TryOpenDescent())
        return;

    if (command.InventoryOpen)
        m_InventoryOpen = true;
    if (m_InventoryOpen) {
        m_InventoryTimeBank += dt * kInventoryTimeScale;
        if (m_InventoryTimeBank + 1.0e-6f < dt)
            return;
        m_InventoryTimeBank -= dt;
    } else {
        m_InventoryTimeBank = 0.0f;
    }

    if (m_Run.Status == RunStatus::Active)
        m_Run.Stats.SurvivalSeconds += dt;

    m_HitStop = Max(0.0f, m_HitStop - dt);
    m_Shake = Max(0.0f, m_Shake - dt * 2.4f);

    for (FloatingText& text_ : m_FloatingTexts) {
        text_.Life -= dt;
        text_.Position.y -= 18.0f * dt;
    }
    m_FloatingTexts.erase(
        std::remove_if(m_FloatingTexts.begin(), m_FloatingTexts.end(),
                       [](const FloatingText& text) { return text.Life <= 0.0f; }),
        m_FloatingTexts.end());

    if (m_HitStop > 0.0f)
        return;

    ++m_SimTick;
    m_SimTime += dt;
    ExpireNoiseEvents();
    HandleInventoryCommands(command);
    const Vec2 playerBefore_ = m_Player.m_Body.Position;
    std::vector<Vec2> enemyBefore_;
    enemyBefore_.reserve(m_Enemies.size());
    for (const Entity& enemy_ : m_Enemies)
        enemyBefore_.push_back(enemy_.m_Body.Position);
    UpdatePlayer(dt, command);
    UpdateEnemies(dt);
    if (m_Run.Status == RunStatus::Deceased)
        return;
    SeparateEntities();
    FinishMove(m_Player);
    for (Entity& enemy_ : m_Enemies) {
        FinishMove(enemy_);
        KeepEnemyOutOfSanctuary(enemy_);
    }
    UpdateBossChamber(playerBefore_, enemyBefore_);
    ConstrainLoot();
    RefreshAllWeights();
    UpdateFloorProgress();
    UpdateRoomLifecycle();
}

void Arena::HandleMetaCommands(const PlayerCommand& command)
{
    if (command.Reset) {
        Reset();
        return;
    }
    if (command.LoadLight)
        LoadScenario(Scenario::Skirmisher);
    else if (command.LoadHeavy)
        LoadScenario(Scenario::Adventurer);
    else if (command.LoadOverloaded)
        LoadScenario(Scenario::Juggernaut);
}

bool Arena::CanEditEquipment() const
{
    if (!m_Player.m_Alive)
        return false;
    const ActionPhase phase_ = m_Player.m_Combat.Phase;
    return phase_ != ActionPhase::Startup && phase_ != ActionPhase::Active &&
           phase_ != ActionPhase::Recovery && phase_ != ActionPhase::Dodge &&
           phase_ != ActionPhase::Stagger && phase_ != ActionPhase::Swap;
}

void Arena::SetInventoryOpen(bool open)
{
    m_InventoryOpen = open && m_Player.m_Alive;
    if (!m_InventoryOpen)
        m_InventoryTimeBank = 0.0f;
}

bool Arena::TryInventoryEquip(ItemId item)
{
    return TryInventoryEquip(ItemInstance{item});
}

bool Arena::TryInventoryEquip(ItemInstance item)
{
    if (!m_InventoryOpen || !CanEditEquipment())
        return false;
    if (!m_Player.m_Inventory.EquipFromBackpack(item))
        return false;
    m_Player.RefreshWeight();
    return true;
}

bool Arena::TryInventoryUnequip(EquipSlot slot)
{
    if (!m_InventoryOpen || !CanEditEquipment())
        return false;
    if (!m_Player.m_Inventory.Unequip(slot))
        return false;
    m_Player.RefreshWeight();
    return true;
}

bool Arena::TryInventoryTransfer(ItemId item)
{
    return TryInventoryTransfer(ItemInstance{item});
}

bool Arena::TryInventoryTransfer(ItemInstance item)
{
    if (!m_InventoryOpen || !CanEditEquipment())
        return false;
    if (!m_Player.m_Inventory.TransferItem(item))
        return false;
    m_Player.RefreshWeight();
    return true;
}

bool Arena::TryInventoryDrop(ItemId item)
{
    return TryInventoryDrop(ItemInstance{item});
}

bool Arena::TryInventoryDrop(ItemInstance item)
{
    if (!m_InventoryOpen || !CanEditEquipment())
        return false;
    const ItemInstance dropped_ = m_Player.m_Inventory.DropItem(item);
    if (dropped_.Empty())
        return false;
    Vec2 dropAt_ = m_Player.m_Body.Position + m_Player.m_Body.Facing * 22.0f;
    if (m_PlayMode == PlayMode::Dungeon)
        dropAt_ = m_Dungeon.ClampPoint(dropAt_, 8.0f);
    m_Loot.Spawn(dropped_, dropAt_, m_PlayMode == PlayMode::Dungeon);
    PushEvent(SimEventKind::Drop, m_Player.m_Body.Position);
    PushText(m_Player.m_Body.Position, "DROP", {0.95f, 0.82f, 0.35f, 1.0f});
    m_Player.RefreshWeight();
    return true;
}

StatPreview Arena::PreviewCurrentStats() const
{
    return CaptureStatPreview(PreviewInventoryCopy(m_Player));
}

StatPreview Arena::PreviewEquip(ItemId item) const
{
    return PreviewEquip(ItemInstance{item});
}

StatPreview Arena::PreviewEquip(ItemInstance item) const
{
    Entity preview_ = PreviewInventoryCopy(m_Player);
    preview_.m_Inventory.EquipFromBackpack(item);
    preview_.RefreshWeight();
    return CaptureStatPreview(preview_);
}

StatPreview Arena::PreviewUnequip(EquipSlot slot) const
{
    Entity preview_ = PreviewInventoryCopy(m_Player);
    preview_.m_Inventory.Unequip(slot);
    preview_.RefreshWeight();
    return CaptureStatPreview(preview_);
}

StatPreview Arena::PreviewPickup(ItemInstance item) const
{
    Entity preview_ = PreviewInventoryCopy(m_Player);
    if (!preview_.m_Inventory.AddCarried(item))
        preview_.m_Inventory.AddOtherCarried(item);
    preview_.RefreshWeight();
    return CaptureStatPreview(preview_);
}

f32 Arena::DiscardWeightToAvoidOverloaded(f32 afterWeight, f32 capacity) const
{
    if (capacity <= 0.0f)
        return 0.0f;
    const f32 limit_ = capacity * (kHeavyMaxPercent / 100.0f);
    if (afterWeight <= limit_)
        return 0.0f;
    return afterWeight - limit_;
}

bool Arena::CanAccessWornBackpackContents() const
{
    return m_Player.m_Inventory.CanAccessBackpackContents();
}

void Arena::HandleInventoryCommands(const PlayerCommand& command)
{
    if (!m_Player.m_Alive)
        return;
    if (m_InventoryOpen)
        return;
    if (command.ToggleSword)
        m_Player.m_Inventory.ToggleGear(ItemId::Sword);
    if (command.ToggleShield)
        m_Player.m_Inventory.ToggleGear(ItemId::Shield);
    if (command.ToggleArmor)
        m_Player.m_Inventory.ToggleGear(ItemId::HeavyArmor);
    const bool swapPressed_ =
        command.SwapWeapon || command.SelectPrimary || command.SelectSecondary;
    if (swapPressed_ && !m_SwapPending) {
        const bool onPrimary_ =
            m_Player.m_Inventory.GetActiveWeapon() == m_Player.m_Inventory.GetPrimaryWeapon();
        const ItemId incoming_ =
            command.SelectPrimary
                ? m_Player.m_Inventory.GetPrimaryWeapon()
                : (command.SelectSecondary || onPrimary_ ? m_Player.m_Inventory.GetSecondaryWeapon()
                                                         : m_Player.m_Inventory.GetPrimaryWeapon());
        const bool emptyOrSame_ =
            incoming_ == ItemId::None || incoming_ == m_Player.m_Inventory.GetActiveWeapon();
        if (!emptyOrSame_) {
            if (m_Player.m_Combat.Phase == ActionPhase::Idle)
                BeginWeaponSwap(incoming_);
            else if (m_Player.m_Combat.Phase == ActionPhase::Recovery)
                m_QueuedSwap = true; // never cancels recovery; runs after it completes
        }
    } else if (m_QueuedSwap && m_Player.m_Combat.Phase == ActionPhase::Idle && !m_SwapPending) {
        const ItemId incoming_ =
            m_Player.m_Inventory.GetActiveWeapon() == m_Player.m_Inventory.GetPrimaryWeapon()
                ? m_Player.m_Inventory.GetSecondaryWeapon()
                : m_Player.m_Inventory.GetPrimaryWeapon();
        m_QueuedSwap = false;
        if (incoming_ != ItemId::None)
            BeginWeaponSwap(incoming_);
    }
    if (command.Drop) {
        const ItemInstance dropped_ = m_Player.m_Inventory.DropLast();
        if (!dropped_.Empty()) {
            Vec2 dropAt_ = m_Player.m_Body.Position + m_Player.m_Body.Facing * 22.0f;
            if (m_PlayMode == PlayMode::Dungeon)
                dropAt_ = m_Dungeon.ClampPoint(dropAt_, 8.0f);
            m_Loot.Spawn(dropped_, dropAt_, m_PlayMode == PlayMode::Dungeon);
            PushEvent(SimEventKind::Drop, m_Player.m_Body.Position);
            PushText(m_Player.m_Body.Position, "DROP", {0.95f, 0.82f, 0.35f, 1.0f});
        }
    }
    if (command.DesperateEscape) {
        const DroppedBackpack dropped_ = m_Player.m_Inventory.DropBackpack();
        if (dropped_.Dropped) {
            Vec2 packAt_ = m_Player.m_Body.Position;
            if (m_PlayMode == PlayMode::Dungeon)
                packAt_ = m_Dungeon.ClampPoint(packAt_, 10.0f);
            m_Loot.SpawnPack(dropped_, packAt_, true);
            PushEvent(SimEventKind::Drop, m_Player.m_Body.Position);
            EmitNoise(NoiseCategory::BackpackDropped, packAt_, m_Player.m_Id);
            PushText(m_Player.m_Body.Position, "ESCAPE", {0.45f, 0.95f, 0.70f, 1.0f});
        }
    }
    if (command.Interact) {
        if (!TryOpenNearbyService())
            TryLootNearby();
    }
    if (command.UseConsumable) {
        const ItemId used_ = m_Player.m_Inventory.ConsumeFirst();
        if (used_ != ItemId::None) {
            const ItemDef& def_ = GetItem(used_);
            m_Player.m_Health = Emerald::Min(m_Player.m_MaxHealth, m_Player.m_Health + def_.Heal);
            m_Player.m_Stamina =
                Emerald::Min(m_Player.m_MaxStamina, m_Player.m_Stamina + def_.StaminaRestore);
            RefreshExhaustion(m_Player.m_Combat, m_Player.m_Stamina);
            PushEvent(SimEventKind::Loot, m_Player.m_Body.Position);
            PushText(m_Player.m_Body.Position, "DRAUGHT", {0.45f, 0.90f, 0.55f, 1.0f});
        }
    }
    m_Player.RefreshWeight();
}

void Arena::UpdatePlayer(f32 dt, const PlayerCommand& command)
{
    TickCombatTimers(m_Player.m_Combat, dt, m_Player.m_Poise, m_Player.m_MaxPoise, 8.0f);
    if (!m_Player.m_Alive)
        return;

    const WeightStats& stats_ = m_Player.Stats();
    RegenStamina(m_Player.m_Combat, m_Player.m_Stamina, m_Player.m_MaxStamina, dt, stats_,
                 m_Player.m_Combat.Blocking, m_Player.m_Combat.Phase);

    PlayerCommand play_ = command;
    if (m_InventoryOpen) {
        play_.Move = {};
        play_.LightAttack = false;
        play_.HeavyAttack = false;
        play_.Dodge = false;
        play_.Block = false;
        play_.SwapWeapon = false;
        play_.SelectPrimary = false;
        play_.SelectSecondary = false;
    }

    const bool canAct_ = CanStartAttack(m_Player.m_Combat);
    m_Player.m_Combat.Blocking = play_.Block && CanBlockCancel(m_Player.m_Combat);

    if (m_SwapPending && m_Player.m_Combat.Phase == ActionPhase::Stagger)
        AbortWeaponSwap();
    if (m_SwapPending && m_Player.m_Combat.Phase == ActionPhase::Idle)
        FinishWeaponSwap();

    if (play_.Dodge && CanDodgeCancel(m_Player.m_Combat)) {
        if (TryStartDodge(m_Player.m_Combat, m_Player.m_Stamina, m_Player.m_Body.Facing,
                          m_Player.m_Body.Velocity, play_.Move, stats_)) {
            if (m_SwapPending)
                AbortWeaponSwap();
            PushEvent(stats_.DodgeIsBrace ? SimEventKind::Brace : SimEventKind::Dodge,
                      m_Player.m_Body.Position);
            if (!stats_.DodgeIsBrace)
                EmitNoise(NoiseCategory::Dodge, m_Player.m_Body.Position, m_Player.m_Id);
        }
    } else if (canAct_ && !m_Player.m_Combat.Blocking && play_.HeavyAttack) {
        if (TryStartAttack(m_Player.m_Combat, m_Player.m_Stamina, m_Player.HeavyAttack(), stats_,
                           m_Player.m_AttackTimingMultiplier)) {
            m_Player.m_Body.Velocity +=
                m_Player.m_Body.Facing * m_Player.m_Combat.CurrentAttack.LungeImpulse;
            PushEvent(SimEventKind::Swing, m_Player.m_Body.Position);
            EmitNoise(NoiseCategory::HeavyAttack, m_Player.m_Body.Position, m_Player.m_Id);
        }
    } else if (canAct_ && !m_Player.m_Combat.Blocking && play_.LightAttack) {
        if (TryStartAttack(m_Player.m_Combat, m_Player.m_Stamina, m_Player.LightAttack(), stats_,
                           m_Player.m_AttackTimingMultiplier)) {
            m_Player.m_Body.Velocity +=
                m_Player.m_Body.Facing * m_Player.m_Combat.CurrentAttack.LungeImpulse;
            PushEvent(SimEventKind::Swing, m_Player.m_Body.Position);
            EmitNoise(NoiseCategory::LightAttack, m_Player.m_Body.Position, m_Player.m_Id);
        }
    }

    AdvanceCombat(m_Player.m_Combat, dt);
    if (m_Player.m_Combat.Phase == ActionPhase::Active) {
        struct Candidate {
            usize Index = 0;
            f32 Angle = 0.0f;
            f32 Distance = 0.0f;
            u32 Id = 0;
        };
        const AttackDef& attack_ = m_Player.m_Combat.CurrentAttack;
        const Hitbox hitbox_ =
            MakeHitbox(m_Player.m_Body.Position, m_Player.m_Body.Facing, attack_);
        std::vector<Candidate> candidates_;
        for (usize i_ = 0; i_ < m_Enemies.size(); ++i_) {
            Entity& enemy_ = m_Enemies[i_];
            if (!enemy_.m_Alive || AlreadyHitTarget(m_Player.m_Combat, enemy_.m_Id))
                continue;
            if (!HitboxHits(hitbox_, enemy_.m_Body.Position, enemy_.m_Body.Radius))
                continue;
            Candidate candidate_{};
            candidate_.Index = i_;
            candidate_.Angle = HitAngularDeviation(hitbox_, enemy_.m_Body.Position);
            candidate_.Distance = Distance(m_Player.m_Body.Position, enemy_.m_Body.Position);
            candidate_.Id = enemy_.m_Id;
            candidates_.push_back(candidate_);
        }
        std::sort(candidates_.begin(), candidates_.end(),
                  [](const Candidate& a, const Candidate& b) {
                      if (a.Angle != b.Angle)
                          return a.Angle < b.Angle;
                      if (a.Distance != b.Distance)
                          return a.Distance < b.Distance;
                      return a.Id < b.Id;
                  });
        for (const Candidate& candidate_ : candidates_) {
            if (attack_.MaxTargets > 0 &&
                m_Player.m_Combat.HitTargets.size() >= static_cast<usize>(attack_.MaxTargets))
                break;
            ResolveAttack(m_Player, m_Enemies[candidate_.Index]);
        }
    }

    Vec2 wish_ = ClampWish(play_.Move);
    if (m_Player.m_Combat.Phase == ActionPhase::Idle) {
        if (play_.HasAim && LengthSquared(play_.Aim) > 0.01f)
            m_Player.m_Body.Facing = Normalize(play_.Aim);
        else if (LengthSquared(wish_) > 0.01f)
            m_Player.m_Body.Facing = Normalize(wish_);
    }
    if (m_Player.m_Combat.Blocking)
        wish_ *= 0.45f;
    if (m_Player.m_Combat.Phase == ActionPhase::Startup ||
        m_Player.m_Combat.Phase == ActionPhase::Active ||
        m_Player.m_Combat.Phase == ActionPhase::Recovery)
        wish_ *= m_Player.m_Combat.CurrentAttack.MoveMul;
    if (m_Player.m_Combat.Phase == ActionPhase::Dodge ||
        m_Player.m_Combat.Phase == ActionPhase::Brace ||
        m_Player.m_Combat.Phase == ActionPhase::Stagger)
        wish_ = {};

    MoveEntity(m_Player, dt, wish_);
}

void Arena::UpdateEnemies(f32 dt)
{
    for (Entity& enemy_ : m_Enemies) {
        if (enemy_.m_Kind == EntityKind::Warden)
            UpdateWarden(dt, enemy_);
        else
            UpdateEnemy(dt, enemy_);
    }
}

void Arena::UpdateEnemy(f32 dt, Entity& enemy)
{
    if (m_PlayMode == PlayMode::Dungeon) {
        UpdateDungeonEnemy(dt, enemy);
        return;
    }

    TickCombatTimers(enemy.m_Combat, dt, enemy.m_Poise, enemy.m_MaxPoise, 6.0f);
    if (!enemy.m_Alive) {
        enemy.m_Ai.Board.Alive = false;
        enemy.m_AiState = EnemyAiState::Idle;
        return;
    }

    enemy.RefreshWeight();
    const WeightStats& stats_ = enemy.Stats();
    RegenStamina(enemy.m_Combat, enemy.m_Stamina, enemy.m_MaxStamina, dt, stats_, false,
                 enemy.m_Combat.Phase);

    PerceiveEnemy(enemy, true);
    UpdateGreed(enemy);
    Vec2 toPlayer_ = m_Player.m_Body.Position - enemy.m_Body.Position;
    if (Length(toPlayer_) > 0.001f && enemy.m_Combat.Phase == ActionPhase::Idle)
        enemy.m_Body.Facing = Normalize(toPlayer_);
    PerceiveEnemy(enemy, true);
    DecideEnemy(enemy, enemy.m_Ai.NeedsImmediateDecision);

    const bool canAct_ = enemy.m_Combat.Phase == ActionPhase::Idle && m_Player.m_Alive &&
                         enemy.m_AiState != EnemyAiState::Recovery;
    const bool holdFire_ =
        (enemy.m_AiState == EnemyAiState::Retreat && !enemy.m_Ai.RetreatCornered) ||
        enemy.m_AiState == EnemyAiState::Scavenge ||
        (enemy.m_Ai.ReengageCooldownRemaining > 0.0f && !enemy.m_Ai.RetreatCornered);
    if (canAct_ && !holdFire_ && enemy.m_Ai.SelectedAttackIndex >= 0 &&
        enemy.m_Ai.AttackCandidates[enemy.m_Ai.SelectedAttackIndex].Eligible) {
        const AttackDef& swing_ =
            GetAttack(enemy.m_Ai.AttackCandidates[enemy.m_Ai.SelectedAttackIndex].Attack);
        const f32 cooldown_ = enemy.m_Kind == EntityKind::Skeleton ? 0.85f : 0.55f;
        if (!TryCommitEnemyAttack(enemy, swing_, cooldown_))
            enemy.m_Ai.NeedsImmediateDecision = true;
    }

    AdvanceCombat(enemy.m_Combat, dt);
    if (enemy.m_Combat.Phase == ActionPhase::Active)
        ResolveAttack(enemy, m_Player);
    if (m_Run.Status == RunStatus::Deceased)
        return;

    ExecuteSandboxBehavior(dt, enemy);
}

void Arena::UpdateGreed(Entity& enemy)
{
    if (!enemy.m_Greed.SeeksLoot || enemy.m_Combat.Phase != ActionPhase::Idle)
        return;

    if (!enemy.m_Ai.Memory.HasRememberedLoot && enemy.m_AiState != EnemyAiState::Scavenge)
        return;

    GroundItem* nearestItem_ =
        m_Loot.FindNearest(enemy.m_Body.Position, enemy.m_Body.Radius + enemy.m_Greed.PickupRange,
                           enemy.m_Greed.MinGreedValue);
    GroundPack* nearestPack_ = m_Loot.FindNearestPack(
        enemy.m_Body.Position, enemy.m_Body.Radius + enemy.m_Greed.PickupRange,
        enemy.m_Greed.MinGreedValue);
    if (enemy.m_Ai.Memory.HasRememberedLoot) {
        const f32 rememberedDist_ =
            Distance(enemy.m_Body.Position, enemy.m_Ai.Memory.RememberedLoot);
        if (rememberedDist_ > enemy.m_Body.Radius + enemy.m_Greed.PickupRange + 8.0f &&
            nearestItem_ == nullptr && nearestPack_ == nullptr) {
            if (Distance(enemy.m_Body.Position, m_Player.m_Body.Position) >
                    enemy.m_Greed.CautionPlayerRange &&
                enemy.m_Ai.Board.Awareness == AwarenessState::Unaware)
                enemy.m_Body.Facing =
                    SafeFacing(enemy.m_Ai.Memory.RememberedLoot - enemy.m_Body.Position);
            return;
        }
    }
    const f32 itemDist_ =
        nearestItem_ != nullptr ? Distance(enemy.m_Body.Position, nearestItem_->Position) : 1.0e9f;
    const f32 packDist_ =
        nearestPack_ != nullptr ? Distance(enemy.m_Body.Position, nearestPack_->Position) : 1.0e9f;
    if (nearestItem_ == nullptr && nearestPack_ == nullptr)
        return;

    const bool takePack_ = nearestPack_ != nullptr && packDist_ <= itemDist_;
    const Emerald::Vec2 lootPos_ = takePack_ ? nearestPack_->Position : nearestItem_->Position;
    const f32 lootDist_ = takePack_ ? packDist_ : itemDist_;
    if (lootDist_ <= enemy.m_Body.Radius + enemy.m_Greed.PickupRange) {
        if (takePack_) {
            // 1 detect pack, 2 capacity check, 3 select best item, 4 take it, 5 refresh weight.
            const ThiefKind thief_ =
                enemy.m_Kind == EntityKind::Rat ? ThiefKind::Rat : ThiefKind::Goblin;
            const ItemInstance stolen_ = m_Loot.StealBestFromPack(enemy.m_Inventory, *nearestPack_,
                                                                  enemy.CarryCapacity(), thief_);
            if (!stolen_.Empty()) {
                RememberStolenItem(enemy, stolen_, nearestPack_->PlayerOwned);
                enemy.RefreshWeight();
                enemy.m_HasFleeTarget = false;
                enemy.m_Ai.NeedsImmediateDecision = true;
                PushEvent(SimEventKind::Pickup, enemy.m_Body.Position, InstanceWeight(stolen_));
                PushText(enemy.m_Body.Position, "STEAL", {0.55f, 0.90f, 0.40f, 1.0f});
            }
        } else if (enemy.CanCarry(InstanceWeight(nearestItem_->Item)) &&
                   m_Loot.TryPickupOne(enemy.m_Inventory, *nearestItem_)) {
            RememberStolenItem(enemy, nearestItem_->Item, nearestItem_->PlayerOwned);
            enemy.RefreshWeight();
            enemy.m_HasFleeTarget = false;
            enemy.m_Ai.NeedsImmediateDecision = true;
            PushEvent(SimEventKind::Pickup, enemy.m_Body.Position,
                      InstanceWeight(nearestItem_->Item));
            PushText(enemy.m_Body.Position, "STEAL", {0.55f, 0.90f, 0.40f, 1.0f});
        }
        return;
    }

    if (enemy.m_Ai.Board.Awareness == AwarenessState::Unaware)
        enemy.m_Body.Facing = SafeFacing(lootPos_ - enemy.m_Body.Position);
}

void Arena::ResolveAttack(Entity& attacker, Entity& defender)
{
    if (!defender.m_Alive)
        return;
    if (AlreadyHitTarget(attacker.m_Combat, defender.m_Id))
        return;
    const AttackDef& attack_ = attacker.m_Combat.CurrentAttack;
    if (attack_.MaxTargets > 0 &&
        attacker.m_Combat.HitTargets.size() >= static_cast<usize>(attack_.MaxTargets))
        return;
    const Hitbox hitbox_ = MakeHitbox(attacker.m_Body.Position, attacker.m_Body.Facing, attack_);
    if (!HitboxHits(hitbox_, defender.m_Body.Position, defender.m_Body.Radius))
        return;
    if (AttackCrossesSanctuary(attacker, defender))
        return;
    if (AttackCrossesBossGate(attacker.m_Body.Position, attacker.m_Body.Radius,
                              defender.m_Body.Position, defender.m_Body.Radius))
        return;
    ApplyAttackHit(attacker, defender, attack_);
    RememberHitTarget(attacker.m_Combat, defender.m_Id);
    attacker.m_Combat.AttackConnected = true;
}

void Arena::ApplyAttackHit(Entity& attacker, Entity& defender, const AttackDef& attack)
{
    const f32 damage_ = attack.Damage + attacker.m_Inventory.DamageBonus();
    const f32 knock_ = attack.Knockback;
    const f32 poise_ = attack.Stagger;
    const HitOutcome outcome_ =
        ApplyHit(defender.m_Combat, defender.m_Health, defender.m_Stamina, defender.m_Poise,
                 defender.m_MaxPoise, defender.m_Body.Velocity, defender.m_Body.Position,
                 defender.m_Body.Facing, attacker.m_Body.Position, damage_, knock_, poise_,
                 defender.m_StaggerResist, defender.Stats(), defender.m_Inventory, attack.Heavy,
                 attack.GuardBreak, attack.GuardStaminaMult);
    if (!outcome_.Landed)
        return;

    if (outcome_.Killed)
        defender.m_Alive = false;
    if (defender.m_Kind == EntityKind::Player) {
        m_InventoryOpen = false;
        m_InventoryTimeBank = 0.0f;
    }

    if (attack.Heavy)
        m_HitStop = kHeavyHitStopSeconds;
    else
        m_HitStop = Max(m_HitStop, kLightHitStopSeconds);
    m_Shake = attack.Heavy ? 0.55f : 0.28f;
    if (outcome_.Blocked)
        PushEvent(SimEventKind::Block, defender.m_Body.Position, outcome_.Damage);
    PushEvent(defender.m_Kind == EntityKind::Player ? SimEventKind::Hurt : SimEventKind::Hit,
              defender.m_Body.Position, outcome_.Damage);
    EmitNoise(NoiseCategory::WeaponImpact, defender.m_Body.Position,
              attacker.m_Kind == EntityKind::Player ? m_Player.m_Id : attacker.m_Id);
    if (outcome_.Blocked && outcome_.Staggered)
        EmitNoise(NoiseCategory::GuardBreak, defender.m_Body.Position, defender.m_Id);
    if (defender.m_Kind != EntityKind::Player)
        NoteEnemyDamaged(defender, outcome_.Damage);
    if (outcome_.Staggered) {
        if (defender.m_Kind == EntityKind::Player && m_SwapPending)
            AbortWeaponSwap();
        PushEvent(SimEventKind::Stagger, defender.m_Body.Position,
                  defender.m_Combat.HeavyStagger ? 2.0f : 1.0f);
    }
    PushText(defender.m_Body.Position + Vec2(0.0f, -16.0f),
             outcome_.Blocked ? "BLOCK" : std::to_string(static_cast<int>(outcome_.Damage + 0.5f)),
             outcome_.Blocked ? Vec4{0.55f, 0.80f, 1.0f, 1.0f} : Vec4{1.0f, 0.85f, 0.35f, 1.0f});

    if (outcome_.Killed) {
        if (defender.m_Kind == EntityKind::Warden) {
            ResolveWardenDefeat(defender);
        } else if (defender.m_Kind == EntityKind::Player && m_Run.Status == RunStatus::Active) {
            // No corpse and no recoverable pack. The summary is the end of the run.
            PushEvent(SimEventKind::Death, defender.m_Body.Position);
            EndActiveRun();
        } else {
            PushEvent(SimEventKind::Death, defender.m_Body.Position);
            DropEntityLoot(defender);
            if (defender.m_Kind != EntityKind::Player)
                NoteEnemyDefeat();
        }
    } else if (defender.m_Kind == EntityKind::Warden) {
        QueueWardenSheds(defender);
    }
}

void Arena::MoveEntity(Entity& entity, f32 dt, Vec2 wish)
{
    if (!entity.m_Alive)
        return;
    if (entity.m_Combat.Phase == ActionPhase::Dodge) {
        IntegrateDodge(entity.m_Body, dt);
        return;
    }

    WeightStats stats_ = entity.Stats();
    if (entity.m_Combat.Phase == ActionPhase::Stagger)
        stats_.MoveSpeedMul *= 0.15f;
    AccelerateBody(entity.m_Body, dt, wish, stats_, entity.m_SpeedScale);
}

void Arena::SeparateEntities()
{
    for (Entity& enemy_ : m_Enemies) {
        if (enemy_.m_Alive && m_Player.m_Alive)
            SeparateBodies(m_Player.m_Body, enemy_.m_Body);
    }
    for (usize i_ = 0; i_ < m_Enemies.size(); ++i_) {
        for (usize j_ = i_ + 1; j_ < m_Enemies.size(); ++j_) {
            if (m_Enemies[i_].m_Alive && m_Enemies[j_].m_Alive)
                SeparateBodies(m_Enemies[i_].m_Body, m_Enemies[j_].m_Body);
        }
    }
}

void Arena::FinishMove(Entity& entity)
{
    if (!entity.m_Alive)
        return;
    if (m_PlayMode == PlayMode::Dungeon)
        m_Dungeon.ResolveBody(entity.m_Body);
    else
        ResolveBodyWalls(entity.m_Body);
}

void Arena::ConstrainLoot()
{
    if (m_PlayMode != PlayMode::Dungeon)
        return;
    auto clamp_ = [](Vec2 position, f32 radius, void* context) {
        const DungeonFloor* floor_ = static_cast<const DungeonFloor*>(context);
        return floor_->ClampPoint(position, radius);
    };
    m_Loot.ClampPositions(clamp_, &m_Dungeon, 8.0f);
}

Emerald::Vec2 Arena::GetWorldSize() const
{
    if (m_PlayMode == PlayMode::Dungeon)
        return m_Dungeon.WorldSize();
    return {kArenaWidth, kArenaHeight};
}

i32 Arena::FindRoomAt(Vec2 position) const
{
    if (m_PlayMode != PlayMode::Dungeon)
        return -1;
    return m_Dungeon.FindRoomAt(position);
}

bool Arena::IsWalkable(Vec2 position) const
{
    if (m_PlayMode != PlayMode::Dungeon) {
        const Emerald::Aabb bounds_ = PlayableBounds();
        return position.x >= bounds_.Min.x && position.y >= bounds_.Min.y &&
               position.x <= bounds_.Max.x && position.y <= bounds_.Max.y;
    }
    return m_Dungeon.IsWalkable(position);
}

void Arena::RefreshAllWeights()
{
    m_Player.RefreshWeight();
    for (Entity& enemy_ : m_Enemies)
        enemy_.RefreshWeight();
    NotePeakWeight();
}

bool Arena::IsArenaClear() const
{
    if (m_PlayMode == PlayMode::Dungeon)
        return false;
    return LivingEnemyCount() == 0;
}

void Arena::DebugSetPlayerPosition(Vec2 position)
{
    m_Player.m_Body.Position = position;
    if (m_PlayMode == PlayMode::Dungeon)
        m_Dungeon.ResolveBody(m_Player.m_Body);
}

void Arena::DebugSetEnemyPosition(usize index, Vec2 position)
{
    if (Entity* enemy_ = DebugEnemy(index))
        enemy_->m_Body.Position = position;
}

void Arena::DebugSetPlayerFacing(Vec2 facing)
{
    m_Player.m_Body.Facing = SafeFacing(facing);
}

void Arena::DebugHurtPlayer(f32 damage, Vec2 from)
{
    const HitOutcome outcome_ =
        ApplyHit(m_Player.m_Combat, m_Player.m_Health, m_Player.m_Stamina, m_Player.m_Poise,
                 m_Player.m_MaxPoise, m_Player.m_Body.Velocity, m_Player.m_Body.Position,
                 m_Player.m_Body.Facing, from, damage, 80.0f, 8.0f, m_Player.m_StaggerResist,
                 m_Player.Stats(), m_Player.m_Inventory, false);
    if (outcome_.Killed) {
        m_Player.m_Alive = false;
        if (m_Run.Status == RunStatus::Active)
            EndActiveRun();
    }
    if (outcome_.Landed) {
        m_InventoryOpen = false;
        m_InventoryTimeBank = 0.0f;
    }
}

bool Arena::DebugForcePlayerHit(usize enemyIndex)
{
    Entity* enemy_ = DebugEnemy(enemyIndex);
    if (enemy_ == nullptr || !enemy_->m_Alive)
        return false;
    m_Player.m_Body.Facing = SafeFacing(enemy_->m_Body.Position - m_Player.m_Body.Position);
    m_Player.m_Combat.CurrentAttack =
        ScaleAttack(m_Player.LightAttack(), m_Player.Stats(), m_Player.m_AttackTimingMultiplier);
    m_Player.m_Combat.HeavyAttack = false;
    m_Player.m_Combat.Phase = ActionPhase::Active;
    m_Player.m_Combat.AttackConnected = false;
    m_Player.m_Combat.HitTargets.clear();
    const f32 before_ = enemy_->m_Health;
    ResolveAttack(m_Player, *enemy_);
    return enemy_->m_Health < before_;
}

void Arena::DebugGivePlayerItem(ItemId item)
{
    const CarryObserver watch_(*this);
    if (!m_Player.m_Inventory.AddCarried(item))
        m_Player.m_Inventory.AddOtherCarried(item);
    m_Player.RefreshWeight();
}

void Arena::DebugGivePlayerItem(ItemInstance item)
{
    const CarryObserver watch_(*this);
    if (!m_Player.m_Inventory.AddCarried(item))
        m_Player.m_Inventory.AddOtherCarried(item);
    m_Player.RefreshWeight();
}

void Arena::DebugEquipPlayerItem(ItemId item)
{
    const CarryObserver watch_(*this);
    if (!m_Player.m_Inventory.AddCarried(item))
        m_Player.m_Inventory.AddOtherCarried(item);
    m_Player.m_Inventory.EquipFromBackpack(item);
    m_Player.RefreshWeight();
}

void Arena::DebugEquipPlayerItem(ItemInstance item)
{
    const CarryObserver watch_(*this);
    if (!m_Player.m_Inventory.AddCarried(item))
        m_Player.m_Inventory.AddOtherCarried(item);
    m_Player.m_Inventory.EquipFromBackpack(item);
    m_Player.RefreshWeight();
}

void Arena::DebugSetPlayerStamina(f32 stamina)
{
    m_Player.m_Stamina = Emerald::Clamp(stamina, 0.0f, m_Player.m_MaxStamina);
    RefreshExhaustion(m_Player.m_Combat, m_Player.m_Stamina);
    if (m_Player.m_Stamina <= 0.0f)
        m_Player.m_Combat.StaminaRegenDelay = kStaminaRegenDelaySeconds;
}

void Arena::DebugSetGold(f32 gold)
{
    m_Gold = Max(0.0f, gold);
    if (m_Run.Status == RunStatus::Active)
        m_Run.Stats.GoldRemaining = m_Gold;
}

void Arena::DebugSetPlayerHealth(f32 health)
{
    m_Player.m_Health = Emerald::Clamp(health, 0.0f, m_Player.m_MaxHealth);
    m_Player.m_Alive = m_Player.m_Health > 0.0f;
    if (m_Player.m_Health <= 0.0f && m_Run.Status == RunStatus::Active)
        EndActiveRun();
    else if (m_Run.Status == RunStatus::Deceased)
        m_Player.m_Alive = false;
}

void Arena::SpawnGroundItem(ItemId item, Vec2 position)
{
    SpawnGroundItem(ItemInstance{item}, position);
}

void Arena::SpawnGroundItem(ItemInstance item, Vec2 position)
{
    if (m_PlayMode == PlayMode::Dungeon)
        position = m_Dungeon.ClampPoint(position, 8.0f);
    m_Loot.Spawn(item, position);
}

void Arena::SpawnGroundPack(const DroppedBackpack& pack, Vec2 position)
{
    if (m_PlayMode == PlayMode::Dungeon)
        position = m_Dungeon.ClampPoint(position, 10.0f);
    m_Loot.SpawnPack(pack, position);
}

usize Arena::DebugSpawnRat(Vec2 position)
{
    Entity rat_ = MakeRat(position);
    rat_.m_Id = static_cast<u32>(m_Enemies.size() + 1);
    rat_.m_HomeRoom = FindRoomAt(position);
    rat_.m_HomePosition = position;
    rat_.m_Dormant = false;
    InitEnemyAi(rat_);
    m_Enemies.push_back(rat_);
    return m_Enemies.size() - 1;
}

usize Arena::DebugSpawnGoblin(Vec2 position)
{
    Entity goblin_ = MakeGoblin(position);
    goblin_.m_Id = static_cast<u32>(m_Enemies.size() + 1);
    goblin_.m_HomeRoom = FindRoomAt(position);
    goblin_.m_HomePosition = position;
    goblin_.m_Dormant = false;
    InitEnemyAi(goblin_);
    m_Enemies.push_back(goblin_);
    return m_Enemies.size() - 1;
}

void Arena::DebugKillEnemy(usize index)
{
    Entity* enemy_ = DebugEnemy(index);
    if (enemy_ == nullptr || !enemy_->m_Alive)
        return;
    if (enemy_->m_Kind == EntityKind::Warden) {
        enemy_->m_Health = 0.0f;
        ResolveWardenDefeat(*enemy_);
        return;
    }
    enemy_->m_Alive = false;
    enemy_->m_Health = 0.0f;
    enemy_->m_Combat.Phase = ActionPhase::Dead;
    DropEntityLoot(*enemy_);
    NoteEnemyDefeat();
}

void Arena::DebugKillAllEnemies()
{
    for (usize i_ = 0; i_ < m_Enemies.size(); ++i_)
        DebugKillEnemy(i_);
}

void Arena::DebugWakeAllEnemies()
{
    for (Entity& enemy_ : m_Enemies)
        enemy_.m_Dormant = false;
}

usize Arena::LivingEnemyCount() const
{
    usize count_ = 0;
    for (const Entity& enemy_ : m_Enemies) {
        if (enemy_.m_Alive)
            ++count_;
    }
    return count_;
}

Entity* Arena::DebugEnemy(usize index)
{
    if (index >= m_Enemies.size())
        return nullptr;
    return &m_Enemies[index];
}

void Arena::PushEvent(SimEventKind kind, Vec2 position, f32 amount)
{
    m_Events.push_back({kind, position, amount});
}

void Arena::PushText(Vec2 position, std::string text, Vec4 color)
{
    FloatingText floating_{};
    floating_.Position = position;
    floating_.Text = std::move(text);
    floating_.Life = 0.7f;
    floating_.Color = color;
    m_FloatingTexts.push_back(std::move(floating_));
}

bool Arena::TryOpenDungeonChest()
{
    if (m_PlayMode != PlayMode::Dungeon)
        return false;
    bool opened_ = false;
    for (ChestSpawn& chest_ : m_Chests) {
        if (!chest_.Closed)
            continue;
        if (Distance(m_Player.m_Body.Position, chest_.Position) > kPlayerLootRange)
            continue;
        chest_.Closed = false;
        for (ItemInstance item_ : chest_.Contents) {
            if (!m_Player.m_Inventory.AddCarried(item_))
                m_Loot.Spawn(item_, chest_.Position, false);
        }
        if (chest_.HasPack) {
            DroppedBackpack pack_{};
            pack_.Dropped = true;
            pack_.Spec = PackFromKind(chest_.Pack);
            Vec2 packAt_ = chest_.Position + Vec2(18.0f, 8.0f);
            packAt_ = m_Dungeon.ClampPoint(packAt_, 10.0f);
            m_Loot.SpawnPack(pack_, packAt_, false);
        }
        PushEvent(SimEventKind::Loot, chest_.Position);
        PushText(chest_.Position, "CHEST", {0.98f, 0.84f, 0.28f, 1.0f});
        opened_ = true;
    }
    return opened_;
}

bool Arena::TryLootNearby()
{
    const CarryObserver watch_(*this);
    const bool openedChest_ = TryOpenDungeonChest();
    bool looted_ = openedChest_;
    if (m_ChestClosed && Distance(m_Player.m_Body.Position, m_ChestPosition) <= kPlayerLootRange) {
        m_ChestClosed = false;
        for (ItemId item_ : kChestLoot) {
            if (!m_Player.m_Inventory.AddCarried(item_))
                m_Loot.Spawn(item_, m_ChestPosition);
        }
        PushEvent(SimEventKind::Loot, m_ChestPosition);
        PushText(m_ChestPosition, "LOOT", {0.98f, 0.84f, 0.28f, 1.0f});
        looted_ = true;
    }

    u32 taken_ = 0;
    if (!openedChest_) {
        taken_ = m_Loot.PickupNearby(m_Player.m_Inventory, m_Player.m_Body.Position,
                                     kPlayerLootRange, 0.0f);
    } else {
        for (GroundItem& item_ : m_Loot.GetItems()) {
            if (!item_.Alive)
                continue;
            if (Distance(m_Player.m_Body.Position, item_.Position) > kPlayerLootRange)
                continue;
            if (m_Loot.TryPickupOne(m_Player.m_Inventory, item_))
                ++taken_;
        }
    }
    if (taken_ > 0) {
        looted_ = true;
        auto tryEquip_ = [this](ItemInstance item) {
            if (IsWeapon(item.Id) && (m_Player.m_Inventory.GetPrimaryWeapon() == ItemId::None ||
                                      m_Player.m_Inventory.GetSecondaryWeapon() == ItemId::None))
                m_Player.m_Inventory.EquipFromBackpack(item);
            else if (IsArmor(item.Id) &&
                     m_Player.m_Inventory.GetEquipped(EquipSlot::Armor) == ItemId::None)
                m_Player.m_Inventory.EquipFromBackpack(item);
            else if (GetItem(item).Kind == ItemKind::Offhand &&
                     m_Player.m_Inventory.GetEquipped(EquipSlot::Offhand) == ItemId::None)
                m_Player.m_Inventory.EquipFromBackpack(item);
        };
        const std::vector<ItemInstance> held_ = m_Player.m_Inventory.GetBackpack();
        for (ItemInstance item_ : held_)
            tryEquip_(item_);
        PushEvent(SimEventKind::Loot, m_Player.m_Body.Position);
    }
    if (looted_)
        m_Player.RefreshWeight();
    return looted_;
}

void Arena::DropEntityLoot(Entity& entity)
{
    const DroppedBackpack dropped_ = entity.m_Inventory.DropBackpack();
    Vec2 dropAt_ = entity.m_Body.Position;
    if (m_PlayMode == PlayMode::Dungeon)
        dropAt_ = m_Dungeon.ClampPoint(dropAt_, 10.0f);
    if (dropped_.Dropped)
        m_Loot.SpawnPack(dropped_, dropAt_, false);
    auto dropInstance_ = [&](ItemInstance item, bool owned) {
        m_Loot.Spawn(item, dropAt_, owned);
        dropAt_ = dropAt_ + Vec2(14.0f, 0.0f);
        if (m_PlayMode == PlayMode::Dungeon)
            dropAt_ = m_Dungeon.ClampPoint(dropAt_, 8.0f);
    };
    const std::vector<ItemInstance> equipped_ = entity.m_Inventory.DumpEquipped();
    for (ItemInstance item_ : equipped_)
        dropInstance_(item_, false);
    const std::vector<ItemInstance> loose_ = entity.m_Inventory.DumpOtherCarried();
    for (ItemInstance item_ : loose_) {
        bool owned_ = false;
        for (usize i_ = 0; i_ < entity.m_PlayerOwnedLoot.size(); ++i_) {
            if (entity.m_PlayerOwnedLoot[i_] == item_) {
                owned_ = true;
                entity.m_PlayerOwnedLoot.erase(entity.m_PlayerOwnedLoot.begin() +
                                               static_cast<isize>(i_));
                break;
            }
        }
        dropInstance_(item_, owned_);
    }
    // Generated rewards stay separate from stolen / carried items.
    for (ItemInstance item_ : entity.m_DeathLoot)
        dropInstance_(item_, false);
    entity.m_DeathLoot.clear();
    entity.m_PlayerOwnedLoot.clear();
    entity.RefreshWeight();
}

RoomState Arena::GetRoomState(i32 roomId) const
{
    if (roomId < 0 || static_cast<usize>(roomId) >= m_RoomStates.size())
        return RoomState::Undiscovered;
    return m_RoomStates[static_cast<usize>(roomId)];
}

i32 Arena::CountRoomsInState(RoomState state) const
{
    i32 count_ = 0;
    for (RoomState current_ : m_RoomStates) {
        if (current_ == state)
            ++count_;
    }
    return count_;
}

void Arena::UpdateFloorProgress()
{
    if (m_PlayMode != PlayMode::Dungeon)
        return;
    const i32 room_ = FindRoomAt(m_Player.m_Body.Position);
    if (room_ >= 0)
        DiscoverRoom(room_);
}

i32 Arena::LivingEnemiesInRoom(i32 roomId) const
{
    i32 count_ = 0;
    for (const Entity& enemy_ : m_Enemies) {
        if (enemy_.m_Alive && FindRoomAt(enemy_.m_Body.Position) == roomId)
            ++count_;
    }
    return count_;
}

i32 Arena::SurvivingOriginalEnemies(i32 roomId) const
{
    i32 count_ = 0;
    for (const Entity& enemy_ : m_Enemies) {
        if (enemy_.m_Alive && enemy_.m_HomeRoom == roomId)
            ++count_;
    }
    return count_;
}

void Arena::DiscoverRoom(i32 roomId)
{
    if (roomId < 0 || static_cast<usize>(roomId) >= m_RoomStates.size())
        return;
    RoomState& state_ = m_RoomStates[static_cast<usize>(roomId)];
    if (state_ == RoomState::Undiscovered)
        state_ = RoomState::Discovered;
    RefreshRoomState(roomId);
}

void Arena::RefreshRoomState(i32 roomId)
{
    if (roomId < 0 || static_cast<usize>(roomId) >= m_RoomStates.size())
        return;
    RoomState& state_ = m_RoomStates[static_cast<usize>(roomId)];
    if (state_ == RoomState::Undiscovered)
        return;
    const i32 living_ = LivingEnemiesInRoom(roomId);
    const i32 original_ = SurvivingOriginalEnemies(roomId);
    if (state_ == RoomState::Discovered) {
        if (living_ > 0 || original_ > 0)
            state_ = RoomState::Contested;
        return;
    }
    if (state_ == RoomState::Contested && living_ == 0 && original_ == 0) {
        state_ = RoomState::Cleared;
        SpawnClearReward(roomId);
        return;
    }
    if (state_ == RoomState::Cleared && living_ > 0)
        state_ = RoomState::Contested;
}

void Arena::SpawnClearReward(i32 roomId)
{
    if (roomId < 0 || static_cast<usize>(roomId) >= m_ClearRewardSpawned.size())
        return;
    if (m_ClearRewardSpawned[static_cast<usize>(roomId)] != 0)
        return;
    m_ClearRewardSpawned[static_cast<usize>(roomId)] = 1;
    for (const LootSpawn& loot_ : m_Population.Loot) {
        if (loot_.ClearReward && loot_.RoomId == roomId)
            m_Loot.Spawn(loot_.Item.Empty() ? ItemInstance{loot_.Id} : loot_.Item, loot_.Position,
                         false);
    }
}

void Arena::UpdateRoomLifecycle()
{
    if (m_PlayMode != PlayMode::Dungeon)
        return;
    for (usize i_ = 0; i_ < m_RoomStates.size(); ++i_)
        RefreshRoomState(static_cast<i32>(i_));
}

bool Arena::HasLineOfSight(Vec2 from, Vec2 to) const
{
    if (m_PlayMode != PlayMode::Dungeon)
        return true;
    return m_Dungeon.HasLineOfSight(from, to);
}

i32 Arena::WalkableTileDistance(Vec2 from, Vec2 to) const
{
    if (m_PlayMode != PlayMode::Dungeon)
        return -1;
    return m_Dungeon.WalkableTileDistance(from, to);
}

EnemyAiState Arena::GetEnemyAiState(usize index) const
{
    if (index >= m_Enemies.size())
        return EnemyAiState::Idle;
    return m_Enemies[index].m_AiState;
}

const AiRuntime* Arena::GetEnemyAiRuntime(usize index) const
{
    if (index >= m_Enemies.size())
        return nullptr;
    return &m_Enemies[index].m_Ai;
}

AiInspectorSnapshot Arena::CaptureAiInspector(usize index) const
{
    AiInspectorSnapshot snap_{};
    if (index >= m_Enemies.size())
        return snap_;

    const Entity& enemy_ = m_Enemies[index];
    const AiRuntime& runtime_ = enemy_.m_Ai;
    snap_.Valid = true;
    snap_.EntityId = enemy_.m_Id;
    snap_.Kind = enemy_.m_Kind;
    snap_.Behavior = enemy_.m_AiState;
    snap_.Awareness = runtime_.Board.Awareness;
    snap_.LastStimulus = runtime_.Board.LastStimulus;
    snap_.TargetId = runtime_.Board.TargetId;
    snap_.HasTarget = runtime_.Board.HasTarget;
    snap_.SeesTarget = runtime_.Board.SeesTarget;
    snap_.VisualContact = runtime_.Board.VisualContact;
    snap_.Health = enemy_.m_Health;
    snap_.MaxHealth = enemy_.m_MaxHealth;
    snap_.Stamina = enemy_.m_Stamina;
    snap_.MaxStamina = enemy_.m_MaxStamina;
    snap_.Encumbrance = enemy_.CurrentWeight();
    snap_.CarryCapacity = enemy_.CarryCapacity();
    snap_.CommitmentRemaining = runtime_.CommitmentRemaining;
    snap_.LastObservationAge = runtime_.Board.ObservationAge;
    snap_.AwarenessMeter = runtime_.Board.AwarenessMeter;
    snap_.MemoryRemaining = runtime_.Board.MemoryRemaining;
    snap_.SearchRemaining = runtime_.Board.SearchRemaining;
    snap_.DecisionCooldown = runtime_.DecisionCooldown;
    snap_.LastDecisionTick = runtime_.LastDecisionTick;
    snap_.DecisionCount = runtime_.DecisionCount;
    snap_.DecisionPhase = runtime_.DecisionPhase;
    snap_.LostTargetTicks = enemy_.m_LostTargetTicks;
    snap_.CombatCommitted = runtime_.CombatCommitted;
    snap_.Dormant = enemy_.m_Dormant;
    snap_.Alive = enemy_.m_Alive;
    snap_.HasLastKnownTarget = runtime_.Board.HasLastKnownTarget;
    snap_.HasSearchDestination = runtime_.Board.HasSearchDestination;
    snap_.EquippedWeapon = enemy_.m_Inventory.GetActiveWeapon();
    snap_.Position = enemy_.m_Body.Position;
    snap_.Facing = enemy_.m_Body.Facing;
    snap_.LastKnownTarget = runtime_.Board.LastKnownTarget;
    snap_.HomeLocation = enemy_.m_HomePosition;
    snap_.SearchDestination = runtime_.Board.SearchDestination;
    snap_.LastHeardPosition = runtime_.Board.LastHeardPosition;
    const PerceptionProfile& profile_ = GetPerceptionProfile(enemy_.m_Kind);
    const f32 tile_ = PerceptionTileSize();
    snap_.VisionRange = PerceptionRangeWorld(profile_.VisionRangeTiles, tile_);
    snap_.FieldOfViewDeg = profile_.FieldOfViewDeg;
    snap_.ProximityRange = PerceptionRangeWorld(profile_.ProximityTiles, tile_);
    snap_.TargetDistance = runtime_.Board.DistanceToTarget;
    snap_.PreferredMin = runtime_.Board.PreferredMin;
    snap_.PreferredIdeal = runtime_.Board.PreferredIdeal;
    snap_.PreferredMax = runtime_.Board.PreferredMax;
    snap_.ApproachThreshold = runtime_.Board.ApproachThreshold;
    snap_.ReactionDelayRemaining = runtime_.Board.ReactionDelayRemaining;
    snap_.StaminaPercent =
        enemy_.m_MaxStamina > 0.0f ? enemy_.m_Stamina / enemy_.m_MaxStamina : 0.0f;
    snap_.ObservedTarget = runtime_.Board.ObservedTarget;
    snap_.SelectedAttack = runtime_.SelectedAttack;
    snap_.SelectedAttackName = GetAttack(runtime_.SelectedAttack).Name;
    snap_.ArmorStage = ArmorTierName(enemy_.m_Inventory.GetArmorTier());
    snap_.AttackCount = runtime_.AttackCount;
    snap_.HasCombatDestination = runtime_.HasCombatDestination;
    snap_.CombatDestination = runtime_.CombatDestination;
    const AiPersonality& personality_ = GetAiPersonality(enemy_.m_Kind);
    snap_.PersonalityName = personality_.Name;
    snap_.PersonalityIdentity = personality_.Identity;
    snap_.Aggression = personality_.Aggression;
    snap_.Courage = personality_.Courage;
    snap_.Greed = personality_.Greed;
    snap_.Patience = personality_.Patience;
    snap_.Mobility = personality_.Mobility;
    snap_.SelfPreservation = personality_.SelfPreservation;
    snap_.OpeningExploitation = personality_.OpeningExploitation;
    snap_.Danger = runtime_.Danger;
    snap_.RecentDamage = runtime_.RecentDamage;
    snap_.StaminaThreat = StaminaThreat(runtime_.Board);
    snap_.StaminaDanger = kAiDangerStaminaWeight * snap_.StaminaThreat;
    snap_.Exhausted = runtime_.Board.Exhausted;
    snap_.RetreatEnterThreshold = personality_.RetreatEnterThreshold;
    snap_.RetreatExitThreshold = personality_.RetreatExitThreshold;
    snap_.RetreatElapsed = runtime_.RetreatElapsed;
    snap_.ReengageCooldownRemaining = runtime_.ReengageCooldownRemaining;
    snap_.FearDrivenRetreat = personality_.FearDrivenRetreat;
    snap_.RetreatLatched = runtime_.RetreatLatched;
    snap_.RetreatCornered = runtime_.RetreatCornered;
    snap_.HasRetreatDestination = runtime_.HasRetreatDestination;
    snap_.RetreatDestination = runtime_.RetreatDestination;
    for (i32 i_ = 0; i_ < kAiBehaviorCount; ++i_)
        snap_.Candidates[i_] = runtime_.Candidates[i_];
    for (i32 i_ = 0; i_ < kAiMaxAttacks; ++i_)
        snap_.AttackCandidates[i_] = runtime_.AttackCandidates[i_];
    for (i32 i_ = 0; i_ < kAiRepositionCandidateCount; ++i_) {
        snap_.RepositionCandidates[i_] = runtime_.RepositionCandidates[i_];
        snap_.RepositionValid[i_] = runtime_.RepositionValid[i_];
    }
    return snap_;
}

void Arena::InitEnemyAi(Entity& enemy)
{
    ResetAiRuntime(enemy.m_Ai, enemy.m_Id);
    enemy.m_Ai.Board.HomeLocation = enemy.m_HomePosition;
    enemy.m_Ai.Board.Health = enemy.m_Health;
    enemy.m_Ai.Board.MaxHealth = enemy.m_MaxHealth;
    enemy.m_Ai.Board.Stamina = enemy.m_Stamina;
    enemy.m_Ai.Board.MaxStamina = enemy.m_MaxStamina;
    enemy.m_Ai.Board.Exhausted = enemy.IsExhausted();
    enemy.m_Ai.Board.EquippedWeapon = enemy.m_Inventory.GetActiveWeapon();
    enemy.m_Ai.Behavior = enemy.m_AiState;
}

bool Arena::EnemyTargetValid(u32 targetId) const
{
    if (targetId == kAiNoTarget)
        return false;
    if (targetId == m_Player.m_Id)
        return m_Player.m_Alive;
    for (const Entity& enemy_ : m_Enemies) {
        if (enemy_.m_Id == targetId)
            return enemy_.m_Alive;
    }
    return false;
}

bool Arena::EnemyCanAffordAttack(const Entity& enemy) const
{
    AttackId attacks_[kAiMaxAttacks]{};
    const i32 count_ = CollectEnemyAttacks(enemy.m_Kind, attacks_, kAiMaxAttacks);
    for (i32 i_ = 0; i_ < count_; ++i_) {
        const AttackDef& swing_ = GetAttack(attacks_[i_]);
        if (swing_.Heavy && enemy.IsExhausted())
            continue;
        const AttackDef scaled_ =
            ScaleAttack(swing_, enemy.Stats(), enemy.m_AttackTimingMultiplier);
        if (!enemy.m_Combat.Exhausted && enemy.m_Stamina < scaled_.StaminaCost)
            continue;
        return true;
    }
    return false;
}

bool Arena::EnemyWantsRecovery(const Entity& enemy) const
{
    if (!enemy.m_Alive || enemy.m_Combat.Phase != ActionPhase::Idle)
        return false;
    if (!enemy.m_Ai.Board.SeesTarget)
        return false;
    if (enemy.m_Ai.Board.DistanceToTarget >= enemy.m_Ai.Board.AttackReach)
        return false;
    return !EnemyCanAffordAttack(enemy);
}

void Arena::PerceiveEnemy(Entity& enemy, bool sandbox)
{
    AiBlackboard& board_ = enemy.m_Ai.Board;
    board_.SelfId = enemy.m_Id;
    board_.HomeLocation = enemy.m_HomePosition;
    board_.Health = enemy.m_Health;
    board_.MaxHealth = enemy.m_MaxHealth;
    board_.Stamina = enemy.m_Stamina;
    board_.MaxStamina = enemy.m_MaxStamina;
    board_.Exhausted = enemy.IsExhausted();
    board_.Encumbrance = enemy.CurrentWeight();
    board_.CarryCapacity = enemy.CarryCapacity();
    board_.EquippedWeapon = enemy.m_Inventory.GetActiveWeapon();
    board_.CurrentBehavior = enemy.m_AiState;
    board_.CarryingLoot = EnemyIsCarryingLoot(enemy);
    board_.Dormant = enemy.m_Dormant;
    board_.Alive = enemy.m_Alive;
    board_.CombatBusy = AiCombatPhaseCommitted(static_cast<u8>(enemy.m_Combat.Phase));
    board_.DistanceToHome = Distance(enemy.m_Body.Position, enemy.m_HomePosition);

    const EngagementBand band_ = MakeEngagementBand(enemy.LightAttack(), m_Player.m_Body.Radius);
    board_.PreferredMin = band_.MinPreferred;
    board_.PreferredIdeal = band_.Ideal;
    board_.PreferredMax = band_.MaxPreferred;
    board_.ApproachThreshold = band_.Approach;
    AttackId attacks_[kAiMaxAttacks]{};
    const i32 attackCount_ = CollectEnemyAttacks(enemy.m_Kind, attacks_, kAiMaxAttacks);
    f32 maxReach_ = band_.EffectiveReach;
    for (i32 i_ = 0; i_ < attackCount_; ++i_) {
        const AttackDef& attack_ = GetAttack(attacks_[i_]);
        const f32 extra_ = AttackExtraTravel(attack_, enemy.Stats().MoveSpeed * enemy.m_SpeedScale,
                                             enemy.m_AttackTimingMultiplier);
        maxReach_ = Max(maxReach_, AttackGeometricReach(attack_, m_Player.m_Body.Radius, extra_));
    }
    board_.AttackReach = maxReach_;
    board_.CanAffordAttack = EnemyCanAffordAttack(enemy);
    board_.AttackReady = enemy.m_Combat.Phase == ActionPhase::Idle &&
                         enemy.m_Combat.AttackCooldown <= 0.0f && board_.CanAffordAttack;

    if (!sandbox)
        ExpireMemoryIfNeeded(enemy.m_Ai.Memory, m_SimTick);
    const bool proximityNow_ = !sandbox && EnemyHasProximityContact(enemy);
    const bool immediate_ = enemy.m_Ai.NeedsImmediatePerception || proximityNow_;
    if (sandbox || AiShouldPerceive(enemy, immediate_))
        SampleEnemyPerception(enemy, sandbox, immediate_);
    else
        WritePerceptionBlackboard(enemy);

    UpdateCombatObservation(enemy);
    EvaluateEnemyAttacks(enemy);
    RefreshCombatPositioning(enemy);
    board_.IntendedAttackUnaffordable = EnemyWantsRecovery(enemy);
    UpdatePersonalityState(enemy);
}

bool Arena::AiShouldPerceive(const Entity& enemy, bool immediate) const
{
    if (immediate || enemy.m_Ai.NeedsImmediatePerception)
        return true;
    const u32 phase_ = static_cast<u32>(enemy.m_Ai.DecisionPhase);
    return ((m_SimTick + phase_) % static_cast<u32>(kPerceptionTicks)) == 0;
}

void Arena::SampleEnemyPerception(Entity& enemy, bool sandbox, bool immediate)
{
    PerceptionMemory& memory_ = enemy.m_Ai.Memory;
    const PerceptionProfile& profile_ = GetPerceptionProfile(enemy.m_Kind);
    const f32 tile_ = PerceptionTileSize();
    const bool playerValid_ = EnemyTargetValid(m_Player.m_Id);
    const bool playerHidden_ = IsSanctuary(m_Player.m_Body.Position);
    u32 elapsedTicks_ = 0;
    if (memory_.LastPerceptionTick == 0)
        elapsedTicks_ = immediate ? 1u : static_cast<u32>(kPerceptionTicks);
    else if (m_SimTick > memory_.LastPerceptionTick)
        elapsedTicks_ = m_SimTick - memory_.LastPerceptionTick;
    const f32 elapsed_ = static_cast<f32>(elapsedTicks_) * kFixedStep;

    const bool previousContact_ = memory_.VisualContact;
    memory_.HeardThisSample = false;
    memory_.VisualContact = false;
    memory_.ProximityContact = false;

    if (sandbox) {
        if (playerValid_) {
            memory_.VisualContact = true;
            ConfirmHostileAwareness(memory_, StimulusKind::Vision, m_SimTick, profile_);
            memory_.HasLastKnownTarget = true;
            memory_.LastKnownTarget = m_Player.m_Body.Position;
        }
        memory_.LastPerceptionTick = m_SimTick;
        enemy.m_Ai.NeedsImmediatePerception = false;
        RefreshRememberedLoot(enemy);
        WritePerceptionBlackboard(enemy);
        return;
    }

    const bool los_ = playerValid_ && !playerHidden_ &&
                      PerceptionLineOfSight(enemy.m_Body.Position, m_Player.m_Body.Position);
    const bool visual_ = playerValid_ && !playerHidden_ &&
                         VisionCanSee(enemy.m_Body.Position, enemy.m_Body.Facing,
                                      m_Player.m_Body.Position, profile_, tile_, los_);
    const bool proximity_ =
        playerValid_ && !playerHidden_ &&
        ProximityCanNotice(enemy.m_Body.Position, m_Player.m_Body.Position, profile_, tile_, los_);
    memory_.VisualContact = visual_ || proximity_;
    memory_.ProximityContact = proximity_;

    bool heard_ = false;
    Vec2 heardAt_{};
    f32 heardBest_ = 1.0e9f;
    const f32 maxHear_ = PerceptionRangeWorld(7.0f, tile_);
    for (const NoiseEvent& noise_ : m_NoiseEvents) {
        if (!PerceptionInRange(enemy.m_Body.Position, noise_.Origin, maxHear_))
            continue;
        const bool noiseLos_ = PerceptionLineOfSight(enemy.m_Body.Position, noise_.Origin);
        if (!HearingCanHear(enemy.m_Body.Position, noise_, noiseLos_))
            continue;
        const f32 dist_ = Distance(enemy.m_Body.Position, noise_.Origin);
        if (!heard_ || dist_ < heardBest_) {
            heard_ = true;
            heardBest_ = dist_;
            heardAt_ = noise_.Origin;
        }
    }
    if (heard_) {
        memory_.HeardThisSample = true;
        memory_.HasHeardNoise = true;
        memory_.LastHeardPosition = heardAt_;
        memory_.LastHeardTick = m_SimTick;
        if (!memory_.ConfirmedHostile) {
            memory_.HasLastKnownTarget = true;
            memory_.LastKnownTarget = heardAt_;
            memory_.LastStimulus = StimulusKind::Hearing;
            ApplyHearingSuspicion(memory_);
        }
        enemy.m_Ai.NeedsImmediateDecision = true;
    } else if (memory_.HasHeardNoise &&
               m_SimTick > memory_.LastHeardTick + static_cast<u32>(kNoiseEventLifetimeTicks)) {
        memory_.HasHeardNoise = false;
    }

    const bool wasConfirmed_ = memory_.ConfirmedHostile;
    if (proximity_) {
        ConfirmHostileAwareness(memory_, StimulusKind::Proximity, m_SimTick, profile_);
        memory_.HasLastKnownTarget = true;
        memory_.LastKnownTarget = m_Player.m_Body.Position;
        enemy.m_Ai.NeedsImmediateDecision = true;
    } else if (visual_) {
        if (wasConfirmed_ || memory_.Awareness == AwarenessState::Searching) {
            ConfirmHostileAwareness(memory_, StimulusKind::Vision, m_SimTick, profile_);
        } else {
            AccumulateVisualAwareness(memory_, elapsed_);
            memory_.LastStimulus = StimulusKind::Vision;
            memory_.HasLastKnownTarget = true;
            memory_.LastKnownTarget = m_Player.m_Body.Position;
            memory_.LastObservationTick = m_SimTick;
            if (memory_.AwarenessMeter >= kAwarenessEngageThreshold)
                ConfirmHostileAwareness(memory_, StimulusKind::Vision, m_SimTick, profile_);
        }
        if (memory_.ConfirmedHostile) {
            memory_.HasLastKnownTarget = true;
            memory_.LastKnownTarget = m_Player.m_Body.Position;
        }
        enemy.m_Ai.NeedsImmediateDecision = true;
    } else {
        if (wasConfirmed_ && (previousContact_ || memory_.Awareness == AwarenessState::Engaged))
            LoseVisualContact(memory_, m_SimTick, profile_);
        DecayUnconfirmedAwareness(memory_, elapsed_);
        if (!memory_.ConfirmedHostile && memory_.AwarenessMeter < kAwarenessSuspicionThreshold &&
            !memory_.HasHeardNoise)
            memory_.HasLastKnownTarget = memory_.HasLastKnownTarget && memory_.ConfirmedHostile;
    }

    ExpireMemoryIfNeeded(memory_, m_SimTick);
    RefreshAwarenessState(memory_);
    if (memory_.Awareness == AwarenessState::Searching)
        AdvanceLocalSearch(enemy);

    memory_.LastPerceptionTick = m_SimTick;
    enemy.m_Ai.NeedsImmediatePerception = false;
    RefreshRememberedLoot(enemy);
    WritePerceptionBlackboard(enemy);
}

void Arena::WritePerceptionBlackboard(Entity& enemy)
{
    AiBlackboard& board_ = enemy.m_Ai.Board;
    const PerceptionMemory& memory_ = enemy.m_Ai.Memory;
    const bool playerValid_ = EnemyTargetValid(m_Player.m_Id);
    board_.Awareness = memory_.Awareness;
    board_.AwarenessMeter = memory_.AwarenessMeter;
    board_.LastStimulus = memory_.LastStimulus;
    board_.VisualContact = memory_.VisualContact;
    board_.SeesTarget = memory_.ConfirmedHostile && memory_.VisualContact && playerValid_;
    board_.HearsNoise = memory_.HasHeardNoise;
    board_.ConfirmedHostile = memory_.ConfirmedHostile;
    board_.HasLastKnownTarget = memory_.HasLastKnownTarget;
    board_.LastKnownTarget = memory_.LastKnownTarget;
    board_.LastHeardPosition = memory_.LastHeardPosition;
    board_.HasSearchDestination = memory_.HasSearchDestination;
    board_.SearchDestination = memory_.SearchDestination;
    board_.MemoryRemainingTicks = MemoryRemainingTicks(memory_, m_SimTick);
    board_.SearchRemainingTicks = SearchRemainingTicks(memory_, m_SimTick);
    board_.MemoryRemaining =
        static_cast<f32>(board_.MemoryRemainingTicks) / static_cast<f32>(kSimTicksPerSecond);
    board_.SearchRemaining =
        static_cast<f32>(board_.SearchRemainingTicks) / static_cast<f32>(kSimTicksPerSecond);
    const i32 ageTicks_ = ObservationAgeTicks(memory_, m_SimTick);
    board_.ObservationAge =
        ageTicks_ < 0 ? -1.0f : static_cast<f32>(ageTicks_) / static_cast<f32>(kSimTicksPerSecond);
    board_.LastObservationTime = memory_.LastObservationTick == 0
                                     ? -1.0f
                                     : static_cast<f32>(memory_.LastObservationTick) * kFixedStep;
    board_.LostTargetTicks = memory_.HasLastKnownTarget && !board_.SeesTarget
                                 ? ObservationAgeTicks(memory_, m_SimTick)
                                 : 0;
    enemy.m_LostTargetTicks = board_.LostTargetTicks;
    enemy.m_HasLastKnownPlayer = memory_.HasLastKnownTarget;
    enemy.m_LastKnownPlayer = memory_.LastKnownTarget;

    if (board_.SeesTarget) {
        board_.HasTarget = true;
        board_.TargetId = m_Player.m_Id;
        board_.TargetAlive = true;
        board_.DistanceToTarget = Distance(enemy.m_Body.Position, m_Player.m_Body.Position);
    } else {
        board_.HasTarget = memory_.ConfirmedHostile && playerValid_;
        board_.TargetId = board_.HasTarget ? m_Player.m_Id : kAiNoTarget;
        board_.TargetAlive = playerValid_;
        board_.DistanceToTarget = memory_.HasLastKnownTarget
                                      ? Distance(enemy.m_Body.Position, memory_.LastKnownTarget)
                                      : 0.0f;
        if (board_.TargetId != kAiNoTarget && !EnemyTargetValid(board_.TargetId)) {
            board_.TargetId = kAiNoTarget;
            board_.HasTarget = false;
            board_.TargetAlive = false;
        }
    }

    board_.HasNearbyLoot = memory_.HasRememberedLoot;
    board_.NearbyLootPosition = memory_.RememberedLoot;
    board_.DistanceToLoot =
        memory_.HasRememberedLoot ? Distance(enemy.m_Body.Position, memory_.RememberedLoot) : 0.0f;
    board_.TooClose = board_.SeesTarget && board_.PreferredMin > 0.0f &&
                      board_.DistanceToTarget < board_.PreferredMin;
    board_.InPreferredRange = board_.SeesTarget && board_.DistanceToTarget >= board_.PreferredMin &&
                              board_.DistanceToTarget <= board_.PreferredMax;
    board_.OutsideApproach = board_.SeesTarget && board_.ApproachThreshold > 0.0f &&
                             board_.DistanceToTarget > board_.ApproachThreshold;
}

void Arena::UpdateCombatObservation(Entity& enemy)
{
    AiRuntime& runtime_ = enemy.m_Ai;
    const bool sees_ = runtime_.Board.SeesTarget;
    const ObservedTargetState live_ = ObserveCombatPhase(m_Player.m_Combat.Phase, sees_);
    if (!sees_) {
        runtime_.ObservedPending = ObservedTargetState::LostContact;
        runtime_.ObservedCommitted = ObservedTargetState::LostContact;
        runtime_.ReactionRemaining = 0.0f;
    } else if (live_ != runtime_.ObservedPending) {
        runtime_.ObservedPending = live_;
        if (runtime_.ObservedCommitted == ObservedTargetState::LostContact &&
            live_ == ObservedTargetState::Neutral) {
            runtime_.ObservedCommitted = live_;
            runtime_.ReactionRemaining = 0.0f;
        } else {
            runtime_.ReactionRemaining = kAiReactionDelaySeconds;
        }
    } else if (runtime_.ReactionRemaining > 0.0f) {
        if (runtime_.LastReactionTick != m_SimTick) {
            runtime_.ReactionRemaining = Max(0.0f, runtime_.ReactionRemaining - kFixedStep);
            runtime_.LastReactionTick = m_SimTick;
        }
        if (runtime_.ReactionRemaining <= 0.0f)
            runtime_.ObservedCommitted = runtime_.ObservedPending;
    } else {
        runtime_.ObservedCommitted = runtime_.ObservedPending;
    }
    runtime_.Board.ObservedTarget = runtime_.ObservedCommitted;
    runtime_.Board.ReactionDelayRemaining = runtime_.ReactionRemaining;
}

void Arena::EvaluateEnemyAttacks(Entity& enemy)
{
    AiRuntime& runtime_ = enemy.m_Ai;
    AiBlackboard& board_ = runtime_.Board;
    AttackId attacks_[kAiMaxAttacks]{};
    runtime_.AttackCount = CollectEnemyAttacks(enemy.m_Kind, attacks_, kAiMaxAttacks);
    board_.HasAttackCandidates = runtime_.AttackCount > 0;
    board_.HasEligibleAttack = false;
    board_.AttackPathClear = true;
    board_.AttackAligned = true;
    runtime_.SelectedAttackIndex = -1;

    if (board_.SeesTarget && board_.HasLastKnownTarget) {
        board_.AttackPathClear = (m_PlayMode != PlayMode::Dungeon ||
                                  HasLineOfSight(enemy.m_Body.Position, board_.LastKnownTarget)) &&
                                 !AttackCrossesSanctuary(enemy, m_Player);
    }

    CombatQuery query_{};
    query_.SelfPosition = enemy.m_Body.Position;
    query_.SelfFacing = enemy.m_Body.Facing;
    query_.TargetPosition =
        board_.HasLastKnownTarget ? board_.LastKnownTarget : enemy.m_Body.Position;
    query_.TargetRadius = m_Player.m_Body.Radius;
    query_.Distance = board_.DistanceToTarget;
    query_.Stamina = enemy.m_Stamina;
    query_.MaxStamina = enemy.m_MaxStamina;
    query_.StaminaCostMul = enemy.Stats().StaminaCostMul;
    query_.AttackTimingMul = enemy.m_AttackTimingMultiplier;
    query_.MoveSpeed = enemy.Stats().MoveSpeed * enemy.m_SpeedScale;
    query_.LastAttack = runtime_.LastAttack;
    query_.Observed = runtime_.ObservedCommitted;
    query_.SelfPhase = enemy.m_Combat.Phase;
    query_.HasTarget = board_.HasTarget;
    query_.SeesTarget = board_.SeesTarget;
    query_.TargetAlive = board_.TargetAlive && m_Player.m_Alive;
    query_.PathClear = board_.AttackPathClear;
    query_.AttackReady = enemy.m_Combat.AttackCooldown <= 0.0f;
    query_.Exhausted = enemy.IsExhausted();
    query_.HasLastAttack = runtime_.HasLastAttack;

    bool anyAligned_ = false;
    for (i32 i_ = 0; i_ < runtime_.AttackCount; ++i_) {
        EvaluateAttackCandidate(GetAttack(attacks_[i_]), query_, runtime_.AttackCandidates[i_]);
        if (runtime_.AttackCandidates[i_].Eligible)
            board_.HasEligibleAttack = true;
        if (AttackAligned(GetAttack(attacks_[i_]), enemy.m_Body.Position, enemy.m_Body.Facing,
                          query_.TargetPosition))
            anyAligned_ = true;
    }
    board_.AttackAligned = runtime_.AttackCount == 0 || anyAligned_ || !board_.SeesTarget;

    if (enemy.m_Kind == EntityKind::Warden && board_.SeesTarget) {
        const WardenMove band_ = ChooseWardenMove(enemy.m_Body.Position, query_.TargetPosition);
        AttackId bandId_ = AttackId::WardenCleave;
        if (band_ == WardenMove::Overhead)
            bandId_ = AttackId::WardenOverhead;
        else if (band_ == WardenMove::Lunge)
            bandId_ = AttackId::WardenLunge;
        else if (band_ == WardenMove::None)
            bandId_ = AttackId::UnarmedLight;
        if (band_ != WardenMove::None) {
            for (i32 i_ = 0; i_ < runtime_.AttackCount; ++i_) {
                if (runtime_.AttackCandidates[i_].Attack == bandId_)
                    runtime_.AttackCandidates[i_].Score =
                        AiClamp01(runtime_.AttackCandidates[i_].Score + 0.22f);
            }
        }
    }

    const i32 intended_ = SelectIntendedAttack(runtime_.AttackCandidates, runtime_.AttackCount);
    const i32 chosen_ =
        SelectAttackCandidate(runtime_.AttackCandidates, runtime_.AttackCount, true);
    runtime_.SelectedAttackIndex = chosen_;
    if (intended_ >= 0) {
        runtime_.SelectedAttack = runtime_.AttackCandidates[intended_].Attack;
        board_.SelectedAttack = runtime_.SelectedAttack;
    } else if (chosen_ >= 0) {
        runtime_.SelectedAttack = runtime_.AttackCandidates[chosen_].Attack;
        board_.SelectedAttack = runtime_.SelectedAttack;
    }
}

bool Arena::CombatDestinationValid(const Entity& enemy, Vec2 destination) const
{
    if (m_PlayMode == PlayMode::Dungeon) {
        if (!m_Dungeon.CircleFits(destination, enemy.m_Body.Radius))
            return false;
        if (!m_Dungeon.IsWalkable(destination))
            return false;
        if (IsSanctuary(destination))
            return false;
        if (m_Dungeon.FindPath(enemy.m_Body.Position, destination).empty())
            return false;
    }
    return true;
}

f32 Arena::NearestOtherActorDistance(const Entity& enemy, Vec2 point) const
{
    f32 nearest_ = 1.0e9f;
    if (enemy.m_Id != m_Player.m_Id)
        nearest_ = Distance(point, m_Player.m_Body.Position);
    for (const Entity& other_ : m_Enemies) {
        if (!other_.m_Alive || other_.m_Id == enemy.m_Id)
            continue;
        nearest_ = nearest_ < Distance(point, other_.m_Body.Position)
                       ? nearest_
                       : Distance(point, other_.m_Body.Position);
    }
    return nearest_;
}

void Arena::RefreshCombatPositioning(Entity& enemy)
{
    AiRuntime& runtime_ = enemy.m_Ai;
    AiBlackboard& board_ = runtime_.Board;
    runtime_.RepositionElapsed = enemy.m_AiState == EnemyAiState::Reposition
                                     ? runtime_.RepositionElapsed + kFixedStep
                                     : 0.0f;
    board_.RepositionLimited = runtime_.RepositionElapsed >= kAiRepositionLimitSeconds;
    if (board_.RepositionLimited)
        runtime_.RepositionFailed = true;

    const bool refresh_ =
        !runtime_.HasCombatDestination || enemy.m_NavRefreshTicks <= 1 || runtime_.RepositionFailed;
    if (!board_.SeesTarget || !board_.HasLastKnownTarget) {
        runtime_.HasCombatDestination = false;
        board_.HasCombatDestination = false;
        return;
    }

    if (refresh_) {
        FillRepositionCandidates(board_.LastKnownTarget, board_.PreferredIdeal, enemy.m_Id,
                                 runtime_.RepositionCandidates, kAiRepositionCandidateCount);
        i32 best_ = -1;
        f32 bestScore_ = -1.0f;
        for (i32 i_ = 0; i_ < kAiRepositionCandidateCount; ++i_) {
            runtime_.RepositionValid[i_] =
                CombatDestinationValid(enemy, runtime_.RepositionCandidates[i_]);
            if (!runtime_.RepositionValid[i_])
                continue;
            const f32 score_ = ScoreRepositionCandidate(
                enemy.m_Body.Position, runtime_.RepositionCandidates[i_], board_.LastKnownTarget,
                board_.PreferredIdeal,
                NearestOtherActorDistance(enemy, runtime_.RepositionCandidates[i_]));
            if (best_ < 0 || score_ > bestScore_ + 0.0001f ||
                (std::fabs(score_ - bestScore_) <= 0.0001f && i_ < best_)) {
                best_ = i_;
                bestScore_ = score_;
            }
        }
        runtime_.SelectedCandidate = best_;
        if (best_ >= 0) {
            runtime_.CombatDestination = runtime_.RepositionCandidates[best_];
            runtime_.HasCombatDestination = true;
        } else {
            runtime_.HasCombatDestination = false;
        }
        runtime_.RepositionFailed = false;
    }

    if (enemy.m_AiState == EnemyAiState::CreateDistance) {
        const Vec2 retreat_ = CreateDistanceDestination(
            enemy.m_Body.Position, board_.LastKnownTarget, board_.PreferredIdeal);
        if (CombatDestinationValid(enemy, retreat_)) {
            runtime_.CombatDestination = retreat_;
            runtime_.HasCombatDestination = true;
        }
    }

    board_.HasCombatDestination = runtime_.HasCombatDestination;
    board_.CombatDestination = runtime_.CombatDestination;
}

void Arena::RefreshRetreatDestination(Entity& enemy)
{
    AiRuntime& runtime_ = enemy.m_Ai;
    AiBlackboard& board_ = runtime_.Board;
    runtime_.HasRetreatDestination = false;
    runtime_.RetreatCornered = false;
    board_.HasRetreatDestination = false;
    if (!board_.HasPerceivedThreat)
        return;

    Vec2 candidates_[kAiRetreatCandidateCount]{};
    FillRetreatCandidates(enemy.m_Body.Position, board_.PerceivedThreat, enemy.m_Id, candidates_,
                          kAiRetreatCandidateCount);
    i32 best_ = -1;
    f32 bestScore_ = -1.0f;
    for (i32 i_ = 0; i_ < kAiRetreatCandidateCount; ++i_) {
        if (!CombatDestinationValid(enemy, candidates_[i_]))
            continue;
        if (Distance(candidates_[i_], board_.PerceivedThreat) <=
            Distance(enemy.m_Body.Position, board_.PerceivedThreat) + 4.0f)
            continue;
        const f32 score_ =
            ScoreRetreatCandidate(enemy.m_Body.Position, candidates_[i_], board_.PerceivedThreat);
        if (best_ < 0 || score_ > bestScore_ + 0.0001f ||
            (std::fabs(score_ - bestScore_) <= 0.0001f && i_ < best_)) {
            best_ = i_;
            bestScore_ = score_;
        }
    }
    if (best_ >= 0) {
        runtime_.RetreatDestination = candidates_[best_];
        runtime_.HasRetreatDestination = true;
        board_.RetreatDestination = runtime_.RetreatDestination;
        board_.HasRetreatDestination = true;
        return;
    }
    runtime_.RetreatCornered = board_.RetreatLatched;
    board_.RetreatCornered = runtime_.RetreatCornered;
}

void Arena::UpdatePersonalityState(Entity& enemy)
{
    AiRuntime& runtime_ = enemy.m_Ai;
    AiBlackboard& board_ = runtime_.Board;
    const AiPersonality& personality_ = GetAiPersonality(enemy.m_Kind);

    ExpireDamageHistory(runtime_.DamageHistory, runtime_.DamageHistoryCount, m_SimTick);
    runtime_.RecentDamage =
        RecentDamageTotal(runtime_.DamageHistory, runtime_.DamageHistoryCount, m_SimTick);
    board_.RecentDamage = runtime_.RecentDamage;
    board_.FearDrivenRetreat = personality_.FearDrivenRetreat;
    board_.RetreatEnterThreshold = personality_.RetreatEnterThreshold;
    board_.RetreatExitThreshold = personality_.RetreatExitThreshold;
    board_.HasPerceivedThreat = board_.HasLastKnownTarget;
    board_.PerceivedThreat = board_.LastKnownTarget;
    board_.Danger = ComputeDanger(board_);
    runtime_.Danger = board_.Danger;
    runtime_.RetreatLatched =
        UpdateRetreatLatch(runtime_.RetreatLatched, runtime_.Danger, personality_);
    board_.RetreatLatched = runtime_.RetreatLatched;

    if (runtime_.LastPersonalityTick != m_SimTick) {
        if (enemy.m_AiState == EnemyAiState::Retreat)
            runtime_.RetreatElapsed += kFixedStep;
        else
            runtime_.RetreatElapsed = 0.0f;
        if (runtime_.ReengageCooldownRemaining > 0.0f && enemy.m_AiState != EnemyAiState::Retreat)
            runtime_.ReengageCooldownRemaining =
                Max(0.0f, runtime_.ReengageCooldownRemaining - kFixedStep);
        runtime_.LastPersonalityTick = m_SimTick;
    }
    if (runtime_.RetreatElapsed >= kAiRetreatMaxSeconds)
        enemy.m_Ai.NeedsImmediateDecision = true;
    board_.RetreatElapsed = runtime_.RetreatElapsed;
    board_.ReengageCooldownRemaining = runtime_.ReengageCooldownRemaining;

    RefreshRetreatDestination(enemy);
}

bool Arena::TryCommitEnemyAttack(Entity& enemy, const AttackDef& attack, f32 cooldown)
{
    if (!TryStartAttack(enemy.m_Combat, enemy.m_Stamina, attack, enemy.Stats(),
                        enemy.m_AttackTimingMultiplier))
        return false;
    enemy.m_Body.Velocity += enemy.m_Body.Facing * enemy.m_Combat.CurrentAttack.LungeImpulse;
    PushEvent(SimEventKind::Swing, enemy.m_Body.Position);
    EmitNoise(attack.Heavy ? NoiseCategory::HeavyAttack : NoiseCategory::LightAttack,
              enemy.m_Body.Position, enemy.m_Id);
    enemy.m_Combat.AttackCooldown = cooldown;
    enemy.m_AiState = EnemyAiState::Attack;
    enemy.m_Ai.Behavior = EnemyAiState::Attack;
    enemy.m_Ai.LastAttack = attack.Id;
    enemy.m_Ai.HasLastAttack = true;
    enemy.m_Ai.NeedsImmediateDecision = true;
    return true;
}

void Arena::DecideEnemy(Entity& enemy, bool criticalEvent)
{
    AiRuntime& runtime_ = enemy.m_Ai;
    runtime_.CombatCommitted = runtime_.Board.CombatBusy;
    runtime_.CommitmentRemaining = Max(0.0f, runtime_.CommitmentRemaining - kFixedStep);
    runtime_.DecisionCooldown = Max(0.0f, runtime_.DecisionCooldown - kFixedStep);

    const bool currentValid_ = AiCurrentBehaviorValid(runtime_.Board, runtime_.Behavior);
    const bool interrupt_ = criticalEvent || runtime_.NeedsImmediateDecision || !currentValid_ ||
                            runtime_.Board.CombatBusy || runtime_.Board.SeesTarget ||
                            runtime_.Board.HearsNoise || runtime_.Board.CarryingLoot;
    if (!AiShouldEvaluate(runtime_, m_SimTick, interrupt_))
        return;

    const AiPersonality& personality_ = GetAiPersonality(enemy.m_Kind);
    EvaluateAiBehaviors(runtime_.Board, personality_, runtime_.Candidates);
    const EnemyAiState previous_ = runtime_.Behavior;
    EnemyAiState chosen_ =
        SelectAiBehavior(runtime_.Board, runtime_, runtime_.Candidates, currentValid_, interrupt_);
    if (previous_ == EnemyAiState::Retreat && runtime_.CommitmentRemaining > 0.0f &&
        currentValid_ && runtime_.Candidates[AiBehaviorIndex(EnemyAiState::Retreat)].Eligible &&
        !runtime_.Board.CombatBusy)
        chosen_ = EnemyAiState::Retreat;
    if (chosen_ != runtime_.Behavior) {
        if (previous_ == EnemyAiState::Retreat && chosen_ != EnemyAiState::Retreat)
            runtime_.ReengageCooldownRemaining = kAiReengageCooldownSeconds;
        runtime_.Behavior = chosen_;
        if (chosen_ == EnemyAiState::Retreat) {
            runtime_.CommitmentRemaining = kAiRetreatCommitSeconds;
            if (runtime_.RetreatElapsed >= kAiRetreatMaxSeconds)
                runtime_.RetreatElapsed = 0.0f;
        } else {
            runtime_.CommitmentRemaining = AiBehaviorIsOrdinary(chosen_) ? kAiCommitSeconds : 0.0f;
        }
    }
    enemy.m_AiState = runtime_.Behavior;
    runtime_.Board.CurrentBehavior = runtime_.Behavior;
    runtime_.LastDecisionTick = m_SimTick;
    ++runtime_.DecisionCount;
    runtime_.DecisionCooldown = kAiDecisionInterval;
    runtime_.NeedsImmediateDecision = false;
}

void Arena::ExecuteDungeonBehavior(f32 dt, Entity& enemy)
{
    const bool hearsNoise_ = enemy.m_Ai.Board.HearsNoise;

    if (EnemyIsCarryingLoot(enemy)) {
        enemy.m_AiState = EnemyAiState::Escape;
        enemy.m_Ai.Behavior = EnemyAiState::Escape;
    } else if (enemy.m_Combat.Phase != ActionPhase::Idle) {
        enemy.m_AiState = EnemyAiState::Attack;
        enemy.m_Ai.Behavior = EnemyAiState::Attack;
    }

    Vec2 goal_ = enemy.m_HomePosition;
    switch (enemy.m_AiState) {
    case EnemyAiState::Escape:
        if (!enemy.m_HasFleeTarget || Distance(enemy.m_Body.Position, enemy.m_FleeTarget) < 18.0f)
            enemy.m_FleeTarget = ChooseFleeTarget(enemy);
        enemy.m_HasFleeTarget = true;
        goal_ = enemy.m_FleeTarget;
        break;
    case EnemyAiState::Attack:
        goal_ = enemy.m_Combat.Phase != ActionPhase::Idle
                    ? enemy.m_Body.Position + enemy.m_Body.Facing * 8.0f
                    : (enemy.m_Ai.Board.HasLastKnownTarget ? enemy.m_Ai.Board.LastKnownTarget
                                                           : enemy.m_Body.Position);
        break;
    case EnemyAiState::Recovery:
        goal_ = enemy.m_Body.Position;
        break;
    case EnemyAiState::Pursue:
        goal_ = enemy.m_Ai.Board.HasLastKnownTarget ? enemy.m_Ai.Board.LastKnownTarget
                                                    : enemy.m_HomePosition;
        break;
    case EnemyAiState::Alert:
        goal_ = hearsNoise_
                    ? enemy.m_Ai.Board.LastHeardPosition
                    : (enemy.m_Ai.Board.HasLastKnownTarget ? enemy.m_Ai.Board.LastKnownTarget
                                                           : enemy.m_HomePosition);
        break;
    case EnemyAiState::Scavenge:
        goal_ = enemy.m_Ai.Board.HasNearbyLoot ? enemy.m_Ai.Board.NearbyLootPosition
                                               : enemy.m_HomePosition;
        break;
    case EnemyAiState::Return:
        ResetPerceptionMemory(enemy.m_Ai.Memory);
        enemy.m_HasLastKnownPlayer = false;
        enemy.m_Ai.Board.HasLastKnownTarget = false;
        goal_ = enemy.m_HomePosition;
        break;
    case EnemyAiState::Idle:
        goal_ = enemy.m_HomePosition;
        break;
    case EnemyAiState::Investigate:
        goal_ = enemy.m_Ai.Board.HearsNoise
                    ? enemy.m_Ai.Board.LastHeardPosition
                    : (enemy.m_Ai.Board.HasLastKnownTarget ? enemy.m_Ai.Board.LastKnownTarget
                                                           : enemy.m_HomePosition);
        break;
    case EnemyAiState::Search:
        if (enemy.m_Ai.Board.HasSearchDestination)
            goal_ = enemy.m_Ai.Board.SearchDestination;
        else if (enemy.m_Ai.Board.HasLastKnownTarget)
            goal_ = enemy.m_Ai.Board.LastKnownTarget;
        else
            goal_ = enemy.m_HomePosition;
        break;
    case EnemyAiState::HoldPosition:
        goal_ = enemy.m_Body.Position;
        break;
    case EnemyAiState::Reposition:
        goal_ = enemy.m_Ai.Board.HasCombatDestination ? enemy.m_Ai.Board.CombatDestination
                                                      : enemy.m_Body.Position;
        break;
    case EnemyAiState::CreateDistance:
        goal_ = enemy.m_Ai.Board.HasCombatDestination ? enemy.m_Ai.Board.CombatDestination
                                                      : enemy.m_Body.Position;
        break;
    case EnemyAiState::Retreat:
        goal_ = enemy.m_Ai.Board.HasRetreatDestination ? enemy.m_Ai.Board.RetreatDestination
                                                       : enemy.m_Body.Position;
        break;
    }

    Vec2 wish_{};
    if (enemy.m_Combat.Phase == ActionPhase::Startup ||
        enemy.m_Combat.Phase == ActionPhase::Active ||
        enemy.m_Combat.Phase == ActionPhase::Recovery)
        wish_ = enemy.m_Body.Facing * enemy.m_Combat.CurrentAttack.MoveMul;
    else if (enemy.m_Combat.Phase == ActionPhase::Idle &&
             enemy.m_AiState != EnemyAiState::Recovery) {
        if (enemy.m_AiState == EnemyAiState::HoldPosition) {
            if (enemy.m_Ai.Board.SeesTarget && enemy.m_Ai.Board.HasLastKnownTarget) {
                const Vec2 face_ = enemy.m_Ai.Board.LastKnownTarget - enemy.m_Body.Position;
                if (LengthSquared(face_) > 0.001f)
                    enemy.m_Body.Facing = Normalize(face_);
            }
        } else {
            RefreshEnemyNavigation(enemy, goal_);
            Vec2 waypoint_ = enemy.m_HasNavWaypoint ? enemy.m_NavWaypoint : goal_;
            Vec2 delta_ = waypoint_ - enemy.m_Body.Position;
            if (LengthSquared(delta_) > 16.0f)
                wish_ = Normalize(delta_);
            wish_ = ClampWish(wish_);
            if (LengthSquared(wish_) > 0.01f)
                enemy.m_Body.Facing = Normalize(wish_);
        }
    }

    MoveEntity(enemy, dt, wish_);
}

void Arena::ExecuteSandboxBehavior(f32 dt, Entity& enemy)
{
    const f32 dist_ = Distance(enemy.m_Body.Position, m_Player.m_Body.Position);
    Vec2 wish_{};
    if (enemy.m_Combat.Phase == ActionPhase::Startup ||
        enemy.m_Combat.Phase == ActionPhase::Active ||
        enemy.m_Combat.Phase == ActionPhase::Recovery)
        wish_ = enemy.m_Body.Facing * enemy.m_Combat.CurrentAttack.MoveMul;
    if (enemy.m_Combat.Phase == ActionPhase::Idle && m_Player.m_Alive &&
        enemy.m_AiState != EnemyAiState::Recovery) {
        if (EnemyIsCarryingLoot(enemy) && dist_ < 90.0f) {
            enemy.m_AiState = EnemyAiState::Escape;
            enemy.m_Ai.Behavior = EnemyAiState::Escape;
            wish_ = -enemy.m_Body.Facing;
        } else if (enemy.m_AiState == EnemyAiState::Pursue ||
                   enemy.m_AiState == EnemyAiState::Attack) {
            if (dist_ > enemy.m_Ai.Board.PreferredIdeal)
                wish_ = enemy.m_Body.Facing;
        } else if (enemy.m_AiState == EnemyAiState::CreateDistance ||
                   enemy.m_AiState == EnemyAiState::Retreat) {
            wish_ = -enemy.m_Body.Facing;
        } else if (enemy.m_AiState == EnemyAiState::Reposition) {
            const Vec2 side_{-enemy.m_Body.Facing.y, enemy.m_Body.Facing.x};
            wish_ = side_;
        } else if (enemy.m_AiState == EnemyAiState::HoldPosition) {
            wish_ = {};
        } else if (dist_ > 36.0f) {
            wish_ = enemy.m_Body.Facing;
        }
        wish_ = ClampWish(wish_);
    }

    MoveEntity(enemy, dt, wish_);
}

void Arena::BroadcastCombatNoise(Vec2 position)
{
    EmitNoise(NoiseCategory::LightAttack, position, m_Player.m_Id);
}

void Arena::EmitNoise(NoiseCategory category, Vec2 origin, u32 sourceId)
{
    NoiseEvent event_{};
    event_.Origin = origin;
    event_.Category = category;
    event_.Radius = PerceptionRangeWorld(NoiseRadiusTiles(category), PerceptionTileSize());
    event_.SourceId = sourceId;
    event_.Tick = m_SimTick;
    m_NoiseEvents.push_back(event_);
    m_CombatNoiseActive = true;
    m_CombatNoisePosition = origin;
    for (Entity& enemy_ : m_Enemies) {
        if (!enemy_.m_Alive)
            continue;
        enemy_.m_Ai.NeedsImmediatePerception = true;
    }
}

void Arena::ExpireNoiseEvents()
{
    m_NoiseEvents.erase(std::remove_if(m_NoiseEvents.begin(), m_NoiseEvents.end(),
                                       [this](const NoiseEvent& event) {
                                           return m_SimTick >
                                                  event.Tick +
                                                      static_cast<u32>(kNoiseEventLifetimeTicks);
                                       }),
                        m_NoiseEvents.end());
    m_CombatNoiseActive = !m_NoiseEvents.empty();
    if (m_CombatNoiseActive)
        m_CombatNoisePosition = m_NoiseEvents.back().Origin;
}

void Arena::ClearPerceptionWorld()
{
    m_NoiseEvents.clear();
    m_CombatNoiseActive = false;
    m_CombatNoisePosition = {};
}

void Arena::NoteEnemyDamaged(Entity& enemy, f32 amount)
{
    enemy.m_Dormant = false;
    RecordDamageSample(enemy.m_Ai.DamageHistory, enemy.m_Ai.DamageHistoryCount, m_SimTick, amount);
    const PerceptionProfile& profile_ = GetPerceptionProfile(enemy.m_Kind);
    PerceptionMemory& memory_ = enemy.m_Ai.Memory;
    ConfirmHostileAwareness(memory_, StimulusKind::Damage, m_SimTick, profile_);
    if (!memory_.HasLastKnownTarget) {
        memory_.HasLastKnownTarget = true;
        memory_.LastKnownTarget = m_Player.m_Body.Position;
    }
    enemy.m_Ai.NeedsImmediateDecision = true;
    enemy.m_Ai.NeedsImmediatePerception = true;
    WritePerceptionBlackboard(enemy);
}

f32 Arena::PerceptionTileSize() const
{
    if (m_PlayMode != PlayMode::Dungeon)
        return kDungeonTileSize;
    return m_Dungeon.GetTileSize();
}

bool Arena::PerceptionLineOfSight(Vec2 from, Vec2 to) const
{
    if (m_PlayMode != PlayMode::Dungeon)
        return true;
    return m_Dungeon.HasLineOfSight(from, to);
}

bool Arena::PerceptionInRange(Vec2 from, Vec2 to, f32 range) const
{
    if (Distance(from, to) > range)
        return false;
    if (m_PlayMode != PlayMode::Dungeon)
        return true;
    const i32 roomA_ = FindRoomAt(from);
    const i32 roomB_ = FindRoomAt(to);
    if (roomA_ < 0 || roomB_ < 0)
        return true;
    const i32 graph_ = m_Dungeon.GraphDistance(roomA_, roomB_);
    return graph_ < 0 || graph_ <= 3;
}

bool Arena::EnemyHasVisualContact(const Entity& enemy) const
{
    if (!m_Player.m_Alive || IsSanctuary(m_Player.m_Body.Position))
        return false;
    const PerceptionProfile& profile_ = GetPerceptionProfile(enemy.m_Kind);
    const bool los_ = PerceptionLineOfSight(enemy.m_Body.Position, m_Player.m_Body.Position);
    return VisionCanSee(enemy.m_Body.Position, enemy.m_Body.Facing, m_Player.m_Body.Position,
                        profile_, PerceptionTileSize(), los_);
}

bool Arena::EnemyHasProximityContact(const Entity& enemy) const
{
    if (!m_Player.m_Alive || IsSanctuary(m_Player.m_Body.Position))
        return false;
    const PerceptionProfile& profile_ = GetPerceptionProfile(enemy.m_Kind);
    const f32 range_ = PerceptionRangeWorld(profile_.ProximityTiles, PerceptionTileSize());
    if (!PerceptionInRange(enemy.m_Body.Position, m_Player.m_Body.Position, range_))
        return false;
    const bool los_ = PerceptionLineOfSight(enemy.m_Body.Position, m_Player.m_Body.Position);
    return ProximityCanNotice(enemy.m_Body.Position, m_Player.m_Body.Position, profile_,
                              PerceptionTileSize(), los_);
}

bool Arena::EnemyDetectsPlayer(const Entity& enemy) const
{
    return EnemyHasVisualContact(enemy) || EnemyHasProximityContact(enemy);
}

bool Arena::EnemyHearsCombatNoise(const Entity& enemy) const
{
    for (const NoiseEvent& noise_ : m_NoiseEvents) {
        const bool los_ = PerceptionLineOfSight(enemy.m_Body.Position, noise_.Origin);
        if (HearingCanHear(enemy.m_Body.Position, noise_, los_))
            return true;
    }
    return false;
}

bool Arena::LootVisibleToEnemy(const Entity& enemy, Vec2 lootPosition) const
{
    const PerceptionProfile& profile_ = GetPerceptionProfile(enemy.m_Kind);
    const f32 tile_ = PerceptionTileSize();
    const f32 range_ = PerceptionRangeWorld(profile_.VisionRangeTiles, tile_);
    if (!PerceptionInRange(enemy.m_Body.Position, lootPosition, range_))
        return false;
    const bool los_ = PerceptionLineOfSight(enemy.m_Body.Position, lootPosition);
    if (ProximityCanNotice(enemy.m_Body.Position, lootPosition, profile_, tile_, los_))
        return true;
    return VisionCanSee(enemy.m_Body.Position, enemy.m_Body.Facing, lootPosition, profile_, tile_,
                        los_);
}

void Arena::RefreshRememberedLoot(Entity& enemy)
{
    PerceptionMemory& memory_ = enemy.m_Ai.Memory;
    if (!enemy.m_Greed.SeeksLoot || EnemyIsCarryingLoot(enemy)) {
        memory_.HasRememberedLoot = false;
        return;
    }

    bool saw_ = false;
    Vec2 seenAt_{};
    f32 best_ = 1.0e9f;
    for (const GroundPack& pack_ : m_Loot.GetPacks()) {
        if (!pack_.Alive)
            continue;
        if (PackGreedValue(pack_.Pack) < enemy.m_Greed.MinGreedValue)
            continue;
        if (!LootVisibleToEnemy(enemy, pack_.Position))
            continue;
        const f32 dist_ = Distance(enemy.m_Body.Position, pack_.Position);
        if (!saw_ || dist_ < best_) {
            saw_ = true;
            best_ = dist_;
            seenAt_ = pack_.Position;
        }
    }
    for (const GroundItem& item_ : m_Loot.GetItems()) {
        if (!item_.Alive)
            continue;
        if (!LootVisibleToEnemy(enemy, item_.Position))
            continue;
        const f32 dist_ = Distance(enemy.m_Body.Position, item_.Position);
        if (!saw_ || dist_ < best_) {
            saw_ = true;
            best_ = dist_;
            seenAt_ = item_.Position;
        }
    }
    if (saw_) {
        memory_.HasRememberedLoot = true;
        memory_.RememberedLoot = seenAt_;
        if (memory_.LastStimulus == StimulusKind::None)
            memory_.LastStimulus = StimulusKind::Loot;
        return;
    }

    if (!memory_.HasRememberedLoot)
        return;
    if (Distance(enemy.m_Body.Position, memory_.RememberedLoot) >
        enemy.m_Body.Radius + enemy.m_Greed.PickupRange)
        return;

    bool stillThere_ = false;
    const GroundPack* pack_ = m_Loot.FindNearestPack(
        memory_.RememberedLoot, enemy.m_Greed.PickupRange, enemy.m_Greed.MinGreedValue);
    const GroundItem* item_ = m_Loot.FindNearest(memory_.RememberedLoot, enemy.m_Greed.PickupRange,
                                                 enemy.m_Greed.MinGreedValue);
    if (pack_ != nullptr || item_ != nullptr)
        stillThere_ = true;
    if (!stillThere_)
        memory_.HasRememberedLoot = false;
}

Vec2 Arena::ResolveSearchDestination(const Entity& enemy) const
{
    const PerceptionMemory& memory_ = enemy.m_Ai.Memory;
    const f32 tile_ = PerceptionTileSize();
    for (i32 i_ = 0; i_ < 24; ++i_) {
        Vec2 candidate_ = ChooseSearchDestination(memory_.LastKnownTarget, enemy.m_Id,
                                                  memory_.SearchIndex + i_, tile_);
        if (m_PlayMode == PlayMode::Dungeon) {
            if (!m_Dungeon.IsWalkable(candidate_))
                continue;
            if (IsSanctuary(candidate_))
                continue;
            const std::vector<Vec2> path_ = m_Dungeon.FindPath(enemy.m_Body.Position, candidate_);
            if (path_.empty())
                continue;
        }
        return candidate_;
    }
    return memory_.LastKnownTarget;
}

void Arena::BeginLocalSearch(Entity& enemy)
{
    PerceptionMemory& memory_ = enemy.m_Ai.Memory;
    if (memory_.SearchActive)
        return;
    const PerceptionProfile& profile_ = GetPerceptionProfile(enemy.m_Kind);
    memory_.SearchActive = true;
    const u32 searchTicks_ = static_cast<u32>(SecondsToSimTicks(profile_.LocalSearchSeconds));
    u32 expire_ = m_SimTick + searchTicks_;
    if (memory_.MemoryExpireTick != 0 && memory_.MemoryExpireTick < expire_)
        expire_ = memory_.MemoryExpireTick;
    memory_.SearchExpireTick = expire_;
    memory_.SearchDestination = ResolveSearchDestination(enemy);
    memory_.HasSearchDestination = true;
}

void Arena::AdvanceLocalSearch(Entity& enemy)
{
    PerceptionMemory& memory_ = enemy.m_Ai.Memory;
    if (!memory_.HasLastKnownTarget)
        return;
    if (!memory_.SearchActive) {
        if (Distance(enemy.m_Body.Position, memory_.LastKnownTarget) <= kSearchArriveDistance)
            BeginLocalSearch(enemy);
        return;
    }
    if (memory_.SearchExpireTick != 0 && m_SimTick >= memory_.SearchExpireTick) {
        memory_.HasSearchDestination = false;
        return;
    }
    if (memory_.HasSearchDestination &&
        Distance(enemy.m_Body.Position, memory_.SearchDestination) <= kSearchArriveDistance) {
        ++memory_.SearchIndex;
        memory_.SearchDestination = ResolveSearchDestination(enemy);
        memory_.HasSearchDestination = true;
    }
}

void Arena::RefreshEnemyNavigation(Entity& enemy, Vec2 target)
{
    if (enemy.m_NavRefreshTicks > 0 && enemy.m_HasNavWaypoint) {
        --enemy.m_NavRefreshTicks;
        return;
    }
    enemy.m_NavRefreshTicks = kNavRefreshTicks;
    if (IsSanctuary(target))
        target = SanctuaryHoldPosition();
    const std::vector<Vec2> path_ = m_Dungeon.FindPath(enemy.m_Body.Position, target);
    enemy.m_HasNavWaypoint = false;
    if (path_.empty()) {
        enemy.m_NavWaypoint = target;
        enemy.m_HasNavWaypoint = true;
        return;
    }
    Vec2 waypoint_ = path_.back();
    for (usize i_ = 1; i_ < path_.size(); ++i_) {
        if (Distance(enemy.m_Body.Position, path_[i_]) > 10.0f) {
            waypoint_ = path_[i_];
            break;
        }
        waypoint_ = path_[i_];
    }
    enemy.m_NavWaypoint = waypoint_;
    enemy.m_HasNavWaypoint = true;
}

void Arena::UpdateDungeonEnemy(f32 dt, Entity& enemy)
{
    TickCombatTimers(enemy.m_Combat, dt, enemy.m_Poise, enemy.m_MaxPoise, 6.0f);
    if (!enemy.m_Alive) {
        enemy.m_Ai.Board.Alive = false;
        enemy.m_Ai.Board.HasTarget = false;
        enemy.m_Ai.Board.TargetId = kAiNoTarget;
        enemy.m_AiState = EnemyAiState::Idle;
        return;
    }

    PerceiveEnemy(enemy, false);
    const bool seesPlayer_ = enemy.m_Ai.Board.SeesTarget;
    const bool hearsNoise_ = enemy.m_Ai.Board.HearsNoise;
    const bool aware_ = enemy.m_Ai.Board.Awareness != AwarenessState::Unaware;
    if (enemy.m_Dormant) {
        if (!seesPlayer_ && !hearsNoise_ && !aware_) {
            enemy.m_Body.Velocity = {};
            enemy.m_AiState = EnemyAiState::Idle;
            enemy.m_Ai.Behavior = EnemyAiState::Idle;
            return;
        }
        enemy.m_Dormant = false;
        enemy.m_AiState = EnemyAiState::Alert;
        enemy.m_Ai.NeedsImmediateDecision = true;
    }

    enemy.RefreshWeight();
    const WeightStats& stats_ = enemy.Stats();
    RegenStamina(enemy.m_Combat, enemy.m_Stamina, enemy.m_MaxStamina, dt, stats_, false,
                 enemy.m_Combat.Phase);

    UpdateGreed(enemy);
    if (enemy.m_Combat.Phase == ActionPhase::Idle && enemy.m_Ai.Board.SeesTarget &&
        enemy.m_Ai.Board.HasLastKnownTarget) {
        const Vec2 toKnownFace_ = enemy.m_Ai.Board.LastKnownTarget - enemy.m_Body.Position;
        if (Length(toKnownFace_) > 0.001f)
            enemy.m_Body.Facing = Normalize(toKnownFace_);
    }
    PerceiveEnemy(enemy, false);
    DecideEnemy(enemy, enemy.m_Ai.NeedsImmediateDecision);

    const bool canAct_ = enemy.m_Combat.Phase == ActionPhase::Idle && m_Player.m_Alive &&
                         enemy.m_AiState != EnemyAiState::Recovery;
    const bool holdFire_ =
        (enemy.m_AiState == EnemyAiState::Retreat && !enemy.m_Ai.RetreatCornered) ||
        enemy.m_AiState == EnemyAiState::Scavenge ||
        (enemy.m_Ai.ReengageCooldownRemaining > 0.0f && !enemy.m_Ai.RetreatCornered);
    if (canAct_ && !holdFire_ && enemy.m_Ai.SelectedAttackIndex >= 0 &&
        enemy.m_Ai.AttackCandidates[enemy.m_Ai.SelectedAttackIndex].Eligible) {
        const AttackDef& swing_ =
            GetAttack(enemy.m_Ai.AttackCandidates[enemy.m_Ai.SelectedAttackIndex].Attack);
        const f32 cooldown_ = enemy.m_Kind == EntityKind::Skeleton ? 0.85f : 0.55f;
        if (!TryCommitEnemyAttack(enemy, swing_, cooldown_))
            enemy.m_Ai.NeedsImmediateDecision = true;
    }

    AdvanceCombat(enemy.m_Combat, dt);
    if (enemy.m_Combat.Phase == ActionPhase::Active)
        ResolveAttack(enemy, m_Player);
    if (m_Run.Status == RunStatus::Deceased)
        return;

    ExecuteDungeonBehavior(dt, enemy);
}

bool Arena::EnemyIsCarryingLoot(const Entity& enemy) const
{
    return enemy.m_Inventory.HasBackpack() || !enemy.m_Inventory.GetOtherCarried().empty();
}

Emerald::Vec2 Arena::SteerEnemy(const Entity& enemy, Vec2 target) const
{
    if (m_PlayMode != PlayMode::Dungeon)
        return SafeFacing(target - enemy.m_Body.Position);
    const std::vector<Vec2> path_ = m_Dungeon.FindPath(enemy.m_Body.Position, target);
    if (path_.empty())
        return SafeFacing(target - enemy.m_Body.Position);
    Vec2 waypoint_ = target;
    for (usize i_ = 1; i_ < path_.size(); ++i_) {
        if (Distance(enemy.m_Body.Position, path_[i_]) > 10.0f) {
            waypoint_ = path_[i_];
            break;
        }
        waypoint_ = path_[i_];
    }
    Vec2 delta_ = waypoint_ - enemy.m_Body.Position;
    if (LengthSquared(delta_) < 0.0001f)
        return {};
    return Normalize(delta_);
}

Emerald::Vec2 Arena::ChooseFleeTarget(const Entity& enemy) const
{
    i32 room_ = FindRoomAt(enemy.m_Body.Position);
    if (room_ < 0)
        room_ = enemy.m_HomeRoom;
    if (room_ < 0 || static_cast<usize>(room_) >= m_Dungeon.GetRooms().size())
        return enemy.m_Body.Position;

    const i32 playerRoom_ = FindRoomAt(m_Player.m_Body.Position);
    const DungeonRoom& current_ = m_Dungeon.GetRooms()[static_cast<usize>(room_)];
    i32 best_ = -1;
    i32 fallback_ = -1;
    for (i32 neighbor_ : current_.Neighbors) {
        if (neighbor_ == m_Dungeon.GetStartRoom())
            continue;
        if (fallback_ < 0)
            fallback_ = neighbor_;
        if (neighbor_ != playerRoom_) {
            best_ = neighbor_;
            break;
        }
    }
    if (best_ < 0)
        best_ = fallback_;
    if (best_ < 0)
        return current_.Spawn;

    if (const DungeonDoorway* doorway_ = m_Dungeon.FindDoorway(room_, best_)) {
        const Vec2 beyond_ = m_Dungeon.GetRooms()[static_cast<usize>(best_)].Spawn;
        if (FindRoomAt(enemy.m_Body.Position) == best_)
            return beyond_;
        if (Distance(enemy.m_Body.Position, doorway_->Position) > 18.0f)
            return doorway_->Position;
        return beyond_;
    }
    return m_Dungeon.GetRooms()[static_cast<usize>(best_)].Spawn;
}

void Arena::RememberStolenItem(Entity& enemy, ItemInstance item, bool playerOwned)
{
    if (playerOwned && !item.Empty())
        enemy.m_PlayerOwnedLoot.push_back(item);
}

bool Arena::IsSanctuary(Vec2 position) const
{
    return m_PlayMode == PlayMode::Dungeon && FindRoomAt(position) == m_Dungeon.GetStartRoom();
}

bool Arena::AttackCrossesSanctuary(const Entity& attacker, const Entity& defender) const
{
    if (m_PlayMode != PlayMode::Dungeon)
        return false;
    return IsSanctuary(attacker.m_Body.Position) != IsSanctuary(defender.m_Body.Position);
}

Emerald::Vec2 Arena::SanctuaryHoldPosition() const
{
    const i32 start_ = m_Dungeon.GetStartRoom();
    if (start_ < 0 || static_cast<usize>(start_) >= m_Dungeon.GetRooms().size())
        return m_Dungeon.GetStartSpawn();
    const DungeonRoom& startRoom_ = m_Dungeon.GetRooms()[static_cast<usize>(start_)];
    if (startRoom_.Neighbors.empty())
        return startRoom_.Spawn;
    const i32 neighbor_ = startRoom_.Neighbors.front();
    if (const DungeonDoorway* doorway_ = m_Dungeon.FindDoorway(start_, neighbor_)) {
        const Vec2 outside_ = m_Dungeon.GetRooms()[static_cast<usize>(neighbor_)].Spawn;
        Vec2 hold_ = doorway_->Position;
        const Vec2 away_ = outside_ - doorway_->Position;
        if (LengthSquared(away_) > 1.0f)
            hold_ = doorway_->Position + Normalize(away_) * 20.0f;
        if (IsSanctuary(hold_) || !m_Dungeon.IsWalkable(hold_))
            hold_ = outside_;
        return hold_;
    }
    return m_Dungeon.GetRooms()[static_cast<usize>(neighbor_)].Spawn;
}

void Arena::KeepEnemyOutOfSanctuary(Entity& enemy)
{
    if (m_PlayMode != PlayMode::Dungeon || !enemy.m_Alive)
        return;
    if (!IsSanctuary(enemy.m_Body.Position))
        return;
    enemy.m_Body.Position = SanctuaryHoldPosition();
    enemy.m_Body.Velocity = {};
    m_Dungeon.ResolveBody(enemy.m_Body);
    if (IsSanctuary(enemy.m_Body.Position) && enemy.m_HomeRoom >= 0 &&
        static_cast<usize>(enemy.m_HomeRoom) < m_Dungeon.GetRooms().size()) {
        enemy.m_Body.Position = m_Dungeon.GetRooms()[static_cast<usize>(enemy.m_HomeRoom)].Spawn;
        m_Dungeon.ResolveBody(enemy.m_Body);
    }
}

void Arena::ClearBossState()
{
    m_BossEngaged = false;
    m_BossSealed = false;
    m_BossResolved = false;
    m_WardenRecovering = false;
    m_WardenShedding = false;
    m_WardenShedTime = 0.0f;
    m_WardenStageCommitted = 0;
    m_WardenIntended = WardenMove::None;
    m_WardenShedQueue.clear();
    m_WardenAppliedSheds.clear();
    m_ShedPlates.clear();
    m_BossDoorAabbs.clear();
    m_BossGates.clear();
    m_BossLog.clear();
}

void Arena::CacheBossEntrance()
{
    m_BossDoorAabbs.clear();
    if (m_PlayMode != PlayMode::Dungeon)
        return;
    const i32 boss_ = m_Dungeon.GetBossRoom();
    if (boss_ < 0)
        return;
    const f32 tile_ = m_Dungeon.GetTileSize();
    constexpr i32 kDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (i32 y_ = 0; y_ < m_Dungeon.GetHeight(); ++y_) {
        for (i32 x_ = 0; x_ < m_Dungeon.GetWidth(); ++x_) {
            if (m_Dungeon.TileAt(x_, y_) != TileKind::Doorway)
                continue;
            bool entrance_ = m_Dungeon.RoomIdAt(x_, y_) == boss_;
            if (!entrance_) {
                for (const auto& dir_ : kDirs) {
                    const i32 nx_ = x_ + dir_[0];
                    const i32 ny_ = y_ + dir_[1];
                    if (!m_Dungeon.InBounds(nx_, ny_))
                        continue;
                    if (m_Dungeon.RoomIdAt(nx_, ny_) == boss_)
                        entrance_ = true;
                }
            }
            if (!entrance_)
                continue;
            Emerald::Aabb box_{};
            box_.Min = {static_cast<f32>(x_) * tile_, static_cast<f32>(y_) * tile_};
            box_.Max = {static_cast<f32>(x_ + 1) * tile_, static_cast<f32>(y_ + 1) * tile_};
            m_BossDoorAabbs.push_back(box_);
        }
    }
}

void Arena::PushBossEvent(BossEventKind kind, Vec2 position, ItemId item, Craftsmanship quality,
                          ArmorTier armor, f32 amount)
{
    BossEvent event_{};
    event_.Kind = kind;
    event_.Position = position;
    event_.Item = item;
    event_.Quality = quality;
    event_.Armor = armor;
    event_.Amount = amount;
    m_BossLog.push_back(event_);
}

const Entity* Arena::FindWarden() const
{
    for (const Entity& enemy_ : m_Enemies) {
        if (enemy_.m_Kind == EntityKind::Warden)
            return &enemy_;
    }
    return nullptr;
}

Entity* Arena::FindWarden()
{
    return const_cast<Entity*>(static_cast<const Arena*>(this)->FindWarden());
}

const Entity* Arena::GetWarden() const
{
    return FindWarden();
}

Entity* Arena::DebugWarden()
{
    return FindWarden();
}

bool Arena::IsFullyInsideBoss(Vec2 position, f32 radius) const
{
    if (m_PlayMode != PlayMode::Dungeon)
        return false;
    if (m_Dungeon.FindRoomAt(position) != m_Dungeon.GetBossRoom())
        return false;
    return CircleClearsDoor(position, radius, m_BossDoorAabbs);
}

bool Arena::AttackCrossesBossGate(Vec2 attacker, f32 attackerRadius, Vec2 defender,
                                  f32 defenderRadius) const
{
    if (!m_BossSealed)
        return false;
    return IsFullyInsideBoss(attacker, attackerRadius) !=
           IsFullyInsideBoss(defender, defenderRadius);
}

bool Arena::IsBossEntranceTile(i32 x, i32 y) const
{
    if (m_PlayMode != PlayMode::Dungeon || !m_Dungeon.InBounds(x, y))
        return false;
    const Vec2 center_ = m_Dungeon.TileCenter(x, y);
    for (const Emerald::Aabb& door_ : m_BossDoorAabbs) {
        if (Distance(center_, door_.GetCenter()) < 1.0f)
            return true;
    }
    return false;
}

bool Arena::ShouldWarnBossSeal() const
{
    if (m_PlayMode != PlayMode::Dungeon || !m_PopulateEncounters || m_BossEngaged || m_BossResolved)
        return false;
    const i32 boss_ = m_Dungeon.GetBossRoom();
    const i32 room_ = FindRoomAt(m_Player.m_Body.Position);
    if (room_ >= 0 && room_ != boss_ && m_Dungeon.AreRoomsAdjacent(room_, boss_))
        return true;
    const f32 near_ = m_Dungeon.GetTileSize() * 3.0f;
    for (const Emerald::Aabb& door_ : m_BossDoorAabbs) {
        if (Distance(m_Player.m_Body.Position, door_.GetCenter()) <= near_)
            return true;
    }
    return false;
}

BossHudState Arena::GetBossHud() const
{
    BossHudState hud_{};
    hud_.WarnSeal = ShouldWarnBossSeal();
    hud_.Sealed = m_BossSealed;
    hud_.Shedding = m_WardenShedding;
    hud_.Recovering = m_WardenRecovering;
    const Entity* warden_ = FindWarden();
    if (warden_ == nullptr || !m_BossEngaged || !warden_->m_Alive)
        return hud_;
    hud_.Visible = true;
    hud_.Health = warden_->m_Health;
    hud_.MaxHealth = warden_->m_MaxHealth;
    hud_.Stamina = warden_->m_Stamina;
    hud_.MaxStamina = warden_->m_MaxStamina;
    hud_.Armor = warden_->m_Inventory.GetArmorTier();
    return hud_;
}

WardenTelegraph Arena::GetWardenTelegraph() const
{
    const Entity* warden_ = FindWarden();
    if (warden_ == nullptr)
        return {};
    return MakeWardenTelegraph(*warden_);
}

void Arena::EngageBoss()
{
    if (m_BossEngaged || m_BossResolved || m_PlayMode != PlayMode::Dungeon)
        return;
    m_BossEngaged = true;
    m_BossSealed = true;
    m_BossGates = m_BossDoorAabbs;

    Entity warden_ = MakeWarden(m_Dungeon.GetBossSpawn());
    if (Distance(warden_.m_Body.Position, m_Player.m_Body.Position) <
        warden_.m_Body.Radius + m_Player.m_Body.Radius + 4.0f) {
        const Vec2 away_ = SafeFacing(warden_.m_Body.Position - m_Player.m_Body.Position);
        warden_.m_Body.Position += away_ * 40.0f;
        m_Dungeon.ResolveBody(warden_.m_Body);
    }
    warden_.m_Body.Facing = SafeFacing(m_Player.m_Body.Position - warden_.m_Body.Position);
    u32 nextId_ = 1;
    for (const Entity& enemy_ : m_Enemies)
        nextId_ = Max(nextId_, enemy_.m_Id + 1);
    warden_.m_Id = nextId_;
    warden_.m_HomeRoom = m_Dungeon.GetBossRoom();
    warden_.m_HomePosition = warden_.m_Body.Position;
    warden_.m_Dormant = false;
    warden_.m_AiState = EnemyAiState::Investigate;
    InitEnemyAi(warden_);
    warden_.m_Ai.Behavior = EnemyAiState::Investigate;
    PerceptionMemory& memory_ = warden_.m_Ai.Memory;
    memory_.Awareness = AwarenessState::Suspicious;
    memory_.AwarenessMeter = kAwarenessSuspicionThreshold;
    memory_.LastStimulus = StimulusKind::ChamberSeal;
    memory_.HasLastKnownTarget = true;
    memory_.LastKnownTarget = m_Player.m_Body.Position;
    memory_.LastObservationTick = m_SimTick;
    memory_.MemoryExpireTick =
        m_SimTick + static_cast<u32>(SecondsToSimTicks(
                        GetPerceptionProfile(EntityKind::Warden).HostileMemorySeconds));
    warden_.m_Ai.NeedsImmediatePerception = true;
    warden_.m_Ai.NeedsImmediateDecision = true;
    WritePerceptionBlackboard(warden_);
    m_Enemies.push_back(std::move(warden_));
    PushBossEvent(BossEventKind::Seal, m_Player.m_Body.Position);
    PushText(m_Player.m_Body.Position + Vec2(0.0f, -28.0f), "THE GATE SEALS",
             {0.85f, 0.78f, 0.55f, 1.0f});
}

void Arena::DebugEngageBoss()
{
    if (m_PlayMode != PlayMode::Dungeon || !m_PopulateEncounters || m_BossResolved)
        return;
    if (m_BossDoorAabbs.empty())
        CacheBossEntrance();
    if (!m_BossEngaged)
        EngageBoss();
}

void Arena::QueueWardenSheds(Entity& warden)
{
    if (!warden.m_Alive || m_BossResolved || warden.m_Health <= 0.0f)
        return;
    const int target_ = WardenStageIndexForHealth(warden.m_Health, warden.m_MaxHealth);
    while (m_WardenStageCommitted < target_) {
        ++m_WardenStageCommitted;
        m_WardenShedQueue.push_back(m_WardenStageCommitted);
    }
}

void Arena::ApplyWardenShed(Entity& warden)
{
    if (m_WardenShedQueue.empty() || !warden.m_Alive)
        return;
    const int stage_ = m_WardenShedQueue.front();
    m_WardenShedQueue.erase(m_WardenShedQueue.begin());
    const ArmorTier shedFrom_ = warden.m_Inventory.GetArmorTier();
    const f32 health_ = warden.m_Health;
    const f32 stamina_ = warden.m_Stamina;
    const f32 delay_ = warden.m_Combat.StaminaRegenDelay;
    const bool exhausted_ = warden.m_Combat.Exhausted;
    const f32 poise_ = warden.m_Poise;
    warden.m_Inventory.OverwriteEquipped(EquipSlot::Armor,
                                         ItemInstance{WardenArmorForStage(stage_)});
    warden.RefreshWeight();
    warden.m_Health = health_;
    warden.m_Stamina = stamina_;
    warden.m_Combat.StaminaRegenDelay = delay_;
    warden.m_Combat.Exhausted = exhausted_;
    warden.m_Poise = poise_;
    if (warden.m_Poise > warden.m_MaxPoise)
        warden.m_Poise = warden.m_MaxPoise;

    ShedPlate plate_{};
    plate_.Armor = shedFrom_;
    const Vec2 side_{-warden.m_Body.Facing.y, warden.m_Body.Facing.x};
    plate_.Position =
        warden.m_Body.Position + side_ * (18.0f + static_cast<f32>(m_ShedPlates.size()) * 14.0f);
    m_ShedPlates.push_back(plate_);
    const ArmorTier now_ = WardenArmorTierForStage(stage_);
    m_WardenAppliedSheds.push_back(now_);
    PushBossEvent(BossEventKind::Shed, plate_.Position, ItemId::None, Craftsmanship::Standard,
                  now_);
    PushText(warden.m_Body.Position + Vec2(0.0f, -24.0f), "ARMOR SHED",
             {0.75f, 0.78f, 0.85f, 1.0f});
}

void Arena::SpawnWardenRewards(const Entity& warden)
{
    std::vector<Vec2> spots_;
    const i32 boss_ = m_Dungeon.GetBossRoom();
    for (i32 y_ = 0; y_ < m_Dungeon.GetHeight(); ++y_) {
        for (i32 x_ = 0; x_ < m_Dungeon.GetWidth(); ++x_) {
            if (m_Dungeon.RoomIdAt(x_, y_) != boss_ || m_Dungeon.TileAt(x_, y_) != TileKind::Floor)
                continue;
            const Vec2 center_ = m_Dungeon.TileCenter(x_, y_);
            if (!m_Dungeon.CircleFits(center_, 10.0f))
                continue;
            if (!CircleClearsDoor(center_, 10.0f, m_BossDoorAabbs))
                continue;
            if (Distance(center_, m_Player.m_Body.Position) < 28.0f)
                continue;
            if (Distance(center_, warden.m_Body.Position) < 28.0f)
                continue;
            spots_.push_back(center_);
        }
    }

    Vec2 hammerAt_ = warden.m_Body.Position + Vec2{28.0f, 0.0f};
    Vec2 relicAt_ = warden.m_Body.Position + Vec2{-28.0f, 0.0f};
    if (!spots_.empty())
        hammerAt_ = spots_.front();
    if (spots_.size() >= 2) {
        relicAt_ = spots_[1];
        for (usize i_ = 1; i_ < spots_.size(); ++i_) {
            if (Distance(spots_[i_], hammerAt_) >= 36.0f) {
                relicAt_ = spots_[i_];
                break;
            }
        }
    }
    hammerAt_ = m_Dungeon.ClampPoint(hammerAt_, 8.0f);
    relicAt_ = m_Dungeon.ClampPoint(relicAt_, 8.0f);

    const ItemInstance hammer_{ItemId::Warhammer, Craftsmanship::Masterwork};
    const ItemInstance relic_{ItemId::WardenReliquary};
    m_Loot.Spawn(hammer_, hammerAt_, false);
    m_Loot.Spawn(relic_, relicAt_, false);
    PushBossEvent(BossEventKind::Reward, hammerAt_, hammer_.Id, hammer_.Quality);
    PushBossEvent(BossEventKind::Reward, relicAt_, relic_.Id, relic_.Quality, ArmorTier::None,
                  InstanceSaleValue(relic_));
}

void Arena::ResolveWardenDefeat(Entity& warden)
{
    warden.m_Alive = false;
    warden.m_Health = 0.0f;
    warden.m_Combat.Phase = ActionPhase::Dead;
    warden.m_Combat.PhaseTime = 0.0f;
    warden.m_Combat.HitTargets.clear();
    warden.m_Body.Velocity = {};
    m_WardenShedQueue.clear();
    m_WardenShedding = false;
    m_WardenShedTime = 0.0f;
    m_WardenRecovering = false;
    warden.m_AiState = EnemyAiState::Idle;
    if (m_BossResolved)
        return;
    m_BossResolved = true;
    m_BossSealed = false;
    m_BossGates.clear();
    if (m_StairsPresent)
        m_StairsUnlocked = true;
    PushEvent(SimEventKind::Death, warden.m_Body.Position);
    PushBossEvent(BossEventKind::Defeat, warden.m_Body.Position);
    PushBossEvent(BossEventKind::Unseal, warden.m_Body.Position);
    SpawnWardenRewards(warden);
    NoteBossDefeat();
}

void Arena::DebugResolveWardenDamage(f32 amount)
{
    Entity* warden_ = FindWarden();
    if (warden_ == nullptr || !warden_->m_Alive)
        return;
    warden_->m_Health = Max(0.0f, warden_->m_Health - Max(0.0f, amount));
    if (warden_->m_Health <= 0.0f)
        ResolveWardenDefeat(*warden_);
    else
        QueueWardenSheds(*warden_);
}

void Arena::DebugSetWardenStamina(f32 stamina)
{
    Entity* warden_ = FindWarden();
    if (warden_ == nullptr)
        return;
    warden_->m_Stamina = Emerald::Clamp(stamina, 0.0f, warden_->m_MaxStamina);
    RefreshExhaustion(warden_->m_Combat, warden_->m_Stamina);
}

void Arena::ResolveGateContainment(Entity& entity, Vec2 before)
{
    if (!m_BossSealed || !entity.m_Alive)
        return;
    const f32 radius_ = entity.m_Body.Radius;
    auto pushOut_ = [&](Vec2& position) {
        for (i32 iter_ = 0; iter_ < 4; ++iter_) {
            bool hitAny_ = false;
            for (const Emerald::Aabb& gate_ : m_BossGates) {
                const auto hit_ = Emerald::Collide(Emerald::Circle{position, radius_}, gate_);
                if (!hit_)
                    continue;
                position -= hit_->Normal * hit_->Depth;
                hitAny_ = true;
            }
            if (!hitAny_)
                break;
        }
    };
    pushOut_(entity.m_Body.Position);
    const bool wasInside_ = IsFullyInsideBoss(before, radius_);
    const bool nowInside_ = IsFullyInsideBoss(entity.m_Body.Position, radius_);
    if (wasInside_ != nowInside_) {
        entity.m_Body.Position = before;
        entity.m_Body.Velocity = {};
        pushOut_(entity.m_Body.Position);
        return;
    }
    for (const Emerald::Aabb& gate_ : m_BossGates) {
        const auto hit_ = Emerald::Collide(Emerald::Circle{entity.m_Body.Position, radius_}, gate_);
        if (!hit_)
            continue;
        const f32 into_ = Emerald::Dot(entity.m_Body.Velocity, hit_->Normal);
        if (into_ > 0.0f)
            entity.m_Body.Velocity -= hit_->Normal * into_;
    }
}

void Arena::UpdateBossChamber(Vec2 playerBefore, const std::vector<Vec2>& enemyBefore)
{
    if (m_PlayMode != PlayMode::Dungeon || !m_PopulateEncounters)
        return;
    const bool wasInside_ = IsFullyInsideBoss(playerBefore, m_Player.m_Body.Radius);
    const bool nowInside_ = IsFullyInsideBoss(m_Player.m_Body.Position, m_Player.m_Body.Radius);
    bool justEngaged_ = false;
    if (!m_BossEngaged && !m_BossResolved && m_Player.m_Alive && !wasInside_ && nowInside_) {
        EngageBoss();
        justEngaged_ = true;
    }
    if (!m_BossSealed)
        return;
    if (!justEngaged_)
        ResolveGateContainment(m_Player, playerBefore);
    const usize tracked_ =
        enemyBefore.size() < m_Enemies.size() ? enemyBefore.size() : m_Enemies.size();
    for (usize i_ = 0; i_ < tracked_; ++i_)
        ResolveGateContainment(m_Enemies[i_], enemyBefore[i_]);
}

void Arena::UpdateWarden(f32 dt, Entity& warden)
{
    TickCombatTimers(warden.m_Combat, dt, warden.m_Poise, warden.m_MaxPoise, 6.0f);
    if (!warden.m_Alive || m_BossResolved) {
        if (!warden.m_Alive && !m_BossResolved)
            ResolveWardenDefeat(warden);
        return;
    }

    warden.RefreshWeight();
    const WeightStats stats_ = warden.Stats();
    RegenStamina(warden.m_Combat, warden.m_Stamina, warden.m_MaxStamina, dt, stats_, false,
                 warden.m_Combat.Phase);
    QueueWardenSheds(warden);
    if (warden.m_Health <= 0.0f) {
        ResolveWardenDefeat(warden);
        return;
    }

    bool shedFinishedThisStep_ = false;
    if (m_WardenShedding) {
        m_WardenShedTime -= dt;
        if (m_WardenShedTime <= 0.0f) {
            ApplyWardenShed(warden);
            shedFinishedThisStep_ = true;
            if (!m_WardenShedQueue.empty() && warden.m_Alive) {
                m_WardenShedding = true;
                m_WardenShedTime = kWardenShedSeconds;
            } else {
                m_WardenShedding = false;
                m_WardenShedTime = 0.0f;
            }
        }
    }

    PerceiveEnemy(warden, false);
    bool seesPlayer_ = warden.m_Ai.Board.SeesTarget;
    Vec2 perceived_ = warden.m_Body.Position;
    if (seesPlayer_)
        perceived_ = warden.m_Ai.Board.LastKnownTarget;
    else if (warden.m_Ai.Board.HasLastKnownTarget)
        perceived_ = warden.m_Ai.Board.LastKnownTarget;
    Vec2 toTarget_ = perceived_ - warden.m_Body.Position;
    f32 dist_ = Length(toTarget_);
    if (warden.m_Combat.Phase == ActionPhase::Idle && seesPlayer_ && dist_ > 0.001f)
        warden.m_Body.Facing = Normalize(toTarget_);
    PerceiveEnemy(warden, false);
    seesPlayer_ = warden.m_Ai.Board.SeesTarget;
    if (seesPlayer_)
        perceived_ = warden.m_Ai.Board.LastKnownTarget;
    else if (warden.m_Ai.Board.HasLastKnownTarget)
        perceived_ = warden.m_Ai.Board.LastKnownTarget;
    toTarget_ = perceived_ - warden.m_Body.Position;
    dist_ = Length(toTarget_);
    m_WardenIntended = WardenMove::None;
    if (m_Player.m_Alive && seesPlayer_ && warden.m_Ai.SelectedAttack != AttackId::UnarmedLight) {
        if (warden.m_Ai.SelectedAttack == AttackId::WardenOverhead)
            m_WardenIntended = WardenMove::Overhead;
        else if (warden.m_Ai.SelectedAttack == AttackId::WardenCleave)
            m_WardenIntended = WardenMove::Cleave;
        else if (warden.m_Ai.SelectedAttack == AttackId::WardenLunge)
            m_WardenIntended = WardenMove::Lunge;
    }
    if (m_WardenIntended == WardenMove::None && m_Player.m_Alive && seesPlayer_)
        m_WardenIntended = ChooseWardenMove(warden.m_Body.Position, perceived_);

    AdvanceCombat(warden.m_Combat, dt);
    if (warden.m_Alive && warden.m_Combat.Phase == ActionPhase::Active)
        ResolveAttack(warden, m_Player);
    if (m_Run.Status == RunStatus::Deceased)
        return;

    const ActionPhase phase_ = warden.m_Combat.Phase;
    const bool attackBusy_ = phase_ == ActionPhase::Startup || phase_ == ActionPhase::Active ||
                             phase_ == ActionPhase::Recovery;
    if (!m_WardenShedding && !m_WardenShedQueue.empty() && !attackBusy_ &&
        (phase_ == ActionPhase::Idle || phase_ == ActionPhase::Brace)) {
        m_WardenShedding = true;
        m_WardenShedTime = kWardenShedSeconds;
    }

    const bool shedBlocksAttack_ =
        m_WardenShedding || !m_WardenShedQueue.empty() || shedFinishedThisStep_;
    const bool canCommit_ = phase_ == ActionPhase::Idle && m_Player.m_Alive && !shedBlocksAttack_;
    if (m_WardenRecovering && canCommit_ && WardenReadyToResume(warden, m_WardenIntended))
        m_WardenRecovering = false;

    if (canCommit_ && !m_WardenRecovering && m_WardenIntended != WardenMove::None) {
        const bool eligible_ =
            warden.m_Ai.SelectedAttackIndex >= 0 &&
            warden.m_Ai.AttackCandidates[warden.m_Ai.SelectedAttackIndex].Eligible;
        if (!WardenCanAfford(warden, m_WardenIntended)) {
            m_WardenRecovering = true;
        } else if (!eligible_) {
            // Shared eligibility can hold the swing for alignment, range, or obstruction.
        } else if (TryStartAttack(warden.m_Combat, warden.m_Stamina,
                                  WardenMoveAttack(m_WardenIntended), warden.Stats(),
                                  warden.m_AttackTimingMultiplier)) {
            PushEvent(SimEventKind::Swing, warden.m_Body.Position);
            EmitNoise(NoiseCategory::WardenHammerImpact, warden.m_Body.Position, warden.m_Id);
            warden.m_Ai.LastAttack = warden.m_Combat.CurrentAttack.Id;
            warden.m_Ai.HasLastAttack = true;
            warden.m_AiState = EnemyAiState::Attack;
        } else {
            m_WardenRecovering = true;
        }
    }

    Vec2 wish_{};
    const ActionPhase moving_ = warden.m_Combat.Phase;
    if (moving_ == ActionPhase::Startup || moving_ == ActionPhase::Active ||
        moving_ == ActionPhase::Recovery) {
        f32 mul_ = warden.m_Combat.CurrentAttack.MoveMul;
        if (warden.m_Combat.CurrentAttack.Id == AttackId::WardenLunge &&
            moving_ == ActionPhase::Startup)
            mul_ = kWardenLungeMoveMul;
        wish_ = warden.m_Body.Facing * mul_;
        warden.m_AiState = EnemyAiState::Attack;
    } else if (m_WardenRecovering || m_WardenShedding || !m_WardenShedQueue.empty()) {
        warden.m_AiState = m_WardenRecovering ? EnemyAiState::Idle : EnemyAiState::Attack;
    } else if (moving_ == ActionPhase::Idle && seesPlayer_ && dist_ > 0.001f) {
        DecideEnemy(warden, warden.m_Ai.NeedsImmediateDecision);
        if (warden.m_AiState == EnemyAiState::CreateDistance)
            wish_ = -Normalize(toTarget_);
        else if (warden.m_AiState == EnemyAiState::Reposition &&
                 warden.m_Ai.Board.HasCombatDestination) {
            const Vec2 delta_ = warden.m_Ai.Board.CombatDestination - warden.m_Body.Position;
            if (LengthSquared(delta_) > 16.0f)
                wish_ = Normalize(delta_);
        } else if (warden.m_AiState == EnemyAiState::HoldPosition ||
                   warden.m_AiState == EnemyAiState::Retreat) {
            wish_ = {};
        } else if (m_WardenIntended == WardenMove::None ||
                   warden.m_AiState == EnemyAiState::Pursue) {
            wish_ = Normalize(toTarget_);
            warden.m_AiState = EnemyAiState::Pursue;
        }
    } else if (moving_ == ActionPhase::Idle &&
               warden.m_Ai.Board.Awareness == AwarenessState::Searching &&
               warden.m_Ai.Board.HasLastKnownTarget && dist_ > 0.001f) {
        wish_ = Normalize(toTarget_);
        warden.m_AiState = EnemyAiState::Investigate;
    }
    if (m_WardenRecovering)
        warden.m_AiState = EnemyAiState::Recovery;
    PerceiveEnemy(warden, false);
    warden.m_Ai.Board.IntendedAttackUnaffordable = m_WardenRecovering;
    EvaluateAiBehaviors(warden.m_Ai.Board, GetAiPersonality(EntityKind::Warden),
                        warden.m_Ai.Candidates);
    warden.m_Ai.Behavior = warden.m_AiState;
    warden.m_Ai.Board.CurrentBehavior = warden.m_AiState;
    warden.m_Ai.CombatCommitted = AiCombatPhaseCommitted(static_cast<u8>(warden.m_Combat.Phase));
    warden.m_Ai.LastDecisionTick = m_SimTick;
    ++warden.m_Ai.DecisionCount;
    MoveEntity(warden, dt, ClampWish(wish_));
}

void Arena::PlaceSanctuaryServices()
{
    m_MerchantPosition = {};
    m_SmelterPosition = {};
    if (m_PlayMode != PlayMode::Dungeon)
        return;
    const Vec2 spawn_ = m_Dungeon.GetStartSpawn();
    m_MerchantPosition = m_Dungeon.ClampPoint(spawn_ + Vec2(-40.0f, 20.0f), 10.0f);
    m_SmelterPosition = m_Dungeon.ClampPoint(spawn_ + Vec2(40.0f, 20.0f), 10.0f);
    if (!IsSanctuary(m_MerchantPosition))
        m_MerchantPosition = spawn_;
    if (!IsSanctuary(m_SmelterPosition))
        m_SmelterPosition = spawn_;
}

ServiceKind Arena::NearbyService() const
{
    if (m_PlayMode != PlayMode::Dungeon || !m_Player.m_Alive)
        return ServiceKind::None;
    const f32 merchantDist_ = Distance(m_Player.m_Body.Position, m_MerchantPosition);
    const f32 smelterDist_ = Distance(m_Player.m_Body.Position, m_SmelterPosition);
    const bool nearMerchant_ = merchantDist_ <= kPlayerLootRange;
    const bool nearSmelter_ = smelterDist_ <= kPlayerLootRange;
    if (nearMerchant_ && nearSmelter_)
        return merchantDist_ <= smelterDist_ ? ServiceKind::Merchant : ServiceKind::Smelter;
    if (nearMerchant_)
        return ServiceKind::Merchant;
    if (nearSmelter_)
        return ServiceKind::Smelter;
    return ServiceKind::None;
}

bool Arena::TryOpenNearbyService()
{
    return OpenService(NearbyService());
}

bool Arena::OpenService(ServiceKind service)
{
    if (service == ServiceKind::None || m_PlayMode != PlayMode::Dungeon || !m_Player.m_Alive)
        return false;
    m_InventoryOpen = false;
    m_InventoryTimeBank = 0.0f;
    m_DescentOpen = false;
    m_OpenService = service;
    return true;
}

void Arena::CloseService()
{
    m_OpenService = ServiceKind::None;
}

bool Arena::BackpackPurchaseWouldSpill(const BackpackSpec& pack) const
{
    if (!m_Player.m_Inventory.HasBackpack())
        return false;
    const Inventory& inventory_ = m_Player.m_Inventory;
    return inventory_.GetBackpack().size() > pack.SlotLimit ||
           inventory_.BackpackContentsWeight() > pack.Capacity + 0.001f;
}

bool Arena::ApplyBackpackPurchase(const BackpackSpec& pack, bool confirmSpill, TradeResult& result)
{
    if (BackpackPurchaseWouldSpill(pack) && !confirmSpill) {
        result = TradeResult::NeedsConfirm;
        return false;
    }
    if (m_Player.m_Inventory.HasBackpack()) {
        DroppedBackpack old_{};
        old_.Dropped = true;
        old_.Spec = m_Player.m_Inventory.GetBackpackSpec();
        Vec2 packAt_ = m_Player.m_Body.Position + Vec2(16.0f, 0.0f);
        packAt_ = m_Dungeon.ClampPoint(packAt_, 10.0f);
        m_Loot.SpawnPack(old_, packAt_, true);
    }
    m_Player.m_Inventory.WearBackpack(pack);
    const std::vector<ItemInstance> spilled_ = m_Player.m_Inventory.SpillOverflow();
    m_Loot.SpillItems(spilled_, m_Player.m_Body.Position, true);
    m_Player.RefreshWeight();
    result = TradeResult::Ok;
    return true;
}

TradeResult Arena::BuyOffer(MerchantOffer& offer, bool generated, usize index, bool confirmSpill)
{
    const CarryObserver watch_(*this);
    if (!offer.Available)
        return TradeResult::Unavailable;
    if (m_Gold + 0.001f < offer.Price)
        return TradeResult::NoGold;
    if (offer.Kind == MerchantOfferKind::Backpack) {
        TradeResult spill_ = TradeResult::Ok;
        if (!ApplyBackpackPurchase(offer.Pack, confirmSpill, spill_))
            return spill_;
        ChangeGold(-offer.Price);
        if (generated)
            m_Merchant.MarkGeneratedSold(index);
        else
            m_Merchant.MarkBuybackSold(index);
        return TradeResult::Ok;
    }
    if (!m_Player.m_Inventory.CanAccept(offer.Item))
        return TradeResult::NoSpace;
    if (!m_Player.m_Inventory.AddCarried(offer.Item))
        return TradeResult::NoSpace;
    ChangeGold(-offer.Price);
    if (generated)
        m_Merchant.MarkGeneratedSold(index);
    else
        m_Merchant.MarkBuybackSold(index);
    m_Player.RefreshWeight();
    return TradeResult::Ok;
}

TradeResult Arena::TryMerchantBuy(usize generatedIndex, bool confirmSpill)
{
    if (m_OpenService != ServiceKind::Merchant)
        return TradeResult::Rejected;
    if (generatedIndex >= m_Merchant.GetGenerated().size())
        return TradeResult::Unavailable;
    MerchantOffer offer_ = m_Merchant.GetGenerated()[generatedIndex];
    return BuyOffer(offer_, true, generatedIndex, confirmSpill);
}

TradeResult Arena::TryMerchantBuyback(usize buybackIndex, bool confirmSpill)
{
    if (m_OpenService != ServiceKind::Merchant)
        return TradeResult::Rejected;
    if (buybackIndex >= m_Merchant.GetBuyback().size())
        return TradeResult::Unavailable;
    MerchantOffer offer_ = m_Merchant.GetBuyback()[buybackIndex];
    return BuyOffer(offer_, false, buybackIndex, confirmSpill);
}

TradeResult Arena::TryMerchantSell(ItemInstance item)
{
    if (m_OpenService != ServiceKind::Merchant)
        return TradeResult::Rejected;
    if (item.Empty() || InstanceIsBound(item))
        return TradeResult::Rejected;
    if (IsTreasure(item.Id)) {
        const ItemInstance taken_ = m_Player.m_Inventory.ExtractItem(item);
        if (taken_.Empty())
            return TradeResult::Rejected;
        ChangeGold(TreasureMerchantPayout(taken_, m_Player.m_Inventory));
        m_Player.RefreshWeight();
        return TradeResult::Ok;
    }
    if (!UsesCraftsmanship(item.Id) && !IsArtifact(item.Id))
        return TradeResult::Rejected;
    const ItemInstance taken_ = m_Player.m_Inventory.ExtractItem(item);
    if (taken_.Empty())
        return TradeResult::Rejected;
    ChangeGold(MerchantResalePayout(taken_));
    m_Merchant.AddBuybackItem(taken_, MerchantPurchasePrice(taken_));
    m_Player.RefreshWeight();
    return TradeResult::Ok;
}

TradeResult Arena::TrySmeltItem(ItemInstance item)
{
    if (m_OpenService != ServiceKind::Smelter)
        return TradeResult::Rejected;
    if (!CanSmelt(item))
        return TradeResult::Rejected;
    const ItemInstance taken_ = m_Player.m_Inventory.ExtractItem(item);
    if (taken_.Empty() || !CanSmelt(taken_)) {
        if (!taken_.Empty())
            m_Player.m_Inventory.AddCarried(taken_);
        return TradeResult::Rejected;
    }
    ChangeGold(SmeltPayout(taken_));
    m_Player.RefreshWeight();
    return TradeResult::Ok;
}

TradeResult Arena::TryCleanseArtifact()
{
    if (m_OpenService != ServiceKind::Smelter)
        return TradeResult::Rejected;
    if (!m_Player.m_Inventory.HasBoundArtifactEquipped())
        return TradeResult::Rejected;
    if (m_Gold + 0.001f < kCurseCleanseCost)
        return TradeResult::NoGold;
    if (!m_Player.m_Inventory.CleanseEquippedArtifact())
        return TradeResult::Rejected;
    ChangeGold(-kCurseCleanseCost);
    m_Player.RefreshWeight();
    return TradeResult::Ok;
}

void Arena::ClearRun()
{
    m_Run = {};
    m_RunEndings = 0;
    m_DescentOpen = false;
    m_StairsPresent = false;
    m_StairsUnlocked = false;
    m_StairPosition = {};
}

void Arena::BeginRun()
{
    BeginRun(MakeRunSeed());
}

void Arena::BeginRun(u64 runSeed)
{
    m_Run = {};
    m_Run.Status = RunStatus::Active;
    m_Run.Seed = runSeed;
    m_Run.FloorIndex = 1;
    m_Run.FloorSeed = DeriveFloorSeed(runSeed, 1);
    m_Run.Stats.FloorReached = 1;
    m_RunEndings = 0;
    m_PlayMode = PlayMode::Dungeon;
    m_DungeonConfig = {};
    m_PopulateEncounters = true;
    m_DungeonSeed = m_Run.FloorSeed;
    m_Dungeon = DungeonFloor::Generate(m_Run.FloorSeed, m_DungeonConfig);
    m_Scenario = Scenario::Organic;
    SetupDungeon();
    m_Run.Stats.GoldRemaining = m_Gold;
    m_Run.Stats.FloorReached = 1;
    ++m_RunEpoch;
}

void Arena::DebugRestartFloor()
{
    const RunState saved_ = m_Run;
    const i32 endings_ = m_RunEndings;
    m_Run.Status = RunStatus::Active;
    m_PopulateEncounters = true;
    m_DungeonSeed = saved_.FloorSeed;
    m_Dungeon = DungeonFloor::Generate(saved_.FloorSeed, m_DungeonConfig);
    m_Scenario = Scenario::Organic;
    SetupDungeon();
    m_Run = saved_;
    m_Run.Status = RunStatus::Active;
    m_Run.Stats.GoldRemaining = m_Gold;
    m_RunEndings = endings_;
    ++m_RunEpoch;
}

bool Arena::ConfirmDescend()
{
    if (!m_DescentOpen || m_Run.Status != RunStatus::Active || !m_StairsUnlocked)
        return false;
    return CommitDescend();
}

void Arena::CancelDescent()
{
    m_DescentOpen = false;
}

bool Arena::CommitDescend()
{
    const Inventory inventory_ = m_Player.m_Inventory;
    const f32 health_ = m_Player.m_Health;
    const f32 stamina_ = m_Player.m_Stamina;
    const f32 poise_ = m_Player.m_Poise;
    const f32 maxHealth_ = m_Player.m_MaxHealth;
    const f32 maxStamina_ = m_Player.m_MaxStamina;
    const f32 maxPoise_ = m_Player.m_MaxPoise;
    const f32 gold_ = m_Gold;

    ++m_Run.FloorIndex;
    m_Run.FloorSeed = DeriveFloorSeed(m_Run.Seed, m_Run.FloorIndex);
    m_Run.Stats.FloorReached = m_Run.FloorIndex;
    m_PopulateEncounters = true;
    m_DungeonSeed = m_Run.FloorSeed;
    m_Dungeon = DungeonFloor::Generate(m_Run.FloorSeed, m_DungeonConfig);
    RebuildFloorContents();

    m_Player.m_Inventory = inventory_;
    m_Player.m_Health = health_;
    m_Player.m_MaxHealth = maxHealth_;
    m_Player.m_Stamina = stamina_;
    m_Player.m_MaxStamina = maxStamina_;
    m_Player.m_Poise = poise_;
    m_Player.m_MaxPoise = maxPoise_;
    m_Player.m_Alive = health_ > 0.0f;
    m_Player.m_Combat = {};
    m_Player.m_Body.Velocity = {};
    m_Player.m_Body.Position = m_Dungeon.GetStartSpawn();
    m_Dungeon.ResolveBody(m_Player.m_Body);
    m_Gold = gold_;
    m_Run.Stats.GoldRemaining = m_Gold;
    m_Player.RefreshWeight();
    NotePeakWeight();
    ++m_RunEpoch;
    return true;
}

void Arena::EndActiveRun()
{
    if (m_Run.Status != RunStatus::Active)
        return;
    m_Run.Status = RunStatus::Deceased;
    ++m_RunEndings;
    m_Player.m_Alive = false;
    if (m_Player.m_Health < 0.0f)
        m_Player.m_Health = 0.0f;
    m_Run.Stats.GoldRemaining = m_Gold;
    m_Run.Stats.FloorReached = m_Run.FloorIndex;
    m_InventoryOpen = false;
    m_InventoryTimeBank = 0.0f;
    m_OpenService = ServiceKind::None;
    m_DescentOpen = false;
    m_Player.m_Combat = {};
    m_Player.m_Body.Velocity = {};
    m_QueuedSwap = false;
    m_SwapPending = false;
    m_SwapFrom = ItemId::None;
    ++m_RunEpoch;
}

void Arena::NoteEnemyDefeat()
{
    if (m_Run.Status != RunStatus::Active)
        return;
    ++m_Run.Stats.EnemiesDefeated;
}

void Arena::NoteBossDefeat()
{
    if (m_Run.Status != RunStatus::Active)
        return;
    ++m_Run.Stats.BossesDefeated;
}

void Arena::NotePeakWeight()
{
    if (m_Run.Status != RunStatus::Active)
        return;
    const f32 weight_ = m_Player.CurrentWeight();
    if (weight_ > m_Run.Stats.PeakCarriedWeight)
        m_Run.Stats.PeakCarriedWeight = weight_;
}

void Arena::ChangeGold(f32 delta)
{
    m_Gold = Max(0.0f, m_Gold + delta);
    if (m_Run.Status != RunStatus::Active)
        return;
    if (delta > 0.0f)
        m_Run.Stats.GoldEarned += delta;
    m_Run.Stats.GoldRemaining = m_Gold;
}

int Arena::CountCarriedMasterworks() const
{
    i32 count_ = 0;
    auto add_ = [&](ItemInstance item) {
        if (item.Quality == Craftsmanship::Masterwork)
            ++count_;
    };
    const Inventory& inventory_ = m_Player.m_Inventory;
    add_(inventory_.GetPrimaryWeapon());
    add_(inventory_.GetSecondaryWeapon());
    add_(inventory_.GetEquipped(EquipSlot::Offhand));
    add_(inventory_.GetEquipped(EquipSlot::Armor));
    add_(inventory_.GetArtifact());
    for (ItemInstance item_ : inventory_.GetBackpack())
        add_(item_);
    for (ItemInstance item_ : inventory_.GetOtherCarried())
        add_(item_);
    return count_;
}

void Arena::ObserveCarry(int masterworksBefore)
{
    if (m_Run.Status != RunStatus::Active)
        return;
    const int after_ = CountCarriedMasterworks();
    if (after_ > masterworksBefore)
        m_Run.Stats.MasterworkItemsDiscovered += after_ - masterworksBefore;
    NotePeakWeight();
}

Arena::CarryObserver::CarryObserver(Arena& arena)
    : m_Arena(&arena), m_Before(arena.CountCarriedMasterworks())
{
}

Arena::CarryObserver::~CarryObserver()
{
    if (m_Arena != nullptr)
        m_Arena->ObserveCarry(m_Before);
}

Emerald::Vec2 Arena::ChooseStairPosition() const
{
    const i32 boss_ = m_Dungeon.GetBossRoom();
    const Vec2 spawn_ = m_Dungeon.GetBossSpawn();
    Vec2 best_ = spawn_;
    f32 bestScore_ = -1.0f;
    for (i32 y_ = 0; y_ < m_Dungeon.GetHeight(); ++y_) {
        for (i32 x_ = 0; x_ < m_Dungeon.GetWidth(); ++x_) {
            if (m_Dungeon.RoomIdAt(x_, y_) != boss_ || m_Dungeon.TileAt(x_, y_) != TileKind::Floor)
                continue;
            const Vec2 center_ = m_Dungeon.TileCenter(x_, y_);
            if (!m_Dungeon.CircleFits(center_, 12.0f))
                continue;
            if (!CircleClearsDoor(center_, 12.0f, m_BossDoorAabbs))
                continue;
            const f32 score_ = Distance(center_, spawn_);
            if (score_ > bestScore_) {
                bestScore_ = score_;
                best_ = center_;
            }
        }
    }
    return best_;
}

void Arena::PlaceStaircase()
{
    m_StairsPresent = true;
    m_StairsUnlocked = false;
    m_StairPosition = ChooseStairPosition();
}

bool Arena::IsNearStaircase() const
{
    if (!m_StairsPresent)
        return false;
    return Distance(m_Player.m_Body.Position, m_StairPosition) <= kPlayerLootRange;
}

bool Arena::TryOpenDescent()
{
    if (m_Run.Status != RunStatus::Active || !m_Player.m_Alive || !IsNearStaircase())
        return false;
    if (!m_StairsUnlocked || !m_BossResolved)
        return false;
    m_InventoryOpen = false;
    m_InventoryTimeBank = 0.0f;
    m_OpenService = ServiceKind::None;
    m_DescentOpen = true;
    return true;
}

i32 Arena::CountAbandonedBackpacks() const
{
    i32 count_ = 0;
    for (const GroundPack& pack_ : m_Loot.GetPacks()) {
        if (pack_.Alive)
            ++count_;
    }
    return count_;
}

DescentBrief Arena::MakeDescentBrief() const
{
    DescentBrief brief_{};
    brief_.NextFloor = m_Run.FloorIndex > 0 ? m_Run.FloorIndex + 1 : 1;
    brief_.HasEquippedBackpack = m_Player.m_Inventory.HasBackpack();
    if (brief_.HasEquippedBackpack)
        brief_.BackpackName = m_Player.m_Inventory.GetBackpackSpec().Name;
    brief_.AbandonedBackpacks = CountAbandonedBackpacks();
    brief_.GoldCarried = m_Gold;
    brief_.Encumbrance = m_Player.Stats().Tier;
    return brief_;
}

} // namespace Graveweight
