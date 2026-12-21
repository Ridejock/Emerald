#include "Sim/Arena.h"

#include <algorithm>
#include <string>
#include <utility>

#include <Emerald/Math/Math.h>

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
    m_Scenario = Scenario::Organic;
    SetupOrganic();
}

void Arena::LoadScenario(Scenario scenario)
{
    SetupOrganic();
    m_Scenario = scenario;
    m_Player.m_Inventory.Clear();
    m_Loot.Clear();
    m_ChestClosed = true;

    auto giveGear_ = [this](bool equip) {
        // Heavy armor is 52W, so geared scenarios wear an Expedition pack (capacity 60).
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
    }

    if (!m_Player.m_Inventory.AddToBackpack(ItemId::Draught))
        m_Player.m_Inventory.AddOtherCarried(ItemId::Draught);
    m_Player.RefreshWeight();
    m_Player.m_Health = m_Player.m_MaxHealth;
    m_Player.m_Stamina = m_Player.m_MaxStamina;
    m_Player.m_Poise = m_Player.m_MaxPoise;
    m_Player.m_Combat = {};
    m_Player.m_Alive = true;
}

void Arena::SetupOrganic()
{
    m_Player = MakePlayer();
    m_Loot.Clear();
    m_Loot.Spawn(ItemId::Shield, {118.0f, 200.0f});
    m_Loot.Spawn(ItemId::HeavyArmor, {118.0f, 280.0f});
    m_FloatingTexts.clear();
    m_Events.clear();
    m_ChestClosed = true;
    m_ChestPosition = {680.0f, 110.0f};
    m_HitStop = 0.0f;
    m_Shake = 0.0f;
    SpawnEnemies();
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
    RefreshAllWeights();
}

void Arena::HandleMetaCommands(const PlayerCommand& command)
{
    if (command.Reset) {
        Reset();
        return;
    }
    if (command.LoadLight)
        LoadScenario(Scenario::Light);
    else if (command.LoadHeavy)
        LoadScenario(Scenario::HeavyArmor);
    else if (command.LoadOverloaded)
        LoadScenario(Scenario::Overloaded);
}

void Arena::HandleInventoryCommands(const PlayerCommand& command)
{
    if (!m_Player.m_Alive)
        return;
    if (command.ToggleSword)
        m_Player.m_Inventory.ToggleGear(ItemId::Sword);
    if (command.ToggleShield)
        m_Player.m_Inventory.ToggleGear(ItemId::Shield);
    if (command.ToggleArmor)
        m_Player.m_Inventory.ToggleGear(ItemId::HeavyArmor);
    if (command.Drop) {
        const ItemId dropped_ = m_Player.m_Inventory.DropLast();
        if (dropped_ != ItemId::None) {
            m_Loot.Spawn(dropped_, m_Player.m_Body.Position + m_Player.m_Body.Facing * 22.0f);
            PushEvent(SimEventKind::Drop, m_Player.m_Body.Position);
            PushText(m_Player.m_Body.Position, "DROP", {0.95f, 0.82f, 0.35f, 1.0f});
        }
    }
    if (command.DesperateEscape) {
        const DroppedBackpack dropped_ = m_Player.m_Inventory.DropBackpack();
        if (dropped_.Dropped) {
            m_Loot.SpawnPack(dropped_, m_Player.m_Body.Position);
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

    const bool canAct_ = m_Player.m_Combat.Phase == ActionPhase::Idle;
    m_Player.m_Combat.Blocking = command.Block && canAct_;

    if (command.Dodge && CanDodgeCancel(m_Player.m_Combat)) {
        if (TryStartDodge(m_Player.m_Combat, m_Player.m_Stamina, m_Player.m_Body.Facing,
                          m_Player.m_Body.Velocity, command.Move, stats_)) {
            PushEvent(stats_.DodgeIsBrace ? SimEventKind::Brace : SimEventKind::Dodge,
                      m_Player.m_Body.Position);
        }
    } else if (canAct_ && !m_Player.m_Combat.Blocking && command.HeavyAttack) {
        if (TryStartAttack(m_Player.m_Combat, m_Player.m_Stamina, m_Player.HeavyAttack(), stats_,
                           m_Player.m_AttackTimingMultiplier))
            PushEvent(SimEventKind::Swing, m_Player.m_Body.Position);
    } else if (canAct_ && !m_Player.m_Combat.Blocking && command.LightAttack) {
        if (TryStartAttack(m_Player.m_Combat, m_Player.m_Stamina, m_Player.LightAttack(), stats_,
                           m_Player.m_AttackTimingMultiplier))
            PushEvent(SimEventKind::Swing, m_Player.m_Body.Position);
    }

    AdvanceCombat(m_Player.m_Combat, dt);
    if (m_Player.m_Combat.Phase == ActionPhase::Active) {
        for (Entity& enemy_ : m_Enemies)
            ResolveAttack(m_Player, enemy_);
    }

    Vec2 wish_ = ClampWish(command.Move);
    if (m_Player.m_Combat.Phase == ActionPhase::Idle) {
        if (command.HasAim && LengthSquared(command.Aim) > 0.01f)
            m_Player.m_Body.Facing = Normalize(command.Aim);
        else if (LengthSquared(wish_) > 0.01f)
            m_Player.m_Body.Facing = Normalize(wish_);
    }
    if (m_Player.m_Combat.Blocking)
        wish_ *= 0.45f;
    if (m_Player.m_Combat.Phase != ActionPhase::Idle && m_Player.m_Combat.Phase != ActionPhase::Dodge)
        wish_ *= (stats_.Tier == WeightTier::Light) ? 0.35f : 0.12f;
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
            PushEvent(SimEventKind::Swing, enemy.m_Body.Position);
            enemy.m_Combat.AttackCooldown = enemy.m_Kind == EntityKind::Skeleton ? 0.85f : 0.55f;
        }
    }

    AdvanceCombat(enemy.m_Combat, dt);
    if (enemy.m_Combat.Phase == ActionPhase::Active)
        ResolveAttack(enemy, m_Player);

    Vec2 wish_{};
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
                 defender.Stats(), defender.m_Inventory, attack.Heavy);
    if (!outcome_.Landed)
        return;

    if (outcome_.Killed)
        defender.m_Alive = false;

    if (attack.Heavy)
        m_HitStop = kHeavyHitStopSeconds;
    else
        m_HitStop = Max(m_HitStop, kLightHitStopSeconds);
    m_Shake = attack.Heavy ? 0.55f : 0.28f;
    if (outcome_.Blocked)
        PushEvent(SimEventKind::Block, defender.m_Body.Position, outcome_.Damage);
    PushEvent(defender.m_Kind == EntityKind::Player ? SimEventKind::Hurt : SimEventKind::Hit,
              defender.m_Body.Position, outcome_.Damage);
    if (outcome_.Staggered)
        PushEvent(SimEventKind::Stagger, defender.m_Body.Position);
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
    ResolveBodyWalls(entity.m_Body);
}

void Arena::RefreshAllWeights()
{
    m_Player.RefreshWeight();
    for (Entity& enemy_ : m_Enemies)
        enemy_.RefreshWeight();
}

bool Arena::IsArenaClear() const
{
    return LivingEnemyCount() == 0;
}

void Arena::DebugSetPlayerPosition(Vec2 position)
{
    m_Player.m_Body.Position = position;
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

void Arena::DebugSetPlayerStamina(f32 stamina)
{
    m_Player.m_Stamina = Emerald::Clamp(stamina, 0.0f, m_Player.m_MaxStamina);
    RefreshExhaustion(m_Player.m_Combat, m_Player.m_Stamina);
    if (m_Player.m_Stamina <= 0.0f)
        m_Player.m_Combat.StaminaRegenDelay = kStaminaRegenDelaySeconds;
}

void Arena::SpawnGroundItem(ItemId item, Vec2 position)
{
    m_Loot.Spawn(item, position);
}

void Arena::SpawnGroundPack(const DroppedBackpack& pack, Vec2 position)
{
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
        PushEvent(SimEventKind::Loot, m_Player.m_Body.Position);
    }
    if (looted_)
        m_Player.RefreshWeight();
    return looted_;
}

void Arena::DropEntityLoot(Entity& entity)
{
    const DroppedBackpack dropped_ = entity.m_Inventory.DropBackpack();
    if (dropped_.Dropped)
        m_Loot.SpawnPack(dropped_, entity.m_Body.Position);
    const std::vector<ItemId> loose_ = entity.m_Inventory.DumpOtherCarried();
    if (!loose_.empty())
        m_Loot.SpawnMany(loose_, entity.m_Body.Position);
    entity.RefreshWeight();
}

} // namespace Deadweight
