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
    m_Player.Inventory.Clear();
    m_Loot.Clear();
    m_ChestClosed = true;

    auto giveGear_ = [this](bool equip) {
        m_Player.Inventory.AddToBackpack(ItemId::Sword);
        m_Player.Inventory.AddToBackpack(ItemId::Shield);
        m_Player.Inventory.AddToBackpack(ItemId::HeavyArmor);
        if (equip) {
            m_Player.Inventory.EquipFromBackpack(ItemId::Sword);
            m_Player.Inventory.EquipFromBackpack(ItemId::Shield);
            m_Player.Inventory.EquipFromBackpack(ItemId::HeavyArmor);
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
        for (ItemId item_ : kChestLoot)
            m_Player.Inventory.AddToBackpack(item_);
        break;
    }

    m_Player.Inventory.AddToBackpack(ItemId::Draught);
    m_Player.RefreshWeight();
    m_Player.Health = m_Player.MaxHealth;
    m_Player.Stamina = m_Player.MaxStamina;
    m_Player.Poise = m_Player.MaxPoise;
    m_Player.Combat = {};
    m_Player.Alive = true;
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
        m_Enemies[i_].Id = static_cast<u32>(i_ + 1);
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
    if (!m_Player.Alive)
        return;
    if (command.ToggleSword)
        m_Player.Inventory.ToggleGear(ItemId::Sword);
    if (command.ToggleShield)
        m_Player.Inventory.ToggleGear(ItemId::Shield);
    if (command.ToggleArmor)
        m_Player.Inventory.ToggleGear(ItemId::HeavyArmor);
    if (command.Drop) {
        const ItemId dropped_ = m_Player.Inventory.DropLast();
        if (dropped_ != ItemId::None) {
            m_Loot.Spawn(dropped_, m_Player.Body.Position + m_Player.Body.Facing * 22.0f);
            PushEvent(SimEventKind::Drop, m_Player.Body.Position);
            PushText(m_Player.Body.Position, "DROP", {0.95f, 0.82f, 0.35f, 1.0f});
        }
    }
    if (command.DesperateEscape) {
        const std::vector<ItemId> dropped_ = m_Player.Inventory.DropBackpack();
        if (!dropped_.empty()) {
            m_Loot.SpawnMany(dropped_, m_Player.Body.Position);
            PushEvent(SimEventKind::Drop, m_Player.Body.Position);
            PushText(m_Player.Body.Position, "ESCAPE", {0.45f, 0.95f, 0.70f, 1.0f});
        }
    }
    if (command.Interact)
        TryLootNearby();
    if (command.UseConsumable) {
        const ItemId used_ = m_Player.Inventory.ConsumeFirst();
        if (used_ != ItemId::None) {
            const ItemDef& def_ = GetItem(used_);
            m_Player.Health = Emerald::Min(m_Player.MaxHealth, m_Player.Health + def_.Heal);
            m_Player.Stamina =
                Emerald::Min(m_Player.MaxStamina, m_Player.Stamina + def_.StaminaRestore);
            PushEvent(SimEventKind::Loot, m_Player.Body.Position);
            PushText(m_Player.Body.Position, "DRAUGHT", {0.45f, 0.90f, 0.55f, 1.0f});
        }
    }
    m_Player.RefreshWeight();
}

void Arena::UpdatePlayer(f32 dt, const PlayerCommand& command)
{
    TickCombatTimers(m_Player.Combat, dt, m_Player.Poise, m_Player.MaxPoise, 8.0f);
    if (!m_Player.Alive)
        return;

    const WeightStats& stats_ = m_Player.Stats();
    RegenStamina(m_Player.Stamina, m_Player.MaxStamina, dt, stats_, m_Player.Combat.Blocking,
                 m_Player.Combat.Phase);

    const bool canAct_ = m_Player.Combat.Phase == ActionPhase::Idle;
    m_Player.Combat.Blocking = command.Block && canAct_ && m_Player.Stamina > 1.0f;

    if (command.Dodge && CanDodgeCancel(m_Player.Combat)) {
        if (TryStartDodge(m_Player.Combat, m_Player.Stamina, m_Player.Body.Facing,
                          m_Player.Body.Velocity, command.Move, stats_)) {
            PushEvent(stats_.DodgeIsBrace ? SimEventKind::Brace : SimEventKind::Dodge,
                      m_Player.Body.Position);
        }
    } else if (canAct_ && !m_Player.Combat.Blocking && command.HeavyAttack) {
        if (TryStartAttack(m_Player.Combat, m_Player.Stamina, m_Player.HeavyAttack(), stats_))
            PushEvent(SimEventKind::Swing, m_Player.Body.Position);
    } else if (canAct_ && !m_Player.Combat.Blocking && command.LightAttack) {
        if (TryStartAttack(m_Player.Combat, m_Player.Stamina, m_Player.LightAttack(), stats_))
            PushEvent(SimEventKind::Swing, m_Player.Body.Position);
    }

    AdvanceCombat(m_Player.Combat, dt);
    if (m_Player.Combat.Phase == ActionPhase::Active) {
        for (Entity& enemy_ : m_Enemies)
            ResolveAttack(m_Player, enemy_);
    }

    Vec2 wish_ = ClampWish(command.Move);
    if (m_Player.Combat.Phase == ActionPhase::Idle) {
        if (command.HasAim && LengthSquared(command.Aim) > 0.01f)
            m_Player.Body.Facing = Normalize(command.Aim);
        else if (LengthSquared(wish_) > 0.01f)
            m_Player.Body.Facing = Normalize(wish_);
    }
    if (m_Player.Combat.Blocking)
        wish_ *= 0.45f;
    if (m_Player.Combat.Phase != ActionPhase::Idle && m_Player.Combat.Phase != ActionPhase::Dodge)
        wish_ *= (stats_.Tier == WeightTier::Light) ? 0.35f : 0.12f;
    if (m_Player.Combat.Phase == ActionPhase::Dodge || m_Player.Combat.Phase == ActionPhase::Brace ||
        m_Player.Combat.Phase == ActionPhase::Stagger)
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
    TickCombatTimers(enemy.Combat, dt, enemy.Poise, enemy.MaxPoise, 6.0f);
    if (!enemy.Alive)
        return;

    enemy.RefreshWeight();
    const WeightStats& stats_ = enemy.Stats();
    RegenStamina(enemy.Stamina, enemy.MaxStamina, dt, stats_, false, enemy.Combat.Phase);

    UpdateGreed(enemy);

    Vec2 toPlayer_ = m_Player.Body.Position - enemy.Body.Position;
    const f32 dist_ = Length(toPlayer_);
    if (dist_ > 0.001f && enemy.Combat.Phase == ActionPhase::Idle)
        enemy.Body.Facing = Normalize(toPlayer_);

    const AttackDef& light_ = enemy.LightAttack();
    const bool canAct_ = enemy.Combat.Phase == ActionPhase::Idle && m_Player.Alive;
    if (canAct_ && enemy.Combat.AttackCooldown <= 0.0f &&
        dist_ < light_.Reach + m_Player.Body.Radius + 6.0f) {
        const AttackDef& swing_ =
            enemy.Kind == EntityKind::Skeleton ? enemy.HeavyAttack() : enemy.LightAttack();
        if (TryStartAttack(enemy.Combat, enemy.Stamina, swing_, stats_)) {
            PushEvent(SimEventKind::Swing, enemy.Body.Position);
            enemy.Combat.AttackCooldown = enemy.Kind == EntityKind::Skeleton ? 0.85f : 0.55f;
        }
    }

    AdvanceCombat(enemy.Combat, dt);
    if (enemy.Combat.Phase == ActionPhase::Active)
        ResolveAttack(enemy, m_Player);

    Vec2 wish_{};
    if (enemy.Combat.Phase == ActionPhase::Idle && m_Player.Alive) {
        if (enemy.Kind == EntityKind::Goblin) {
            const Vec2 side_{-enemy.Body.Facing.y, enemy.Body.Facing.x};
            if (!enemy.Inventory.GetBackpack().empty() && dist_ < 90.0f)
                wish_ = dist_ < 70.0f ? side_ * 0.7f - enemy.Body.Facing * 0.2f : enemy.Body.Facing;
            else if (dist_ > 78.0f)
                wish_ = enemy.Body.Facing;
            else if (dist_ < 42.0f)
                wish_ = -enemy.Body.Facing * 0.4f + side_ * 0.8f;
            else
                wish_ = side_;
        } else if (dist_ > 36.0f) {
            wish_ = enemy.Body.Facing;
        }
        wish_ = ClampWish(wish_);
    }

    MoveEntity(enemy, dt, wish_);
}

void Arena::UpdateGreed(Entity& enemy)
{
    if (!enemy.Greed.SeeksLoot || enemy.Combat.Phase != ActionPhase::Idle)
        return;

    GroundItem* nearest_ =
        m_Loot.FindNearest(enemy.Body.Position, enemy.Greed.NoticeRange, enemy.Greed.MinGreedValue);
    if (nearest_ == nullptr)
        return;

    const f32 lootDist_ = Distance(enemy.Body.Position, nearest_->Position);
    if (lootDist_ <= enemy.Body.Radius + enemy.Greed.PickupRange) {
        if (m_Loot.TryPickupOne(enemy.Inventory, *nearest_)) {
            enemy.RefreshWeight();
            PushEvent(SimEventKind::Pickup, enemy.Body.Position, GetItem(nearest_->Id).Weight);
            PushText(enemy.Body.Position, "STEAL", {0.55f, 0.90f, 0.40f, 1.0f});
        }
        return;
    }

    if (Distance(enemy.Body.Position, m_Player.Body.Position) > enemy.Greed.CautionPlayerRange)
        enemy.Body.Facing = SafeFacing(nearest_->Position - enemy.Body.Position);
}

void Arena::ResolveAttack(Entity& attacker, Entity& defender)
{
    if (!defender.Alive)
        return;
    if (AlreadyHitTarget(attacker.Combat, defender.Id))
        return;
    const AttackDef& attack_ = attacker.Combat.CurrentAttack;
    const Hitbox hitbox_ = MakeHitbox(attacker.Body.Position, attacker.Body.Facing, attack_);
    if (!HitboxHits(hitbox_, defender.Body.Position, defender.Body.Radius))
        return;
    ApplyAttackHit(attacker, defender, attack_);
    RememberHitTarget(attacker.Combat, defender.Id);
    attacker.Combat.AttackConnected = true;
}

void Arena::ApplyAttackHit(Entity& attacker, Entity& defender, const AttackDef& attack)
{
    const f32 damage_ = attack.Damage;
    const f32 knock_ = attack.Knockback;
    const f32 poise_ = attack.Stagger;
    const HitOutcome outcome_ =
        ApplyHit(defender.Combat, defender.Health, defender.Stamina, defender.Poise, defender.MaxPoise,
                 defender.Body.Velocity, defender.Body.Position, defender.Body.Facing,
                 attacker.Body.Position, damage_, knock_, poise_, defender.StaggerResist,
                 defender.Stats(), defender.Inventory, attack.Heavy);
    if (!outcome_.Landed)
        return;

    if (outcome_.Killed)
        defender.Alive = false;

    if (attack.Heavy)
        m_HitStop = kHeavyHitStopSeconds;
    else
        m_HitStop = Max(m_HitStop, kLightHitStopSeconds);
    m_Shake = attack.Heavy ? 0.55f : 0.28f;
    if (outcome_.Blocked)
        PushEvent(SimEventKind::Block, defender.Body.Position, outcome_.Damage);
    PushEvent(defender.Kind == EntityKind::Player ? SimEventKind::Hurt : SimEventKind::Hit,
              defender.Body.Position, outcome_.Damage);
    if (outcome_.Staggered)
        PushEvent(SimEventKind::Stagger, defender.Body.Position);
    PushText(defender.Body.Position + Vec2(0.0f, -16.0f),
             outcome_.Blocked ? "BLOCK" : std::to_string(static_cast<int>(outcome_.Damage + 0.5f)),
             outcome_.Blocked ? Vec4{0.55f, 0.80f, 1.0f, 1.0f} : Vec4{1.0f, 0.85f, 0.35f, 1.0f});

    if (outcome_.Killed) {
        PushEvent(SimEventKind::Death, defender.Body.Position);
        DropEntityLoot(defender);
    }
}

void Arena::MoveEntity(Entity& entity, f32 dt, Vec2 wish)
{
    if (!entity.Alive)
        return;
    if (entity.Combat.Phase == ActionPhase::Dodge) {
        IntegrateDodge(entity.Body, dt);
        return;
    }

    WeightStats stats_ = entity.Stats();
    if (entity.Combat.Phase == ActionPhase::Stagger)
        stats_.MoveSpeedMul *= 0.15f;
    AccelerateBody(entity.Body, dt, wish, stats_, entity.SpeedScale);
}

void Arena::SeparateEntities()
{
    for (Entity& enemy_ : m_Enemies) {
        if (enemy_.Alive && m_Player.Alive)
            SeparateBodies(m_Player.Body, enemy_.Body);
    }
    for (usize i_ = 0; i_ < m_Enemies.size(); ++i_) {
        for (usize j_ = i_ + 1; j_ < m_Enemies.size(); ++j_) {
            if (m_Enemies[i_].Alive && m_Enemies[j_].Alive)
                SeparateBodies(m_Enemies[i_].Body, m_Enemies[j_].Body);
        }
    }
}

void Arena::FinishMove(Entity& entity)
{
    if (!entity.Alive)
        return;
    ResolveBodyWalls(entity.Body);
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
    m_Player.Body.Position = position;
}

void Arena::DebugSetEnemyPosition(usize index, Vec2 position)
{
    if (Entity* enemy_ = DebugEnemy(index))
        enemy_->Body.Position = position;
}

void Arena::DebugSetPlayerFacing(Vec2 facing)
{
    m_Player.Body.Facing = SafeFacing(facing);
}

void Arena::DebugHurtPlayer(f32 damage, Vec2 from)
{
    const HitOutcome outcome_ =
        ApplyHit(m_Player.Combat, m_Player.Health, m_Player.Stamina, m_Player.Poise, m_Player.MaxPoise,
                 m_Player.Body.Velocity, m_Player.Body.Position, m_Player.Body.Facing, from, damage,
                 80.0f, 8.0f, m_Player.StaggerResist, m_Player.Stats(), m_Player.Inventory, false);
    if (outcome_.Killed)
        m_Player.Alive = false;
}

bool Arena::DebugForcePlayerHit(usize enemyIndex)
{
    Entity* enemy_ = DebugEnemy(enemyIndex);
    if (enemy_ == nullptr || !enemy_->Alive)
        return false;
    m_Player.Body.Facing = SafeFacing(enemy_->Body.Position - m_Player.Body.Position);
    m_Player.Combat.CurrentAttack = ScaleAttack(m_Player.LightAttack(), m_Player.Stats());
    m_Player.Combat.HeavyAttack = false;
    m_Player.Combat.Phase = ActionPhase::Active;
    m_Player.Combat.AttackConnected = false;
    m_Player.Combat.HitTargets.clear();
    const f32 before_ = enemy_->Health;
    ResolveAttack(m_Player, *enemy_);
    return enemy_->Health < before_;
}

void Arena::DebugGivePlayerItem(ItemId item)
{
    m_Player.Inventory.AddToBackpack(item);
    m_Player.RefreshWeight();
}

void Arena::SpawnGroundItem(ItemId item, Vec2 position)
{
    m_Loot.Spawn(item, position);
}

usize Arena::LivingEnemyCount() const
{
    usize count_ = 0;
    for (const Entity& enemy_ : m_Enemies) {
        if (enemy_.Alive)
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
    if (m_ChestClosed && Distance(m_Player.Body.Position, m_ChestPosition) <= kPlayerLootRange) {
        m_ChestClosed = false;
        for (ItemId item_ : kChestLoot)
            m_Player.Inventory.AddToBackpack(item_);
        PushEvent(SimEventKind::Loot, m_ChestPosition);
        PushText(m_ChestPosition, "LOOT", {0.98f, 0.84f, 0.28f, 1.0f});
        looted_ = true;
    }

    const u32 taken_ = m_Loot.PickupNearby(m_Player.Inventory, m_Player.Body.Position, kPlayerLootRange,
                                           0.0f);
    if (taken_ > 0) {
        looted_ = true;
        PushEvent(SimEventKind::Loot, m_Player.Body.Position);
    }
    if (looted_)
        m_Player.RefreshWeight();
    return looted_;
}

void Arena::DropEntityLoot(Entity& entity)
{
    const std::vector<ItemId> dropped_ = entity.Inventory.DropBackpack();
    if (!dropped_.empty())
        m_Loot.SpawnMany(dropped_, entity.Body.Position);
    entity.RefreshWeight();
}

} // namespace Deadweight
