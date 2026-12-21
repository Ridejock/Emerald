#include "Sim/Arena.h"

#include <algorithm>
#include <string>
#include <utility>

#include <Emerald/Math/Math.h>

#include "Sim/Movement.h"
#include "Sim/Rng.h"

namespace Deadweight {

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
        LoadDungeon(m_DungeonSeed, m_DungeonConfig);
        return;
    }
    m_Scenario = Scenario::Organic;
    SetupOrganic();
}

void Arena::EnterSandbox()
{
    m_PlayMode = PlayMode::Sandbox;
    m_Dungeon = {};
    Reset();
}

void Arena::LoadDungeon(u64 seed, DungeonConfig config)
{
    m_PlayMode = PlayMode::Dungeon;
    m_DungeonSeed = seed;
    m_DungeonConfig = config;
    m_Dungeon = DungeonFloor::Generate(seed, config);
    m_Scenario = Scenario::Organic;
    SetupDungeon();
}

void Arena::RerollDungeon()
{
    LoadDungeon(MixSeed(m_DungeonSeed, 0xA11CEu), m_DungeonConfig);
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
    m_Loot.Clear();
    m_Enemies.clear();
    m_FloatingTexts.clear();
    m_Events.clear();
    m_ChestClosed = true;
    m_ChestPosition = {-1000.0f, -1000.0f};
    m_HitStop = 0.0f;
    m_Shake = 0.0f;
    m_QueuedSwap = false;
    m_SwapPending = false;
    m_SwapFrom = ItemId::None;
    m_InventoryOpen = false;
    m_InventoryTimeBank = 0.0f;
    m_Player.RefreshWeight();
}

void Arena::ApplyDungeonLoadout(Scenario scenario)
{
    const u64 seed_ = m_DungeonSeed;
    const DungeonConfig config_ = m_DungeonConfig;
    LoadDungeon(seed_, config_);
    m_Scenario = scenario;
    if (scenario == Scenario::Organic)
        return;
    m_Player.m_Inventory.Clear();
    m_Loot.Clear();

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
    m_ChestClosed = true;
    m_ChestPosition = {680.0f, 110.0f};
    m_HitStop = 0.0f;
    m_Shake = 0.0f;
    m_QueuedSwap = false;
    m_SwapPending = false;
    m_InventoryOpen = false;
    m_InventoryTimeBank = 0.0f;
    m_SwapFrom = ItemId::None;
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
    for (usize i_ = 0; i_ < m_Enemies.size(); ++i_)
        m_Enemies[i_].m_Id = static_cast<u32>(i_ + 1);
}

void Arena::Step(f32 dt, const PlayerCommand& command)
{
    if (dt <= 0.0f)
        return;

    HandleMetaCommands(command);
    if (command.Reset || command.LoadLight || command.LoadHeavy || command.LoadOverloaded)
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

    m_HitStop = Max(0.0f, m_HitStop - dt);
    m_Shake = Max(0.0f, m_Shake - dt * 2.4f);

    for (FloatingText& text_ : m_FloatingTexts) {
        text_.Life -= dt;
        text_.Position.y -= 18.0f * dt;
    }
    m_FloatingTexts.erase(std::remove_if(m_FloatingTexts.begin(), m_FloatingTexts.end(),
                                         [](const FloatingText& text) { return text.Life <= 0.0f; }),
                          m_FloatingTexts.end());

    if (m_HitStop > 0.0f)
        return;

    HandleInventoryCommands(command);
    UpdatePlayer(dt, command);
    UpdateEnemies(dt);
    SeparateEntities();
    FinishMove(m_Player);
    for (Entity& enemy_ : m_Enemies)
        FinishMove(enemy_);
    ConstrainLoot();
    RefreshAllWeights();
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
    if (!m_InventoryOpen || !CanEditEquipment())
        return false;
    if (!m_Player.m_Inventory.TransferItem(item))
        return false;
    m_Player.RefreshWeight();
    return true;
}

bool Arena::TryInventoryDrop(ItemId item)
{
    if (!m_InventoryOpen || !CanEditEquipment())
        return false;
    const ItemId dropped_ = m_Player.m_Inventory.DropItem(item);
    if (dropped_ == ItemId::None)
        return false;
    m_Loot.Spawn(dropped_, m_Player.m_Body.Position + m_Player.m_Body.Facing * 22.0f);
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
    const bool swapPressed_ = command.SwapWeapon || command.SelectPrimary || command.SelectSecondary;
    if (swapPressed_ && !m_SwapPending) {
        const bool onPrimary_ =
            m_Player.m_Inventory.GetActiveWeapon() == m_Player.m_Inventory.GetPrimaryWeapon();
        const ItemId incoming_ = command.SelectPrimary
                                     ? m_Player.m_Inventory.GetPrimaryWeapon()
                                     : (command.SelectSecondary || onPrimary_
                                            ? m_Player.m_Inventory.GetSecondaryWeapon()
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
        const ItemId incoming_ = m_Player.m_Inventory.GetActiveWeapon() ==
                                         m_Player.m_Inventory.GetPrimaryWeapon()
                                     ? m_Player.m_Inventory.GetSecondaryWeapon()
                                     : m_Player.m_Inventory.GetPrimaryWeapon();
        m_QueuedSwap = false;
        if (incoming_ != ItemId::None)
            BeginWeaponSwap(incoming_);
    }
    if (command.Drop) {
        const ItemId dropped_ = m_Player.m_Inventory.DropLast();
        if (dropped_ != ItemId::None) {
            Vec2 dropAt_ = m_Player.m_Body.Position + m_Player.m_Body.Facing * 22.0f;
            if (m_PlayMode == PlayMode::Dungeon)
                dropAt_ = m_Dungeon.ClampPoint(dropAt_, 8.0f);
            m_Loot.Spawn(dropped_, dropAt_);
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
            m_Loot.SpawnPack(dropped_, packAt_);
            PushEvent(SimEventKind::Drop, m_Player.m_Body.Position);
            PushText(m_Player.m_Body.Position, "ESCAPE", {0.45f, 0.95f, 0.70f, 1.0f});
        }
    }
    if (command.Interact)
        TryLootNearby();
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
        }
    } else if (canAct_ && !m_Player.m_Combat.Blocking && play_.HeavyAttack) {
        if (TryStartAttack(m_Player.m_Combat, m_Player.m_Stamina, m_Player.HeavyAttack(), stats_,
                           m_Player.m_AttackTimingMultiplier)) {
            m_Player.m_Body.Velocity +=
                m_Player.m_Body.Facing * m_Player.m_Combat.CurrentAttack.LungeImpulse;
            PushEvent(SimEventKind::Swing, m_Player.m_Body.Position);
        }
    } else if (canAct_ && !m_Player.m_Combat.Blocking && play_.LightAttack) {
        if (TryStartAttack(m_Player.m_Combat, m_Player.m_Stamina, m_Player.LightAttack(), stats_,
                           m_Player.m_AttackTimingMultiplier)) {
            m_Player.m_Body.Velocity +=
                m_Player.m_Body.Facing * m_Player.m_Combat.CurrentAttack.LungeImpulse;
            PushEvent(SimEventKind::Swing, m_Player.m_Body.Position);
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
        std::sort(candidates_.begin(), candidates_.end(), [](const Candidate& a, const Candidate& b) {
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
    if (m_Player.m_Combat.Phase == ActionPhase::Dodge || m_Player.m_Combat.Phase == ActionPhase::Brace ||
        m_Player.m_Combat.Phase == ActionPhase::Stagger)
        wish_ = {};

    MoveEntity(m_Player, dt, wish_);
}

void Arena::UpdateEnemies(f32 dt)
{
    for (Entity& enemy_ : m_Enemies)
        UpdateEnemy(dt, enemy_);
}

void Arena::UpdateEnemy(f32 dt, Entity& enemy)
{
    TickCombatTimers(enemy.m_Combat, dt, enemy.m_Poise, enemy.m_MaxPoise, 6.0f);
    if (!enemy.m_Alive)
        return;

    enemy.RefreshWeight();
    const WeightStats& stats_ = enemy.Stats();
    RegenStamina(enemy.m_Combat, enemy.m_Stamina, enemy.m_MaxStamina, dt, stats_, false,
                 enemy.m_Combat.Phase);

    UpdateGreed(enemy);

    Vec2 toPlayer_ = m_Player.m_Body.Position - enemy.m_Body.Position;
    const f32 dist_ = Length(toPlayer_);
    if (dist_ > 0.001f && enemy.m_Combat.Phase == ActionPhase::Idle)
        enemy.m_Body.Facing = Normalize(toPlayer_);

    const AttackDef& light_ = enemy.LightAttack();
    const bool canAct_ = enemy.m_Combat.Phase == ActionPhase::Idle && m_Player.m_Alive;
    if (canAct_ && enemy.m_Combat.AttackCooldown <= 0.0f &&
        dist_ < light_.Reach + m_Player.m_Body.Radius + 6.0f) {
        const AttackDef& swing_ =
            enemy.m_Kind == EntityKind::Skeleton ? enemy.HeavyAttack() : enemy.LightAttack();
        if (TryStartAttack(enemy.m_Combat, enemy.m_Stamina, swing_, stats_,
                           enemy.m_AttackTimingMultiplier)) {
            enemy.m_Body.Velocity += enemy.m_Body.Facing * enemy.m_Combat.CurrentAttack.LungeImpulse;
            PushEvent(SimEventKind::Swing, enemy.m_Body.Position);
            enemy.m_Combat.AttackCooldown = enemy.m_Kind == EntityKind::Skeleton ? 0.85f : 0.55f;
        }
    }

    AdvanceCombat(enemy.m_Combat, dt);
    if (enemy.m_Combat.Phase == ActionPhase::Active)
        ResolveAttack(enemy, m_Player);

    Vec2 wish_{};
    if (enemy.m_Combat.Phase == ActionPhase::Startup || enemy.m_Combat.Phase == ActionPhase::Active ||
        enemy.m_Combat.Phase == ActionPhase::Recovery)
        wish_ = enemy.m_Body.Facing * enemy.m_Combat.CurrentAttack.MoveMul;
    if (enemy.m_Combat.Phase == ActionPhase::Idle && m_Player.m_Alive) {
        if (enemy.m_Kind == EntityKind::Goblin || enemy.m_Kind == EntityKind::Rat) {
            const Vec2 side_{-enemy.m_Body.Facing.y, enemy.m_Body.Facing.x};
            if ((enemy.m_Inventory.HasBackpack() || !enemy.m_Inventory.GetOtherCarried().empty()) &&
                dist_ < 90.0f) {
                // 6 escape: run away from the player while slowed by the new load.
                wish_ = -enemy.m_Body.Facing;
            }
            else if (dist_ > 78.0f)
                wish_ = enemy.m_Body.Facing;
            else if (dist_ < 42.0f)
                wish_ = -enemy.m_Body.Facing * 0.4f + side_ * 0.8f;
            else
                wish_ = side_;
        } else if (dist_ > 36.0f) {
            wish_ = enemy.m_Body.Facing;
        }
        wish_ = ClampWish(wish_);
    }

    MoveEntity(enemy, dt, wish_);
}

void Arena::UpdateGreed(Entity& enemy)
{
    if (!enemy.m_Greed.SeeksLoot || enemy.m_Combat.Phase != ActionPhase::Idle)
        return;

    GroundItem* nearestItem_ =
        m_Loot.FindNearest(enemy.m_Body.Position, enemy.m_Greed.NoticeRange, enemy.m_Greed.MinGreedValue);
    GroundPack* nearestPack_ = m_Loot.FindNearestPack(enemy.m_Body.Position, enemy.m_Greed.NoticeRange,
                                                      enemy.m_Greed.MinGreedValue);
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
            const ItemId stolen_ = m_Loot.StealBestFromPack(
                enemy.m_Inventory, *nearestPack_, enemy.CarryCapacity(), thief_);
            if (stolen_ != ItemId::None) {
                enemy.RefreshWeight();
                PushEvent(SimEventKind::Pickup, enemy.m_Body.Position, GetItem(stolen_).Weight);
                PushText(enemy.m_Body.Position, "STEAL", {0.55f, 0.90f, 0.40f, 1.0f});
            }
        } else if (enemy.CanCarry(GetItem(nearestItem_->Id).Weight) &&
                   m_Loot.TryPickupOne(enemy.m_Inventory, *nearestItem_)) {
            enemy.RefreshWeight();
            PushEvent(SimEventKind::Pickup, enemy.m_Body.Position, GetItem(nearestItem_->Id).Weight);
            PushText(enemy.m_Body.Position, "STEAL", {0.55f, 0.90f, 0.40f, 1.0f});
        }
        return;
    }

    if (Distance(enemy.m_Body.Position, m_Player.m_Body.Position) > enemy.m_Greed.CautionPlayerRange)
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
    ApplyAttackHit(attacker, defender, attack_);
    RememberHitTarget(attacker.m_Combat, defender.m_Id);
    attacker.m_Combat.AttackConnected = true;
}

void Arena::ApplyAttackHit(Entity& attacker, Entity& defender, const AttackDef& attack)
{
    const f32 damage_ = attack.Damage;
    const f32 knock_ = attack.Knockback;
    const f32 poise_ = attack.Stagger;
    const HitOutcome outcome_ =
        ApplyHit(defender.m_Combat, defender.m_Health, defender.m_Stamina, defender.m_Poise, defender.m_MaxPoise,
                 defender.m_Body.Velocity, defender.m_Body.Position, defender.m_Body.Facing,
                 attacker.m_Body.Position, damage_, knock_, poise_, defender.m_StaggerResist,
                 defender.Stats(), defender.m_Inventory, attack.Heavy, attack.GuardBreak,
                 attack.GuardStaminaMult);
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
        PushEvent(SimEventKind::Death, defender.m_Body.Position);
        DropEntityLoot(defender);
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
        ApplyHit(m_Player.m_Combat, m_Player.m_Health, m_Player.m_Stamina, m_Player.m_Poise, m_Player.m_MaxPoise,
                 m_Player.m_Body.Velocity, m_Player.m_Body.Position, m_Player.m_Body.Facing, from, damage,
                 80.0f, 8.0f, m_Player.m_StaggerResist, m_Player.Stats(), m_Player.m_Inventory, false);
    if (outcome_.Killed)
        m_Player.m_Alive = false;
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
    m_Player.m_Inventory.AddCarried(item);
    m_Player.RefreshWeight();
}

void Arena::DebugEquipPlayerItem(ItemId item)
{
    m_Player.m_Inventory.AddCarried(item);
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

void Arena::SpawnGroundItem(ItemId item, Vec2 position)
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
    m_Enemies.push_back(rat_);
    return m_Enemies.size() - 1;
}

void Arena::DebugKillEnemy(usize index)
{
    Entity* enemy_ = DebugEnemy(index);
    if (enemy_ == nullptr || !enemy_->m_Alive)
        return;
    enemy_->m_Alive = false;
    enemy_->m_Health = 0.0f;
    enemy_->m_Combat.Phase = ActionPhase::Dead;
    DropEntityLoot(*enemy_);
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

bool Arena::TryLootNearby()
{
    bool looted_ = false;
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

    const u32 taken_ = m_Loot.PickupNearby(m_Player.m_Inventory, m_Player.m_Body.Position, kPlayerLootRange,
                                           0.0f);
    if (taken_ > 0) {
        looted_ = true;
        auto tryEquip_ = [this](ItemId item) {
            if (IsWeapon(item) && (m_Player.m_Inventory.GetPrimaryWeapon() == ItemId::None ||
                                   m_Player.m_Inventory.GetSecondaryWeapon() == ItemId::None))
                m_Player.m_Inventory.EquipFromBackpack(item);
            else if (IsArmor(item) && m_Player.m_Inventory.GetEquipped(EquipSlot::Armor) == ItemId::None)
                m_Player.m_Inventory.EquipFromBackpack(item);
            else if (GetItem(item).Kind == ItemKind::Offhand &&
                     m_Player.m_Inventory.GetEquipped(EquipSlot::Offhand) == ItemId::None)
                m_Player.m_Inventory.EquipFromBackpack(item);
        };
        const std::vector<ItemId> held_ = m_Player.m_Inventory.GetBackpack();
        for (ItemId item_ : held_)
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
        m_Loot.SpawnPack(dropped_, dropAt_);
    const std::vector<ItemId> loose_ = entity.m_Inventory.DumpOtherCarried();
    if (!loose_.empty())
        m_Loot.SpawnMany(loose_, dropAt_);
    entity.RefreshWeight();
}

} // namespace Deadweight
