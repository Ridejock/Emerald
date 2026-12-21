#include "Sim/Entity.h"

namespace Deadweight {

void Entity::RefreshWeight()
{
    m_Weight.Refresh(m_Inventory.EquippedWeight(), m_Inventory.BackpackWeight(),
                     m_Inventory.OtherCarriedWeight(),
                     m_Inventory.ArmorWeight() + m_Weight.FrameWeight);
    if (m_Kind == EntityKind::Player)
        m_MaxPoise = kBaseMaxPoise + m_Inventory.PoiseBonus();
}

const AttackDef& Entity::LightAttack() const
{
    if (m_Kind == EntityKind::Goblin)
        return GetAttack(AttackId::GoblinStab);
    if (m_Kind == EntityKind::Skeleton)
        return GetAttack(AttackId::SkeletonSlash);
    if (m_Inventory.GetEquipped(EquipSlot::Weapon) == ItemId::Sword)
        return GetAttack(AttackId::SwordHorizontal);
    return GetAttack(AttackId::UnarmedLight);
}

const AttackDef& Entity::HeavyAttack() const
{
    if (m_Kind == EntityKind::Goblin)
        return GetAttack(AttackId::GoblinStab);
    if (m_Kind == EntityKind::Skeleton)
        return GetAttack(AttackId::SkeletonCleave);
    if (m_Inventory.GetEquipped(EquipSlot::Weapon) == ItemId::Sword)
        return GetAttack(AttackId::SwordOverhead);
    return GetAttack(AttackId::UnarmedHeavy);
}

Entity MakePlayer()
{
    Entity player_{};
    player_.m_Kind = EntityKind::Player;
    player_.m_Body.Position = {150.0f, 240.0f};
    player_.m_Body.Facing = {1.0f, 0.0f};
    player_.m_Body.Radius = 12.0f;
    player_.m_MaxHealth = kBaseMaxHealth;
    player_.m_Health = kBaseMaxHealth;
    player_.m_MaxStamina = kBaseMaxStamina;
    player_.m_Stamina = kBaseMaxStamina;
    player_.m_Weight.FrameWeight = 0.0f;
    player_.m_Weight.Capacity = kPlayerCapacity;
    player_.m_SpeedScale = 1.0f;
    player_.m_StaggerResist = 20.0f;
    player_.m_Id = kPlayerHitId;
    player_.m_Inventory.AddToBackpack(ItemId::Sword);
    player_.m_Inventory.EquipFromBackpack(ItemId::Sword);
    player_.m_Inventory.AddToBackpack(ItemId::Draught);
    player_.RefreshWeight();
    player_.m_MaxPoise = kBaseMaxPoise + player_.m_Inventory.PoiseBonus();
    player_.m_Poise = player_.m_MaxPoise;
    return player_;
}

Entity MakeSkeleton(Emerald::Vec2 position)
{
    Entity enemy_{};
    enemy_.m_Kind = EntityKind::Skeleton;
    enemy_.m_Body.Position = position;
    enemy_.m_Body.Facing = {-1.0f, 0.0f};
    enemy_.m_Body.Radius = 13.0f;
    enemy_.m_MaxHealth = 48.0f;
    enemy_.m_Health = 48.0f;
    enemy_.m_MaxStamina = 80.0f;
    enemy_.m_Stamina = 80.0f;
    enemy_.m_Weight.FrameWeight = 28.0f; // rusty mail: Heavy on its own frame
    enemy_.m_Weight.Capacity = 40.0f;
    enemy_.m_Inventory.LeaveWithoutBackpack();
    enemy_.m_MaxPoise = 42.0f;
    enemy_.m_Poise = 42.0f;
    enemy_.m_SpeedScale = 0.72f;
    enemy_.m_StaggerResist = 28.0f;
    enemy_.m_Greed.SeeksLoot = false;
    enemy_.RefreshWeight();
    return enemy_;
}

Entity MakeGoblin(Emerald::Vec2 position)
{
    Entity enemy_{};
    enemy_.m_Kind = EntityKind::Goblin;
    enemy_.m_Body.Position = position;
    enemy_.m_Body.Facing = {-1.0f, 0.0f};
    enemy_.m_Body.Radius = 10.0f;
    enemy_.m_MaxHealth = 28.0f;
    enemy_.m_Health = 28.0f;
    enemy_.m_MaxStamina = 90.0f;
    enemy_.m_Stamina = 90.0f;
    enemy_.m_Weight.FrameWeight = 8.0f;
    enemy_.m_Weight.Capacity = 20.0f;
    enemy_.m_Inventory.LeaveWithoutBackpack();
    enemy_.m_MaxPoise = 18.0f;
    enemy_.m_Poise = 18.0f;
    enemy_.m_SpeedScale = 1.05f;
    enemy_.m_StaggerResist = 14.0f;
    enemy_.m_Greed.SeeksLoot = true;
    enemy_.m_Greed.NoticeRange = 88.0f;
    enemy_.m_Greed.PickupRange = 20.0f;
    enemy_.m_Greed.MinGreedValue = 10.0f; // ignores junk; treasure clears this
    enemy_.m_Greed.CautionPlayerRange = 70.0f;
    enemy_.RefreshWeight();
    return enemy_;
}

} // namespace Deadweight
