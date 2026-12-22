#include "Sim/Entity.h"

#include "Sim/Combat.h"

namespace Graveweight {

StatPreview CaptureStatPreview(const Entity& entity)
{
    StatPreview preview_{};
    preview_.TotalWeight = entity.CurrentWeight();
    preview_.CarryCapacity = entity.CarryCapacity();
    preview_.LoadPercent = entity.Stats().LoadPercent;
    preview_.Tier = entity.Stats().Tier;
    preview_.Defense = entity.m_Inventory.ArmorRating();
    preview_.Mitigation = ArmorMitigation(preview_.Defense);
    preview_.Poise = entity.m_MaxPoise;
    const AttackDef scaled_ =
        ScaleAttack(entity.LightAttack(), entity.Stats(), entity.m_AttackTimingMultiplier);
    preview_.Damage = scaled_.Damage + entity.m_Inventory.DamageBonus();
    preview_.AttackTiming = entity.EffectiveAttackTimingScale();
    preview_.MoveSpeed = entity.Stats().MoveSpeed;
    preview_.StaminaRegen = entity.Stats().StaminaRegenMul;
    preview_.StaminaCostMul = entity.Stats().StaminaCostMul;
    preview_.PackCapacity =
        entity.m_Inventory.HasBackpack() ? entity.m_Inventory.GetBackpackSpec().Capacity : 0.0f;
    return preview_;
}

Entity PreviewInventoryCopy(const Entity& entity)
{
    Entity copy_ = entity;
    copy_.RefreshWeight();
    return copy_;
}

const CreatureDef& GetCreatureDef(CreaturePreset preset)
{
    static constexpr CreatureDef kCreatures[] = {
        {CreaturePreset::Player, "PLAYER", kPlayerCapacity, 0.0f, kBaseMoveSpeed, 1.0f, 1.0f, 1.0f,
         kBaseMaxPoise},
        {CreaturePreset::Rat, "RAT", kRatCapacity, 2.0f, kBaseMoveSpeed * 1.10f, 1.0f, 1.10f, 0.85f,
         kRatMaxPoise},
        {CreaturePreset::Goblin, "GOBLIN", kGoblinCapacity, 8.0f, kBaseMoveSpeed, 1.0f, 1.05f, 0.95f,
         kGoblinMaxPoise},
        {CreaturePreset::Skeleton, "SKELETON", kSkeletonCapacity, 12.0f, kBaseMoveSpeed, 1.0f, 0.72f,
         1.0f, kSkeletonMaxPoise},
        {CreaturePreset::ArmoredKnight, "ARMORED KNIGHT", kArmoredKnightCapacity, 36.0f,
         kBaseMoveSpeed * 0.85f, 1.0f, 0.80f, 1.10f, kHeavyBruiserMaxPoise},
        {CreaturePreset::Ogre, "OGRE", kOgreCapacity, 70.0f, kBaseMoveSpeed * 0.70f, 1.0f, 0.65f,
         1.30f, kHeavyBruiserMaxPoise},
        // Frame 20 and capacity 80 are tuned against Warhammer 20 plus the armor presets
        // (40 / 26 / 14). Effective load falls at each shed, so shared speed and regen rise
        // without a phase-specific movement override. Light armor still lands in Heavy.
        {CreaturePreset::IronWarden, "IRON WARDEN", 80.0f, 20.0f, kBaseMoveSpeed, 1.0f, 1.0f, 1.0f,
         40.0f},
    };
    const usize index_ = static_cast<usize>(preset);
    if (index_ >= sizeof(kCreatures) / sizeof(kCreatures[0]))
        return kCreatures[0];
    return kCreatures[index_];
}

bool Entity::CanCarry(f32 itemWeight) const
{
    return itemWeight > 0.0f && itemWeight <= m_Weight.Capacity;
}

void Entity::RefreshWeight()
{
    m_Weight.Capacity = m_BaseCarryCapacity * m_Inventory.CarryCapacityMul();
    m_Weight.Refresh(m_Inventory.EquippedWeight(), m_Inventory.BackpackWeight(),
                     m_Inventory.OtherCarriedWeight(), m_Inventory.ArmorWeight(),
                     m_Inventory.ArmorAttackTimingMul());
    m_Weight.Stats.StaminaRegenMul *= m_Inventory.CursedStaminaRegenMul();
    m_Weight.Stats.StaminaCostMul *= m_Inventory.CursedStaminaCostMul();
    m_Weight.Stats.DamageMul *= m_Inventory.CursedDamageMul();
    const f32 actionCost_ = m_Inventory.StaminaActionCostMul();
    m_Weight.Stats.StaminaCostMul *= actionCost_;
    m_Weight.Stats.DodgeStaminaCost *= actionCost_;
    m_Weight.Stats.BlockStaminaCost *= actionCost_;
    m_MaxPoise = m_BasePoise + m_Inventory.PoiseBonus();
    if (m_Poise > m_MaxPoise)
        m_Poise = m_MaxPoise;
}

const AttackDef& Entity::LightAttack() const
{
    if (m_Kind == EntityKind::Warden)
        return GetAttack(AttackId::WardenCleave);
    if (m_Kind == EntityKind::Goblin || m_Kind == EntityKind::Rat)
        return GetAttack(AttackId::GoblinStab);
    if (m_Kind == EntityKind::Skeleton)
        return GetAttack(AttackId::SkeletonSlash);
    return GetAttack(LightAttackFor(m_Inventory.GetActiveWeapon()));
}

const AttackDef& Entity::HeavyAttack() const
{
    if (m_Kind == EntityKind::Warden)
        return GetAttack(AttackId::WardenOverhead);
    if (m_Kind == EntityKind::Goblin || m_Kind == EntityKind::Rat)
        return GetAttack(AttackId::GoblinStab);
    if (m_Kind == EntityKind::Skeleton)
        return GetAttack(AttackId::SkeletonCleave);
    return GetAttack(HeavyAttackFor(m_Inventory.GetActiveWeapon()));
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
    const CreatureDef& playerDef_ = GetCreatureDef(CreaturePreset::Player);
    player_.m_Weight.FrameWeight = playerDef_.FrameWeight;
    player_.m_Weight.Capacity = playerDef_.Capacity;
    player_.m_BaseCarryCapacity = playerDef_.Capacity;
    player_.m_Weight.BaseMoveSpeed = playerDef_.BaseMoveSpeed;
    player_.m_Weight.WeightTolerance = playerDef_.WeightTolerance;
    player_.m_SpeedScale = playerDef_.SpeedScale;
    player_.m_AttackTimingMultiplier = playerDef_.AttackTimingMultiplier;
    player_.m_BasePoise = playerDef_.BasePoise;
    player_.m_StaggerResist = 20.0f;
    player_.m_Id = kPlayerHitId;
    player_.m_Inventory.WearBackpack(ExpeditionPack());
    player_.m_Inventory.AddToBackpack(ItemId::Sword);
    player_.m_Inventory.EquipFromBackpack(ItemId::Sword);
    player_.m_Inventory.AddToBackpack(ItemId::Draught);
    player_.RefreshWeight();
    player_.m_MaxPoise = player_.m_BasePoise + player_.m_Inventory.PoiseBonus();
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
    const CreatureDef& skeletonDef_ = GetCreatureDef(CreaturePreset::Skeleton);
    enemy_.m_Weight.FrameWeight = skeletonDef_.FrameWeight;
    enemy_.m_Weight.Capacity = skeletonDef_.Capacity;
    enemy_.m_BaseCarryCapacity = skeletonDef_.Capacity;
    enemy_.m_Weight.BaseMoveSpeed = skeletonDef_.BaseMoveSpeed;
    enemy_.m_Weight.WeightTolerance = skeletonDef_.WeightTolerance;
    enemy_.m_Inventory.LeaveWithoutBackpack();
    enemy_.m_BasePoise = skeletonDef_.BasePoise;
    enemy_.m_MaxPoise = skeletonDef_.BasePoise;
    enemy_.m_Poise = enemy_.m_MaxPoise;
    enemy_.m_SpeedScale = skeletonDef_.SpeedScale;
    enemy_.m_AttackTimingMultiplier = skeletonDef_.AttackTimingMultiplier;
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
    enemy_.m_MaxHealth = 80.0f;
    enemy_.m_Health = 80.0f;
    enemy_.m_MaxStamina = 90.0f;
    enemy_.m_Stamina = 90.0f;
    const CreatureDef& goblinDef_ = GetCreatureDef(CreaturePreset::Goblin);
    enemy_.m_Weight.FrameWeight = goblinDef_.FrameWeight;
    enemy_.m_Weight.Capacity = goblinDef_.Capacity;
    enemy_.m_BaseCarryCapacity = goblinDef_.Capacity;
    enemy_.m_Weight.BaseMoveSpeed = goblinDef_.BaseMoveSpeed;
    enemy_.m_Weight.WeightTolerance = goblinDef_.WeightTolerance;
    enemy_.m_Inventory.LeaveWithoutBackpack();
    enemy_.m_BasePoise = goblinDef_.BasePoise;
    enemy_.m_MaxPoise = goblinDef_.BasePoise;
    enemy_.m_Poise = enemy_.m_MaxPoise;
    enemy_.m_SpeedScale = goblinDef_.SpeedScale;
    enemy_.m_AttackTimingMultiplier = goblinDef_.AttackTimingMultiplier;
    enemy_.m_StaggerResist = 14.0f;
    enemy_.m_Greed.SeeksLoot = true;
    enemy_.m_Greed.NoticeRange = 88.0f;
    enemy_.m_Greed.PickupRange = 20.0f;
    enemy_.m_Greed.MinGreedValue = 10.0f; // ignores junk; treasure clears this
    enemy_.m_Greed.CautionPlayerRange = 70.0f;
    enemy_.RefreshWeight();
    return enemy_;
}

Entity MakeRat(Emerald::Vec2 position)
{
    Entity enemy_{};
    enemy_.m_Kind = EntityKind::Rat;
    enemy_.m_Body.Position = position;
    enemy_.m_Body.Facing = {-1.0f, 0.0f};
    enemy_.m_Body.Radius = 7.0f;
    enemy_.m_MaxHealth = 12.0f;
    enemy_.m_Health = 12.0f;
    enemy_.m_MaxStamina = 60.0f;
    enemy_.m_Stamina = 60.0f;
    const CreatureDef& ratDef_ = GetCreatureDef(CreaturePreset::Rat);
    enemy_.m_Weight.FrameWeight = ratDef_.FrameWeight;
    enemy_.m_Weight.Capacity = ratDef_.Capacity;
    enemy_.m_BaseCarryCapacity = ratDef_.Capacity;
    enemy_.m_Weight.BaseMoveSpeed = ratDef_.BaseMoveSpeed;
    enemy_.m_Weight.WeightTolerance = ratDef_.WeightTolerance;
    enemy_.m_Inventory.LeaveWithoutBackpack();
    enemy_.m_BasePoise = ratDef_.BasePoise;
    enemy_.m_MaxPoise = ratDef_.BasePoise;
    enemy_.m_Poise = enemy_.m_MaxPoise;
    enemy_.m_SpeedScale = ratDef_.SpeedScale;
    enemy_.m_AttackTimingMultiplier = ratDef_.AttackTimingMultiplier;
    enemy_.m_StaggerResist = 6.0f;
    enemy_.m_Greed.SeeksLoot = true;
    enemy_.m_Greed.NoticeRange = 72.0f;
    enemy_.m_Greed.PickupRange = 16.0f;
    enemy_.m_Greed.MinGreedValue = 0.0f;
    enemy_.m_Greed.CautionPlayerRange = 48.0f;
    enemy_.RefreshWeight();
    return enemy_;
}

Entity MakeWarden(Emerald::Vec2 position)
{
    Entity warden_{};
    warden_.m_Kind = EntityKind::Warden;
    warden_.m_Body.Position = position;
    warden_.m_Body.Facing = {-1.0f, 0.0f};
    warden_.m_Body.Radius = 16.0f;
    warden_.m_MaxHealth = 300.0f;
    warden_.m_Health = 300.0f;
    warden_.m_MaxStamina = 100.0f;
    warden_.m_Stamina = 100.0f;
    const CreatureDef& def_ = GetCreatureDef(CreaturePreset::IronWarden);
    warden_.m_Weight.FrameWeight = def_.FrameWeight;
    warden_.m_Weight.Capacity = def_.Capacity;
    warden_.m_BaseCarryCapacity = def_.Capacity;
    warden_.m_Weight.BaseMoveSpeed = def_.BaseMoveSpeed;
    warden_.m_Weight.WeightTolerance = def_.WeightTolerance;
    warden_.m_Inventory.LeaveWithoutBackpack();
    warden_.m_Inventory.OverwriteEquipped(EquipSlot::Weapon, ItemInstance{ItemId::Warhammer});
    warden_.m_Inventory.OverwriteEquipped(EquipSlot::Armor, ItemInstance{ItemId::HeavyArmor});
    warden_.m_BasePoise = def_.BasePoise;
    warden_.m_SpeedScale = def_.SpeedScale;
    warden_.m_AttackTimingMultiplier = def_.AttackTimingMultiplier;
    warden_.m_StaggerResist = 36.0f;
    warden_.m_Greed.SeeksLoot = false;
    warden_.RefreshWeight();
    warden_.m_MaxPoise = warden_.m_BasePoise + warden_.m_Inventory.PoiseBonus();
    warden_.m_Poise = warden_.m_MaxPoise;
    return warden_;
}

void EquipCreatureArmor(Entity& entity, ItemId armor)
{
    EquipCreatureArmor(entity, ItemInstance{armor});
}

void EquipCreatureArmor(Entity& entity, ItemInstance armor)
{
    if (!IsArmor(armor.Id))
        return;
    if (!entity.m_Inventory.AddOtherCarried(armor))
        return;
    if (!entity.m_Inventory.EquipToSlot(armor, EquipSlot::Armor))
        return;
    entity.RefreshWeight();
    entity.m_MaxPoise = entity.m_BasePoise + entity.m_Inventory.PoiseBonus();
    entity.m_Poise = entity.m_MaxPoise;
}

void EquipCreatureGear(Entity& entity, ItemInstance weapon, ItemInstance offhand, ItemInstance armor)
{
    if (IsWeapon(weapon.Id)) {
        entity.m_Inventory.AddOtherCarried(weapon);
        entity.m_Inventory.EquipToSlot(weapon, EquipSlot::Weapon);
    }
    if (GetItem(offhand).Kind == ItemKind::Offhand) {
        entity.m_Inventory.AddOtherCarried(offhand);
        entity.m_Inventory.EquipToSlot(offhand, EquipSlot::Offhand);
    }
    EquipCreatureArmor(entity, armor);
    entity.RefreshWeight();
}

Entity MakeEncounterEnemy(EntityKind kind, Emerald::Vec2 position, ItemId armor)
{
    Entity enemy_ = kind == EntityKind::Skeleton ? MakeSkeleton(position)
                    : kind == EntityKind::Goblin ? MakeGoblin(position)
                                                 : MakeRat(position);
    EquipCreatureArmor(enemy_, armor);
    return enemy_;
}

} // namespace Graveweight
