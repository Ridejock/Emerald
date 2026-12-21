#include "Sim/Entity.h"

namespace Deadweight {

void Entity::RefreshWeight()
{
    Weight.Refresh(Inventory.TotalWeight());
    if (Kind == EntityKind::Player)
        MaxPoise = kBaseMaxPoise + Inventory.PoiseBonus();
}

const AttackDef& Entity::LightAttack() const
{
    if (Kind == EntityKind::Goblin)
        return GetAttack(AttackId::GoblinStab);
    if (Kind == EntityKind::Skeleton)
        return GetAttack(AttackId::SkeletonSlash);
    if (Inventory.GetEquipped(EquipSlot::Weapon) == ItemId::Sword)
        return GetAttack(AttackId::SwordHorizontal);
    return GetAttack(AttackId::UnarmedLight);
}

const AttackDef& Entity::HeavyAttack() const
{
    if (Kind == EntityKind::Goblin)
        return GetAttack(AttackId::GoblinStab);
    if (Kind == EntityKind::Skeleton)
        return GetAttack(AttackId::SkeletonCleave);
    if (Inventory.GetEquipped(EquipSlot::Weapon) == ItemId::Sword)
        return GetAttack(AttackId::SwordOverhead);
    return GetAttack(AttackId::UnarmedHeavy);
}

Entity MakePlayer()
{
    Entity player_{};
    player_.Kind = EntityKind::Player;
    player_.Body.Position = {150.0f, 240.0f};
    player_.Body.Facing = {1.0f, 0.0f};
    player_.Body.Radius = 12.0f;
    player_.MaxHealth = kBaseMaxHealth;
    player_.Health = kBaseMaxHealth;
    player_.MaxStamina = kBaseMaxStamina;
    player_.Stamina = kBaseMaxStamina;
    player_.Weight.BodyWeight = 0.0f;
    player_.Weight.Capacity = kPlayerCapacity;
    player_.SpeedScale = 1.0f;
    player_.StaggerResist = 20.0f;
    player_.Id = kPlayerHitId;
    player_.Inventory.AddToBackpack(ItemId::Sword);
    player_.Inventory.EquipFromBackpack(ItemId::Sword);
    player_.Inventory.AddToBackpack(ItemId::Draught);
    player_.RefreshWeight();
    player_.MaxPoise = kBaseMaxPoise + player_.Inventory.PoiseBonus();
    player_.Poise = player_.MaxPoise;
    return player_;
}

Entity MakeSkeleton(Emerald::Vec2 position)
{
    Entity enemy_{};
    enemy_.Kind = EntityKind::Skeleton;
    enemy_.Body.Position = position;
    enemy_.Body.Facing = {-1.0f, 0.0f};
    enemy_.Body.Radius = 13.0f;
    enemy_.MaxHealth = 48.0f;
    enemy_.Health = 48.0f;
    enemy_.MaxStamina = 80.0f;
    enemy_.Stamina = 80.0f;
    enemy_.Weight.BodyWeight = 28.0f; // rusty mail: Heavy on its own frame
    enemy_.Weight.Capacity = 40.0f;
    enemy_.MaxPoise = 42.0f;
    enemy_.Poise = 42.0f;
    enemy_.SpeedScale = 0.72f;
    enemy_.StaggerResist = 28.0f;
    enemy_.Greed.SeeksLoot = false;
    enemy_.RefreshWeight();
    return enemy_;
}

Entity MakeGoblin(Emerald::Vec2 position)
{
    Entity enemy_{};
    enemy_.Kind = EntityKind::Goblin;
    enemy_.Body.Position = position;
    enemy_.Body.Facing = {-1.0f, 0.0f};
    enemy_.Body.Radius = 10.0f;
    enemy_.MaxHealth = 28.0f;
    enemy_.Health = 28.0f;
    enemy_.MaxStamina = 90.0f;
    enemy_.Stamina = 90.0f;
    enemy_.Weight.BodyWeight = 8.0f;
    enemy_.Weight.Capacity = 20.0f;
    enemy_.MaxPoise = 18.0f;
    enemy_.Poise = 18.0f;
    enemy_.SpeedScale = 1.05f;
    enemy_.StaggerResist = 14.0f;
    enemy_.Greed.SeeksLoot = true;
    enemy_.Greed.NoticeRange = 88.0f;
    enemy_.Greed.PickupRange = 20.0f;
    enemy_.Greed.MinGreedValue = 10.0f; // ignores junk; treasure clears this
    enemy_.Greed.CautionPlayerRange = 70.0f;
    enemy_.RefreshWeight();
    return enemy_;
}

} // namespace Deadweight
