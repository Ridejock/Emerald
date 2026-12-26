#include "NationUnborn/TacticalAi.h"

#include "NationUnborn/Combat.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Pathfinding.h"

#include <algorithm>
#include <map>

namespace NationUnborn {

namespace {

bool OccupiedByOwnOrVisible(const PlanningContext& context, Hex hex, i32 ignoreId)
{
    for (const OwnUnitView& unit_ : context.m_View.m_OwnUnits) {
        if (unit_.m_Id != ignoreId && unit_.m_Hex == hex)
            return true;
    }
    for (const VisibleEnemyView& enemy_ : context.m_View.m_VisibleEnemies) {
        if (enemy_.m_Hex == hex)
            return true;
    }
    return false;
}

std::vector<Hex> BlockedFor(const PlanningContext& context, i32 moverId)
{
    std::vector<Hex> blocked_;
    for (const OwnUnitView& unit_ : context.m_View.m_OwnUnits) {
        if (unit_.m_Id != moverId)
            blocked_.push_back(unit_.m_Hex);
    }
    for (const VisibleEnemyView& enemy_ : context.m_View.m_VisibleEnemies)
        blocked_.push_back(enemy_.m_Hex);
    std::sort(blocked_.begin(), blocked_.end(), [](Hex a, Hex b) {
        if (a.m_Q != b.m_Q)
            return a.m_Q < b.m_Q;
        return a.m_R < b.m_R;
    });
    return blocked_;
}

PathResult PlanVisiblePath(const PlanningContext& context, const OwnUnitView& unit, Hex dest)
{
    PathQuery query_;
    query_.m_Start = unit.m_Hex;
    query_.m_Goal = dest;
    query_.m_Blocked = BlockedFor(context, unit.m_Id);
    return FindPath(context.MapScenario(), context.m_Rules, query_);
}

bool OnRetreatEdge(const PlanningContext& context, Hex hex)
{
    if (!context.Contains(hex))
        return false;
    switch (context.m_RetreatEdge) {
    case MapEdge::West:
        return hex.m_Q == 0;
    case MapEdge::East:
        return hex.m_Q == context.m_Width - 1;
    case MapEdge::North:
        return hex.m_R == 0;
    case MapEdge::South:
        return hex.m_R == context.m_Height - 1;
    }
    return false;
}

Hex NearestRetreatHex(const PlanningContext& context, Hex from)
{
    Hex best_ = from;
    i32 bestDist_ = 1 << 20;
    for (i32 r_ = 0; r_ < context.m_Height; ++r_) {
        for (i32 q_ = 0; q_ < context.m_Width; ++q_) {
            const Hex hex_{q_, r_};
            if (!OnRetreatEdge(context, hex_))
                continue;
            if (!context.m_Rules.IsPassable(context.TerrainAt(hex_)))
                continue;
            const i32 dist_ = Distance(from, hex_);
            const bool betterTie_ =
                hex_.m_Q < best_.m_Q || (hex_.m_Q == best_.m_Q && hex_.m_R < best_.m_R);
            if (dist_ < bestDist_ || (dist_ == bestDist_ && betterTie_)) {
                bestDist_ = dist_;
                best_ = hex_;
            }
        }
    }
    return best_;
}

i32 ScaleWeight(const AiPreset& preset, i32 weight, i32 rating)
{
    const i32 scaled_ = (weight * std::max(rating, 1) * preset.m_RatingScaleBp) / 1000000;
    return std::max(scaled_, 1);
}

bool CanFireAt(const PlanningContext& context, const OwnUnitView& unit,
               const VisibleEnemyView& enemy, Formation formation)
{
    const WeaponRules* weapon_ = context.m_Rules.FindWeapon(unit.m_Type, formation);
    if (weapon_ == nullptr || !CanFireWeapon(*weapon_))
        return false;
    if (unit.m_Ammo < weapon_->m_AmmoCost)
        return false;
    const i32 dist_ = Distance(unit.m_Hex, enemy.m_Hex);
    if (dist_ < 1 || dist_ > weapon_->m_Range)
        return false;
    return HasLineOfSight(context.MapScenario(), context.m_Rules, unit.m_Hex, enemy.m_Hex);
}

const VisibleEnemyView* ChooseTarget(const PlanningContext& context, const OwnUnitView& unit,
                                     Formation formation, bool focusFire, i32 focusId)
{
    const VisibleEnemyView* best_ = nullptr;
    i32 bestDist_ = 1 << 20;
    for (const VisibleEnemyView& enemy_ : context.m_View.m_VisibleEnemies) {
        if (!CanFireAt(context, unit, enemy_, formation))
            continue;
        if (focusFire && focusId != 0 && enemy_.m_Id != focusId)
            continue;
        const i32 dist_ = Distance(unit.m_Hex, enemy_.m_Hex);
        if (best_ == nullptr || dist_ < bestDist_ ||
            (dist_ == bestDist_ && enemy_.m_Id < best_->m_Id)) {
            best_ = &enemy_;
            bestDist_ = dist_;
        }
    }
    if (best_ == nullptr && focusFire && focusId != 0)
        return ChooseTarget(context, unit, formation, false, 0);
    return best_;
}

i32 FocusTargetId(const PlanningContext& context)
{
    i32 bestId_ = 0;
    for (const VisibleEnemyView& enemy_ : context.m_View.m_VisibleEnemies) {
        if (bestId_ == 0 || enemy_.m_Id < bestId_)
            bestId_ = enemy_.m_Id;
    }
    return bestId_;
}

Hex AssignedDestination(const PlanningContext& context, const AiPreset& preset,
                        const OwnUnitView& unit, Hex objective, i32 slot)
{
    Hex dest_ = objective;
    if (preset.m_Coordinated) {
        dest_.m_R = objective.m_R + (slot % 3) - 1;
        if (preset.m_FlankWeight > 0 && slot % 2 == 1)
            dest_.m_Q += unit.m_Side == 1 ? 1 : -1;
        if (!context.Contains(dest_) || !context.m_Rules.IsPassable(context.TerrainAt(dest_)))
            dest_ = objective;
    }
    if (OccupiedByOwnOrVisible(context, dest_, unit.m_Id) && dest_ != unit.m_Hex) {
        Hex best_ = dest_;
        i32 bestDist_ = 1 << 20;
        for (i32 dir_ = 0; dir_ < kFacingCount; ++dir_) {
            const Hex next_ = Neighbor(dest_, dir_);
            if (!context.Contains(next_) || !context.m_Rules.IsPassable(context.TerrainAt(next_)))
                continue;
            if (OccupiedByOwnOrVisible(context, next_, unit.m_Id))
                continue;
            const i32 dist_ = Distance(unit.m_Hex, next_);
            if (dist_ < bestDist_ ||
                (dist_ == bestDist_ &&
                 (next_.m_Q < best_.m_Q || (next_.m_Q == best_.m_Q && next_.m_R < best_.m_R)))) {
                best_ = next_;
                bestDist_ = dist_;
            }
        }
        dest_ = best_;
    }
    if (unit.m_Stalled) {
        Hex best_ = unit.m_Hex;
        i32 bestDist_ = Distance(unit.m_Hex, dest_);
        for (i32 dir_ = 0; dir_ < kFacingCount; ++dir_) {
            const Hex next_ = Neighbor(unit.m_Hex, dir_);
            if (!context.Contains(next_) || !context.m_Rules.IsPassable(context.TerrainAt(next_)))
                continue;
            if (OccupiedByOwnOrVisible(context, next_, unit.m_Id))
                continue;
            const i32 dist_ = Distance(next_, dest_);
            if (dist_ < bestDist_ ||
                (dist_ == bestDist_ &&
                 (next_.m_Q < best_.m_Q || (next_.m_Q == best_.m_Q && next_.m_R < best_.m_R)))) {
                best_ = next_;
                bestDist_ = dist_;
            }
        }
        dest_ = best_;
    }
    if (preset.m_PreferCover) {
        const TerrainRules* here_ = context.m_Rules.FindTerrain(context.TerrainAt(unit.m_Hex));
        const i32 hereCover_ = here_ == nullptr ? 10000 : here_->m_CoverBp;
        Hex cover_ = dest_;
        i32 bestCover_ = 10000;
        for (i32 dir_ = 0; dir_ < kFacingCount; ++dir_) {
            const Hex next_ = Neighbor(dest_, dir_);
            if (!context.Contains(next_) || !context.m_Rules.IsPassable(context.TerrainAt(next_)))
                continue;
            const TerrainRules* terrain_ = context.m_Rules.FindTerrain(context.TerrainAt(next_));
            if (terrain_ == nullptr)
                continue;
            if (terrain_->m_CoverBp < bestCover_ &&
                !OccupiedByOwnOrVisible(context, next_, unit.m_Id)) {
                bestCover_ = terrain_->m_CoverBp;
                cover_ = next_;
            }
        }
        if (bestCover_ < hereCover_ && ScaleWeight(preset, preset.m_CoverWeight, 50) > 0)
            dest_ = cover_;
    }
    return dest_;
}

void PushOrder(OrderSet& orders, const UnitOrder& order, i32 maxActions)
{
    i32 count_ = 0;
    for (const UnitOrder& existing_ : orders.m_Orders) {
        if (existing_.m_UnitId == order.m_UnitId)
            count_ += 1;
    }
    if (count_ < maxActions)
        orders.m_Orders.push_back(order);
}

UnitOrder MakeKind(i32 unitId, OrderKind kind)
{
    UnitOrder order_;
    order_.m_UnitId = unitId;
    order_.m_Kind = kind;
    return order_;
}

void Log(std::vector<AiDecision>& log, i32 unitId, i32 brigadeId, OrderKind kind,
         const std::string& reason)
{
    AiDecision decision_;
    decision_.m_UnitId = unitId;
    decision_.m_BrigadeId = brigadeId;
    decision_.m_Kind = kind;
    decision_.m_Reason = reason;
    log.push_back(decision_);
}

} // namespace

TacticalAi::TacticalAi(AiPreset preset) : m_Preset(std::move(preset))
{
}

AiPlan TacticalAi::Plan(const PlanningContext& context) const
{
    AiPlan plan_;
    plan_.m_Orders.m_Side = context.m_View.m_Side;
    plan_.m_Orders.m_Turn = context.m_View.m_Turn;
    plan_.m_Orders.m_Revision = 1;

    const bool contact_ = !context.m_View.m_VisibleEnemies.empty();
    i32 brigadeIndex_ = 0;
    for (const OwnBrigadeView& brigade_ : context.m_OwnBrigades) {
        BrigadeOrder order_;
        order_.m_BrigadeId = brigade_.m_Id;
        order_.m_Objective = brigade_.m_Objective.m_Q == 0 && brigade_.m_Objective.m_R == 0
                                 ? context.m_Objective.m_Hex
                                 : brigade_.m_Objective;
        if (brigade_.m_Stance == "defend")
            order_.m_Kind = BrigadeOrderKind::Defend;
        else
            order_.m_Kind = BrigadeOrderKind::Advance;
        if (m_Preset.m_ReserveUntilContact && brigadeIndex_ > 0 && !contact_)
            order_.m_Kind = BrigadeOrderKind::HoldReserve;
        if (brigade_.m_Stance == "withdraw")
            order_.m_Kind = BrigadeOrderKind::Withdraw;
        plan_.m_Orders.m_BrigadeOrders.push_back(order_);
        Log(plan_.m_Log, 0, brigade_.m_Id, OrderKind::Hold,
            std::string("brigade ") + BrigadeOrderKindName(order_.m_Kind));
        brigadeIndex_ += 1;
    }

    const i32 focusId_ = m_Preset.m_FocusFire ? FocusTargetId(context) : 0;
    std::vector<OwnUnitView> units_ = context.m_View.m_OwnUnits;
    std::sort(units_.begin(), units_.end(),
              [](const OwnUnitView& a, const OwnUnitView& b) { return a.m_Id < b.m_Id; });

    std::map<i32, i32> brigadeSlot_;
    for (const OwnUnitView& unit_ : units_) {
        if (unit_.m_Routed) {
            Log(plan_.m_Log, unit_.m_Id, unit_.m_Brigade, OrderKind::Hold,
                "routed units keep automatic retreat");
            continue;
        }

        const OwnBrigadeView* brigade_ = context.FindBrigade(unit_.m_Brigade);
        const i32 rating_ = brigade_ == nullptr ? 50 : brigade_->m_CommanderRating;
        Hex objective_ = context.m_Objective.m_Hex;
        BrigadeOrderKind brigadeKind_ = BrigadeOrderKind::Advance;
        if (brigade_ != nullptr) {
            objective_ = brigade_->m_Objective;
            for (const BrigadeOrder& order_ : plan_.m_Orders.m_BrigadeOrders) {
                if (order_.m_BrigadeId == brigade_->m_Id)
                    brigadeKind_ = order_.m_Kind;
            }
        }
        const i32 slot_ = brigadeSlot_[unit_.m_Brigade]++;
        const bool breaking_ = unit_.m_MoraleBand == MoraleBand::Breaking ||
                               unit_.m_Cohesion < context.m_Rules.m_Morale.m_RoutCohesionBelow + 10;
        const bool lowReady_ = unit_.m_Morale < context.m_Rules.m_Recovery.m_RallyReturnMin ||
                               unit_.m_Cohesion < context.m_Rules.m_Recovery.m_RallyReturnMin;

        if (breaking_ && ScaleWeight(m_Preset, m_Preset.m_WithdrawWeight, rating_) > 0) {
            UnitOrder withdraw_ = MakeKind(unit_.m_Id, OrderKind::Withdraw);
            withdraw_.m_Destination = NearestRetreatHex(context, unit_.m_Hex);
            PushOrder(plan_.m_Orders, withdraw_, context.m_Rules.m_MaxActionsPerUnit);
            Log(plan_.m_Log, unit_.m_Id, unit_.m_Brigade, OrderKind::Withdraw,
                "breaking readiness prefers withdrawal");
            continue;
        }
        if (lowReady_ && ScaleWeight(m_Preset, m_Preset.m_RallyWeight, rating_) > 0) {
            PushOrder(plan_.m_Orders, MakeKind(unit_.m_Id, OrderKind::Rally),
                      context.m_Rules.m_MaxActionsPerUnit);
            Log(plan_.m_Log, unit_.m_Id, unit_.m_Brigade, OrderKind::Rally,
                "low morale or cohesion prefers rally");
            continue;
        }

        Formation fightForm_ =
            unit_.m_Type == UnitType::Artillery ? Formation::Deployed : Formation::Line;
        const VisibleEnemyView* target_ =
            ChooseTarget(context, unit_, fightForm_, m_Preset.m_FocusFire, focusId_);
        const VisibleEnemyView* adjacent_ = nullptr;
        for (const VisibleEnemyView& enemy_ : context.m_View.m_VisibleEnemies) {
            if (Distance(unit_.m_Hex, enemy_.m_Hex) == 1 &&
                (adjacent_ == nullptr || enemy_.m_Id < adjacent_->m_Id))
                adjacent_ = &enemy_;
        }

        if (unit_.m_Type == UnitType::Artillery) {
            if (target_ != nullptr) {
                if (unit_.m_Formation != Formation::Deployed) {
                    UnitOrder form_ = MakeKind(unit_.m_Id, OrderKind::Form);
                    form_.m_Formation = Formation::Deployed;
                    PushOrder(plan_.m_Orders, form_, context.m_Rules.m_MaxActionsPerUnit);
                }
                const std::optional<i32> face_ = FacingToward(unit_.m_Hex, target_->m_Hex);
                if (face_.has_value() && *face_ != unit_.m_Facing) {
                    UnitOrder faceOrder_ = MakeKind(unit_.m_Id, OrderKind::Face);
                    faceOrder_.m_Facing = *face_;
                    PushOrder(plan_.m_Orders, faceOrder_, context.m_Rules.m_MaxActionsPerUnit);
                }
                UnitOrder fire_ = MakeKind(unit_.m_Id, OrderKind::Fire);
                fire_.m_TargetId = target_->m_Id;
                PushOrder(plan_.m_Orders, fire_, context.m_Rules.m_MaxActionsPerUnit);
                Log(plan_.m_Log, unit_.m_Id, unit_.m_Brigade, OrderKind::Fire,
                    "deploy and fire at visible enemy " + std::to_string(target_->m_Id));
                continue;
            }
        } else if (target_ != nullptr || adjacent_ != nullptr) {
            if (m_Preset.m_AllowCharge && adjacent_ != nullptr &&
                unit_.m_Formation == Formation::Line &&
                unit_.m_Morale >= context.m_Rules.m_Combat.m_ChargeMoraleMin &&
                unit_.m_Cohesion >= context.m_Rules.m_Combat.m_ChargeCohesionMin &&
                ScaleWeight(m_Preset, m_Preset.m_ChargeWeight, rating_) >=
                    ScaleWeight(m_Preset, m_Preset.m_FireWeight, rating_) / 4) {
                UnitOrder charge_ = MakeKind(unit_.m_Id, OrderKind::Charge);
                charge_.m_TargetId = adjacent_->m_Id;
                PushOrder(plan_.m_Orders, charge_, context.m_Rules.m_MaxActionsPerUnit);
                Log(plan_.m_Log, unit_.m_Id, unit_.m_Brigade, OrderKind::Charge,
                    "charge visible adjacent enemy " + std::to_string(adjacent_->m_Id));
                continue;
            }
            if (unit_.m_Formation != Formation::Line) {
                UnitOrder form_ = MakeKind(unit_.m_Id, OrderKind::Form);
                form_.m_Formation = Formation::Line;
                PushOrder(plan_.m_Orders, form_, context.m_Rules.m_MaxActionsPerUnit);
            }
            const VisibleEnemyView* fireTarget_ = target_ != nullptr ? target_ : adjacent_;
            if (fireTarget_ != nullptr) {
                const std::optional<i32> face_ = FacingToward(unit_.m_Hex, fireTarget_->m_Hex);
                if (face_.has_value() && *face_ != unit_.m_Facing) {
                    UnitOrder faceOrder_ = MakeKind(unit_.m_Id, OrderKind::Face);
                    faceOrder_.m_Facing = *face_;
                    PushOrder(plan_.m_Orders, faceOrder_, context.m_Rules.m_MaxActionsPerUnit);
                }
                if (CanFireAt(context, unit_, *fireTarget_, Formation::Line) ||
                    CanFireAt(context, unit_, *fireTarget_, unit_.m_Formation)) {
                    UnitOrder fire_ = MakeKind(unit_.m_Id, OrderKind::Fire);
                    fire_.m_TargetId = fireTarget_->m_Id;
                    PushOrder(plan_.m_Orders, fire_, context.m_Rules.m_MaxActionsPerUnit);
                    Log(plan_.m_Log, unit_.m_Id, unit_.m_Brigade, OrderKind::Fire,
                        "fire at visible enemy " + std::to_string(fireTarget_->m_Id));
                    continue;
                }
            }
        }

        Hex dest_ = objective_;
        if (brigadeKind_ == BrigadeOrderKind::HoldReserve)
            dest_ = unit_.m_Hex;
        else if (brigadeKind_ == BrigadeOrderKind::Defend)
            dest_ = objective_;
        else if (brigadeKind_ == BrigadeOrderKind::Withdraw)
            dest_ = NearestRetreatHex(context, unit_.m_Hex);
        dest_ = AssignedDestination(context, m_Preset, unit_, dest_, slot_);

        if (unit_.m_Type == UnitType::Artillery && unit_.m_Formation != Formation::Limbered) {
            UnitOrder form_ = MakeKind(unit_.m_Id, OrderKind::Form);
            form_.m_Formation = Formation::Limbered;
            PushOrder(plan_.m_Orders, form_, context.m_Rules.m_MaxActionsPerUnit);
            Log(plan_.m_Log, unit_.m_Id, unit_.m_Brigade, OrderKind::Form,
                "limber artillery before relocation");
            continue;
        } else if (unit_.m_Type == UnitType::Infantry && m_Preset.m_UseColumnForMove &&
                   unit_.m_Formation != Formation::Column && dest_ != unit_.m_Hex) {
            UnitOrder form_ = MakeKind(unit_.m_Id, OrderKind::Form);
            form_.m_Formation = Formation::Column;
            PushOrder(plan_.m_Orders, form_, context.m_Rules.m_MaxActionsPerUnit);
        }

        if (dest_ != unit_.m_Hex) {
            const PathResult path_ = PlanVisiblePath(context, unit_, dest_);
            if (path_.m_Found) {
                UnitOrder move_ = MakeKind(unit_.m_Id, OrderKind::Move);
                move_.m_Destination = dest_;
                move_.m_Path = path_.m_Hexes;
                PushOrder(plan_.m_Orders, move_, context.m_Rules.m_MaxActionsPerUnit);
                Log(plan_.m_Log, unit_.m_Id, unit_.m_Brigade, OrderKind::Move,
                    "advance toward assigned hex");
                continue;
            }
        }

        PushOrder(plan_.m_Orders, MakeKind(unit_.m_Id, OrderKind::Hold),
                  context.m_Rules.m_MaxActionsPerUnit);
        Log(plan_.m_Log, unit_.m_Id, unit_.m_Brigade, OrderKind::Hold,
            "no executable action, holding");
    }
    return plan_;
}

} // namespace NationUnborn
