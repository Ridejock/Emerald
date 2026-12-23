#pragma once

// Headless single-arena world. Systems (movement, combat, weight, loot, entities) live beside
// this class; Arena only steps them, runs simple AI, and records events for presentation.

#include <string>
#include <vector>

#include <Emerald/Math/Vec4.h>

#include "Sim/Ai/AiCombat.h"
#include "Sim/Ai/AiInspector.h"
#include "Sim/Ai/AiPerception.h"
#include "Sim/Ai/AiTactics.h"
#include "Sim/Dungeon.h"
#include "Sim/Economy.h"
#include "Sim/Encounters.h"
#include "Sim/Entity.h"
#include "Sim/Merchant.h"
#include "Sim/Run.h"
#include "Sim/Warden.h"
#include "Sim/Weight.h"

namespace Graveweight {

inline constexpr f32 kPlayerRadius = 12.0f;
inline constexpr f32 kFixedStep = 1.0f / 120.0f;
inline constexpr f32 kInventoryTimeScale = 0.5f;

enum class Scenario : u8 {
    Organic,
    Light,
    HeavyArmor,
    Overloaded,
    Skirmisher,
    Adventurer,
    Juggernaut
};
enum class PlayMode : u8 { Sandbox, Dungeon };
enum class ServiceKind : u8 { None, Merchant, Smelter };

enum class TradeResult : u8 { Ok, Rejected, NeedsConfirm, NoGold, NoSpace, Unavailable };

enum class SimEventKind : u8 {
    Swing,
    Hit,
    Block,
    Dodge,
    Brace,
    Loot,
    Drop,
    Hurt,
    Death,
    Pickup,
    Stagger
};

struct SimEvent {
    SimEventKind Kind = SimEventKind::Hit;
    Emerald::Vec2 Position{};
    f32 Amount = 0.0f;
};

struct PlayerCommand {
    Emerald::Vec2 Move{};
    Emerald::Vec2 Aim{1.0f, 0.0f};
    bool HasAim = false;
    bool LightAttack = false;
    bool HeavyAttack = false;
    bool Dodge = false;
    bool Block = false;
    bool Interact = false;
    bool Drop = false;
    bool DesperateEscape = false;
    bool UseConsumable = false;
    bool ToggleSword = false;
    bool ToggleShield = false;
    bool ToggleArmor = false;
    bool LoadLight = false;
    bool LoadHeavy = false;
    bool LoadOverloaded = false;
    bool Reset = false;
    bool SwapWeapon = false;
    bool SelectPrimary = false;
    bool SelectSecondary = false;
    bool InventoryOpen = false;
};

struct FloatingText {
    Emerald::Vec4 Color{1.0f, 1.0f, 1.0f, 1.0f};
    Emerald::Vec2 Position{};
    std::string Text;
    f32 Life = 0.0f;
};

class Arena {
public:
    Arena();

    void Reset();
    void LoadScenario(Scenario scenario);
    void LoadDungeon(u64 seed, DungeonConfig config = {}, bool populateEncounters = false);
    void EnterSandbox();
    void RerollDungeon();
    void Step(f32 dt, const PlayerCommand& command);

    [[nodiscard]] const Entity& GetPlayer() const { return m_Player; }
    [[nodiscard]] const Inventory& GetInventory() const { return m_Player.m_Inventory; }
    [[nodiscard]] const std::vector<Entity>& GetEnemies() const { return m_Enemies; }
    [[nodiscard]] const std::vector<GroundItem>& GetGroundItems() const
    {
        return m_Loot.GetItems();
    }
    [[nodiscard]] const std::vector<GroundPack>& GetGroundPacks() const
    {
        return m_Loot.GetPacks();
    }
    [[nodiscard]] const std::vector<FloatingText>& GetFloatingTexts() const
    {
        return m_FloatingTexts;
    }
    [[nodiscard]] const std::vector<SimEvent>& GetEvents() const { return m_Events; }
    void ClearEvents() { m_Events.clear(); }

    [[nodiscard]] WeightStats GetPlayerStats() const { return m_Player.Stats(); }
    [[nodiscard]] f32 GetPlayerWeight() const { return m_Player.m_Weight.TotalWeight(); }
    [[nodiscard]] bool IsChestClosed() const { return m_ChestClosed; }
    [[nodiscard]] Emerald::Vec2 GetChestPosition() const { return m_ChestPosition; }
    [[nodiscard]] bool IsPlayerDead() const { return !m_Player.m_Alive; }
    [[nodiscard]] bool IsArenaClear() const;
    [[nodiscard]] f32 GetHitStop() const { return m_HitStop; }
    [[nodiscard]] f32 GetShake() const { return m_Shake; }
    [[nodiscard]] Scenario GetScenario() const { return m_Scenario; }
    [[nodiscard]] PlayMode GetPlayMode() const { return m_PlayMode; }
    [[nodiscard]] bool IsDungeonMode() const { return m_PlayMode == PlayMode::Dungeon; }
    [[nodiscard]] const DungeonFloor& GetDungeon() const { return m_Dungeon; }
    [[nodiscard]] u64 GetDungeonSeed() const { return m_DungeonSeed; }
    [[nodiscard]] Emerald::Vec2 GetWorldSize() const;
    [[nodiscard]] i32 FindRoomAt(Emerald::Vec2 position) const;
    [[nodiscard]] bool IsWalkable(Emerald::Vec2 position) const;
    [[nodiscard]] bool IsSanctuary(Emerald::Vec2 position) const;
    [[nodiscard]] RoomState GetRoomState(i32 roomId) const;
    [[nodiscard]] i32 CountRoomsInState(RoomState state) const;
    [[nodiscard]] const std::vector<ChestSpawn>& GetChests() const { return m_Chests; }
    [[nodiscard]] i32 LivingEnemiesInRoom(i32 roomId) const;
    [[nodiscard]] i32 SurvivingOriginalEnemies(i32 roomId) const;
    [[nodiscard]] bool PopulatesEncounters() const { return m_PopulateEncounters; }
    [[nodiscard]] bool HasLineOfSight(Emerald::Vec2 from, Emerald::Vec2 to) const;
    [[nodiscard]] i32 WalkableTileDistance(Emerald::Vec2 from, Emerald::Vec2 to) const;
    [[nodiscard]] EnemyAiState GetEnemyAiState(usize index) const;
    [[nodiscard]] const AiRuntime* GetEnemyAiRuntime(usize index) const;
    [[nodiscard]] AiInspectorSnapshot CaptureAiInspector(usize index) const;
    [[nodiscard]] const std::vector<NoiseEvent>& GetNoiseEvents() const { return m_NoiseEvents; }
    [[nodiscard]] u32 GetSimTick() const { return m_SimTick; }
    [[nodiscard]] f32 GetSimTime() const { return m_SimTime; }
    [[nodiscard]] bool IsInventoryOpen() const { return m_InventoryOpen; }
    [[nodiscard]] bool CanEditEquipment() const;
    void SetInventoryOpen(bool open);
    bool TryInventoryEquip(ItemId item);
    bool TryInventoryEquip(ItemInstance item);
    bool TryInventoryUnequip(EquipSlot slot);
    bool TryInventoryTransfer(ItemId item);
    bool TryInventoryTransfer(ItemInstance item);
    bool TryInventoryDrop(ItemId item);
    bool TryInventoryDrop(ItemInstance item);
    [[nodiscard]] StatPreview PreviewCurrentStats() const;
    [[nodiscard]] StatPreview PreviewEquip(ItemId item) const;
    [[nodiscard]] StatPreview PreviewEquip(ItemInstance item) const;
    [[nodiscard]] StatPreview PreviewUnequip(EquipSlot slot) const;
    [[nodiscard]] StatPreview PreviewPickup(ItemInstance item) const;
    [[nodiscard]] f32 DiscardWeightToAvoidOverloaded(f32 afterWeight, f32 capacity) const;
    [[nodiscard]] bool CanAccessWornBackpackContents() const;

    void DebugSetPlayerPosition(Emerald::Vec2 position);
    void DebugSetEnemyPosition(usize index, Emerald::Vec2 position);
    void DebugSetPlayerFacing(Emerald::Vec2 facing);
    void DebugHurtPlayer(f32 damage, Emerald::Vec2 from);
    bool DebugForcePlayerHit(usize enemyIndex);
    void DebugGivePlayerItem(ItemId item);
    void DebugGivePlayerItem(ItemInstance item);
    void DebugEquipPlayerItem(ItemId item);
    void DebugEquipPlayerItem(ItemInstance item);
    void SpawnGroundItem(ItemInstance item, Emerald::Vec2 position);
    void DebugSetPlayerStamina(f32 stamina);
    [[nodiscard]] bool IsPlayerSwapping() const
    {
        return m_Player.m_Combat.Phase == ActionPhase::Swap;
    }
    void SpawnGroundItem(ItemId item, Emerald::Vec2 position);
    void SpawnGroundPack(const DroppedBackpack& pack, Emerald::Vec2 position);
    usize DebugSpawnRat(Emerald::Vec2 position);
    usize DebugSpawnGoblin(Emerald::Vec2 position);
    void DebugKillEnemy(usize index);
    void DebugKillAllEnemies();
    void DebugWakeAllEnemies();
    [[nodiscard]] usize LivingEnemyCount() const;
    Entity* DebugEnemy(usize index);
    [[nodiscard]] const FloorPopulation& GetPopulation() const { return m_Population; }
    [[nodiscard]] f32 GetGold() const { return m_Gold; }
    [[nodiscard]] ServiceKind GetOpenService() const { return m_OpenService; }
    [[nodiscard]] bool IsServiceOpen() const { return m_OpenService != ServiceKind::None; }
    [[nodiscard]] Emerald::Vec2 GetMerchantPosition() const { return m_MerchantPosition; }
    [[nodiscard]] Emerald::Vec2 GetSmelterPosition() const { return m_SmelterPosition; }
    [[nodiscard]] const MerchantStock& GetMerchantStock() const { return m_Merchant; }
    [[nodiscard]] bool HasSanctuaryServices() const { return m_PlayMode == PlayMode::Dungeon; }
    [[nodiscard]] ServiceKind NearbyService() const;
    bool TryOpenNearbyService();
    bool OpenService(ServiceKind service);
    void CloseService();
    TradeResult TryMerchantBuy(usize generatedIndex, bool confirmSpill = false);
    TradeResult TryMerchantBuyback(usize buybackIndex, bool confirmSpill = false);
    TradeResult TryMerchantSell(ItemInstance item);
    TradeResult TrySmeltItem(ItemInstance item);
    TradeResult TryCleanseArtifact();
    [[nodiscard]] bool BackpackPurchaseWouldSpill(const BackpackSpec& pack) const;
    void DebugSetGold(f32 gold);
    void DebugSetPlayerHealth(f32 health);

    [[nodiscard]] bool IsBossEngaged() const { return m_BossEngaged; }
    [[nodiscard]] bool IsBossSealed() const { return m_BossSealed; }
    [[nodiscard]] bool IsBossResolved() const { return m_BossResolved; }
    [[nodiscard]] bool IsWardenRecovering() const { return m_WardenRecovering; }
    [[nodiscard]] bool IsWardenShedding() const { return m_WardenShedding; }
    [[nodiscard]] f32 WardenShedTimeLeft() const { return m_WardenShedTime; }
    [[nodiscard]] int WardenShedsQueued() const
    {
        return static_cast<int>(m_WardenShedQueue.size());
    }
    [[nodiscard]] WardenMove GetWardenIntendedMove() const { return m_WardenIntended; }
    [[nodiscard]] const std::vector<ArmorTier>& GetAppliedSheds() const
    {
        return m_WardenAppliedSheds;
    }
    [[nodiscard]] const std::vector<ShedPlate>& GetShedPlates() const { return m_ShedPlates; }
    [[nodiscard]] const std::vector<Emerald::Aabb>& GetBossGates() const { return m_BossGates; }
    [[nodiscard]] const std::vector<Emerald::Aabb>& GetBossEntrance() const
    {
        return m_BossDoorAabbs;
    }
    [[nodiscard]] const std::vector<BossEvent>& GetBossEvents() const { return m_BossLog; }
    [[nodiscard]] BossHudState GetBossHud() const;
    [[nodiscard]] WardenTelegraph GetWardenTelegraph() const;
    [[nodiscard]] bool ShouldWarnBossSeal() const;
    [[nodiscard]] bool IsBossEntranceTile(i32 x, i32 y) const;
    [[nodiscard]] bool IsFullyInsideBoss(Emerald::Vec2 position, f32 radius) const;
    [[nodiscard]] bool AttackCrossesBossGate(Emerald::Vec2 attacker, f32 attackerRadius,
                                             Emerald::Vec2 defender, f32 defenderRadius) const;
    void DebugEngageBoss();
    void DebugResolveWardenDamage(f32 amount);
    void DebugSetWardenStamina(f32 stamina);
    [[nodiscard]] Entity* DebugWarden();
    [[nodiscard]] const Entity* GetWarden() const;

    // Run lifecycle. LoadDungeon stays the legacy floor loader and does not start a run.
    void BeginRun();
    void BeginRun(u64 runSeed);
    bool ConfirmDescend();
    void CancelDescent();
    [[nodiscard]] bool IsRunActive() const { return m_Run.Status == RunStatus::Active; }
    [[nodiscard]] bool IsRunDeceased() const { return m_Run.Status == RunStatus::Deceased; }
    [[nodiscard]] RunStatus GetRunStatus() const { return m_Run.Status; }
    [[nodiscard]] const RunState& GetRun() const { return m_Run; }
    [[nodiscard]] const RunStatistics& GetRunStatistics() const { return m_Run.Stats; }
    [[nodiscard]] u64 GetRunSeed() const { return m_Run.Seed; }
    [[nodiscard]] i32 GetFloorIndex() const { return m_Run.FloorIndex; }
    [[nodiscard]] u64 GetFloorSeed() const { return m_Run.FloorSeed; }
    [[nodiscard]] i32 GetRunEndings() const { return m_RunEndings; }
    [[nodiscard]] u32 GetRunEpoch() const { return m_RunEpoch; }
    [[nodiscard]] bool IsDescentOpen() const { return m_DescentOpen; }
    [[nodiscard]] bool HasStaircase() const { return m_StairsPresent; }
    [[nodiscard]] bool IsStaircaseUnlocked() const { return m_StairsUnlocked; }
    [[nodiscard]] Emerald::Vec2 GetStaircasePosition() const { return m_StairPosition; }
    [[nodiscard]] bool IsNearStaircase() const;
    [[nodiscard]] DescentBrief MakeDescentBrief() const;
    [[nodiscard]] i32 CountAbandonedBackpacks() const;

private:
    void SetupOrganic();
    void SetupDungeon();
    void RebuildFloorContents();
    void ClearRun();
    void DebugRestartFloor();
    bool CommitDescend();
    void EndActiveRun();
    void NoteEnemyDefeat();
    void NoteBossDefeat();
    void NotePeakWeight();
    void ChangeGold(f32 delta);
    void ObserveCarry(int masterworksBefore);
    [[nodiscard]] int CountCarriedMasterworks() const;
    void PlaceStaircase();
    [[nodiscard]] Emerald::Vec2 ChooseStairPosition() const;
    bool TryOpenDescent();
    void PopulateDungeonFloor();
    void ApplyDungeonLoadout(Scenario scenario);
    void ConstrainLoot();
    void SpawnEnemies();
    void HandleMetaCommands(const PlayerCommand& command);
    void HandleInventoryCommands(const PlayerCommand& command);
    void UpdatePlayer(f32 dt, const PlayerCommand& command);
    void UpdateEnemies(f32 dt);
    void UpdateEnemy(f32 dt, Entity& enemy);
    void UpdateDungeonEnemy(f32 dt, Entity& enemy);
    void UpdateGreed(Entity& enemy);
    void InitEnemyAi(Entity& enemy);
    void PerceiveEnemy(Entity& enemy, bool sandbox);
    void SampleEnemyPerception(Entity& enemy, bool sandbox, bool immediate);
    void WritePerceptionBlackboard(Entity& enemy);
    void UpdateCombatObservation(Entity& enemy);
    void EvaluateEnemyAttacks(Entity& enemy);
    void RefreshCombatPositioning(Entity& enemy);
    void UpdatePersonalityState(Entity& enemy);
    void RefreshRetreatDestination(Entity& enemy);
    [[nodiscard]] bool CombatDestinationValid(const Entity& enemy, Emerald::Vec2 destination) const;
    [[nodiscard]] f32 NearestOtherActorDistance(const Entity& enemy, Emerald::Vec2 point) const;
    bool TryCommitEnemyAttack(Entity& enemy, const AttackDef& attack, f32 cooldown);
    void DecideEnemy(Entity& enemy, bool criticalEvent);
    [[nodiscard]] bool AiShouldPerceive(const Entity& enemy, bool immediate) const;
    void ExecuteDungeonBehavior(f32 dt, Entity& enemy);
    void ExecuteSandboxBehavior(f32 dt, Entity& enemy);
    [[nodiscard]] bool EnemyTargetValid(u32 targetId) const;
    [[nodiscard]] bool EnemyWantsRecovery(const Entity& enemy) const;
    [[nodiscard]] bool EnemyCanAffordAttack(const Entity& enemy) const;
    [[nodiscard]] bool EnemyDetectsPlayer(const Entity& enemy) const;
    [[nodiscard]] bool EnemyHearsCombatNoise(const Entity& enemy) const;
    [[nodiscard]] bool EnemyHasVisualContact(const Entity& enemy) const;
    [[nodiscard]] bool EnemyHasProximityContact(const Entity& enemy) const;
    [[nodiscard]] bool PerceptionLineOfSight(Emerald::Vec2 from, Emerald::Vec2 to) const;
    [[nodiscard]] bool PerceptionInRange(Emerald::Vec2 from, Emerald::Vec2 to, f32 range) const;
    [[nodiscard]] f32 PerceptionTileSize() const;
    [[nodiscard]] bool LootVisibleToEnemy(const Entity& enemy, Emerald::Vec2 lootPosition) const;
    void RefreshRememberedLoot(Entity& enemy);
    void BeginLocalSearch(Entity& enemy);
    void AdvanceLocalSearch(Entity& enemy);
    [[nodiscard]] Emerald::Vec2 ResolveSearchDestination(const Entity& enemy) const;
    void RefreshEnemyNavigation(Entity& enemy, Emerald::Vec2 target);
    void BroadcastCombatNoise(Emerald::Vec2 position);
    void EmitNoise(NoiseCategory category, Emerald::Vec2 origin, u32 sourceId);
    void ExpireNoiseEvents();
    void NoteEnemyDamaged(Entity& enemy, f32 amount);
    void ClearPerceptionWorld();
    void UpdateFloorProgress();
    void UpdateRoomLifecycle();
    void DiscoverRoom(i32 roomId);
    void RefreshRoomState(i32 roomId);
    void SpawnClearReward(i32 roomId);
    bool TryOpenDungeonChest();
    void ResetFloorProgress();
    [[nodiscard]] bool EnemyIsCarryingLoot(const Entity& enemy) const;
    [[nodiscard]] Emerald::Vec2 SteerEnemy(const Entity& enemy, Emerald::Vec2 target) const;
    [[nodiscard]] Emerald::Vec2 ChooseFleeTarget(const Entity& enemy) const;
    void RememberStolenItem(Entity& enemy, ItemInstance item, bool playerOwned);
    void KeepEnemyOutOfSanctuary(Entity& enemy);
    [[nodiscard]] Emerald::Vec2 SanctuaryHoldPosition() const;
    [[nodiscard]] bool AttackCrossesSanctuary(const Entity& attacker, const Entity& defender) const;
    void ResolveAttack(Entity& attacker, Entity& defender);
    void ApplyAttackHit(Entity& attacker, Entity& defender, const AttackDef& attack);
    void MoveEntity(Entity& entity, f32 dt, Emerald::Vec2 wish);
    void SeparateEntities();
    void FinishMove(Entity& entity);
    void RefreshAllWeights();
    void PushEvent(SimEventKind kind, Emerald::Vec2 position, f32 amount = 0.0f);
    void PushText(Emerald::Vec2 position, std::string text, Emerald::Vec4 color);
    bool TryLootNearby();
    void DropEntityLoot(Entity& entity);

    Entity m_Player;
    std::vector<Entity> m_Enemies;
    LootWorld m_Loot;
    std::vector<FloatingText> m_FloatingTexts;
    std::vector<SimEvent> m_Events;
    Emerald::Vec2 m_ChestPosition{680.0f, 110.0f};
    bool m_ChestClosed = true;
    f32 m_HitStop = 0.0f;
    f32 m_Shake = 0.0f;
    Scenario m_Scenario = Scenario::Organic;
    PlayMode m_PlayMode = PlayMode::Sandbox;
    DungeonFloor m_Dungeon{};
    DungeonConfig m_DungeonConfig{};
    u64 m_DungeonSeed = kDefaultDungeonSeed;
    bool m_PopulateEncounters = false;
    bool m_QueuedSwap = false;
    bool m_SwapPending = false;
    bool m_InventoryOpen = false;
    f32 m_InventoryTimeBank = 0.0f;
    ItemId m_SwapFrom = ItemId::None;
    FloorPopulation m_Population{};
    std::vector<ChestSpawn> m_Chests;
    std::vector<RoomState> m_RoomStates;
    std::vector<u8> m_ClearRewardSpawned;
    bool m_CombatNoiseActive = false;
    Emerald::Vec2 m_CombatNoisePosition{};
    std::vector<NoiseEvent> m_NoiseEvents;
    void BeginWeaponSwap(ItemId incoming);
    void FinishWeaponSwap();
    void AbortWeaponSwap();
    void ClearBossState();
    void CacheBossEntrance();
    void UpdateBossChamber(Emerald::Vec2 playerBefore,
                           const std::vector<Emerald::Vec2>& enemyBefore);
    void EngageBoss();
    void ResolveWardenDefeat(Entity& warden);
    void QueueWardenSheds(Entity& warden);
    void UpdateWarden(f32 dt, Entity& warden);
    void ApplyWardenShed(Entity& warden);
    void SpawnWardenRewards(const Entity& warden);
    void ResolveGateContainment(Entity& entity, Emerald::Vec2 before);
    void PushBossEvent(BossEventKind kind, Emerald::Vec2 position, ItemId item = ItemId::None,
                       Craftsmanship quality = Craftsmanship::Standard,
                       ArmorTier armor = ArmorTier::None, f32 amount = 0.0f);
    [[nodiscard]] Entity* FindWarden();
    [[nodiscard]] const Entity* FindWarden() const;
    void PlaceSanctuaryServices();
    TradeResult BuyOffer(MerchantOffer& offer, bool generated, usize index, bool confirmSpill);
    bool ApplyBackpackPurchase(const BackpackSpec& pack, bool confirmSpill, TradeResult& result);

    class CarryObserver {
    public:
        explicit CarryObserver(Arena& arena);
        ~CarryObserver();
        CarryObserver(const CarryObserver&) = delete;
        CarryObserver& operator=(const CarryObserver&) = delete;

    private:
        Arena* m_Arena = nullptr;
        int m_Before = 0;
    };

    bool m_BossEngaged = false;
    bool m_BossSealed = false;
    bool m_BossResolved = false;
    bool m_WardenRecovering = false;
    bool m_WardenShedding = false;
    f32 m_WardenShedTime = 0.0f;
    int m_WardenStageCommitted = 0;
    WardenMove m_WardenIntended = WardenMove::None;
    std::vector<int> m_WardenShedQueue;
    std::vector<ArmorTier> m_WardenAppliedSheds;
    std::vector<ShedPlate> m_ShedPlates;
    std::vector<Emerald::Aabb> m_BossDoorAabbs;
    std::vector<Emerald::Aabb> m_BossGates;
    std::vector<BossEvent> m_BossLog;
    f32 m_Gold = 0.0f;
    ServiceKind m_OpenService = ServiceKind::None;
    Emerald::Vec2 m_MerchantPosition{};
    Emerald::Vec2 m_SmelterPosition{};
    MerchantStock m_Merchant{};
    RunState m_Run{};
    i32 m_RunEndings = 0;
    u32 m_RunEpoch = 0;
    bool m_DescentOpen = false;
    bool m_StairsPresent = false;
    bool m_StairsUnlocked = false;
    Emerald::Vec2 m_StairPosition{};
    u32 m_SimTick = 0;
    f32 m_SimTime = 0.0f;
};

} // namespace Graveweight
