#include "NationUnborn/RulesProfile.h"

#include "Json.h"
#include "LoadUtil.h"

#include <algorithm>

namespace NationUnborn {

const TerrainRules* RulesProfile::FindTerrain(Terrain terrain) const
{
    for (const TerrainRules& row_ : m_Terrain) {
        if (row_.m_Terrain == terrain)
            return &row_;
    }
    return nullptr;
}

const FormationRules* RulesProfile::FindFormation(Formation formation) const
{
    for (const FormationRules& row_ : m_Formations) {
        if (row_.m_Formation == formation)
            return &row_;
    }
    return nullptr;
}

const WeaponRules* RulesProfile::FindWeapon(UnitType type, Formation formation) const
{
    for (const WeaponRules& row_ : m_Weapons) {
        if (row_.m_UnitType == type && row_.m_Formation == formation)
            return &row_;
    }
    return nullptr;
}

i32 RulesProfile::MoveCost(Terrain terrain) const
{
    const TerrainRules* row_ = FindTerrain(terrain);
    return row_ == nullptr ? 0 : row_->m_MoveCost;
}

bool RulesProfile::IsPassable(Terrain terrain) const
{
    const TerrainRules* row_ = FindTerrain(terrain);
    return row_ != nullptr && row_->m_Passable;
}

i32 RulesProfile::MinPassableMoveCost() const
{
    i32 min_ = 0;
    for (const TerrainRules& row_ : m_Terrain) {
        if (!row_.m_Passable || row_.m_MoveCost <= 0)
            continue;
        if (min_ == 0 || row_.m_MoveCost < min_)
            min_ = row_.m_MoveCost;
    }
    return min_;
}

ContentHash ComputeRulesHash(const RulesProfile& rules)
{
    HashWriter writer_;
    writer_.Text("rules");
    writer_.I32(rules.m_SchemaVersion);
    writer_.Text(rules.m_RulesId);
    writer_.Text(rules.m_RulesVersion);
    writer_.I32(rules.m_HexSpacingM);
    writer_.I32(rules.m_ObservationRadius);
    writer_.I32(rules.m_TicksPerTurn);
    writer_.I32(rules.m_TickSeconds);
    writer_.I32(rules.m_PlanningMinutes);
    writer_.I32(rules.m_MaxActionsPerUnit);
    writer_.I32(rules.m_StallAfterBlocks);

    std::vector<TerrainRules> terrain_ = rules.m_Terrain;
    std::sort(terrain_.begin(), terrain_.end(), [](const TerrainRules& a, const TerrainRules& b) {
        return static_cast<u8>(a.m_Terrain) < static_cast<u8>(b.m_Terrain);
    });
    for (const TerrainRules& row_ : terrain_) {
        writer_.Text(TerrainName(row_.m_Terrain));
        writer_.I32(row_.m_MoveCost);
        writer_.I32(row_.m_CoverBp);
        writer_.I32(row_.m_Elevation);
        writer_.Bool(row_.m_Passable);
        writer_.Bool(row_.m_BlocksLos);
    }

    std::vector<FormationRules> formations_ = rules.m_Formations;
    std::sort(formations_.begin(), formations_.end(),
              [](const FormationRules& a, const FormationRules& b) {
                  return static_cast<u8>(a.m_Formation) < static_cast<u8>(b.m_Formation);
              });
    for (const FormationRules& row_ : formations_) {
        writer_.Text(FormationName(row_.m_Formation));
        writer_.Text(UnitTypeName(row_.m_UnitType));
        writer_.I32(row_.m_TicksPerHex);
        writer_.I32(row_.m_RotateTicksPerStep);
        writer_.I32(row_.m_ReformTicks);
        writer_.Bool(row_.m_CanMove);
    }

    std::vector<WeaponRules> weapons_ = rules.m_Weapons;
    std::sort(weapons_.begin(), weapons_.end(),
              [](const WeaponRules& a, const WeaponRules& b) { return a.m_Id < b.m_Id; });
    for (const WeaponRules& row_ : weapons_) {
        writer_.Text(row_.m_Id);
        writer_.Text(UnitTypeName(row_.m_UnitType));
        writer_.Text(FormationName(row_.m_Formation));
        writer_.I32(row_.m_Range);
        writer_.I32(row_.m_ReloadTicks);
        writer_.I32(row_.m_AmmoCost);
        writer_.I32(row_.m_CoefficientBp);
        writer_.Bool(row_.m_RequiresFrontArc);
    }

    writer_.I32(rules.m_Starting.m_InfantryStrengthMin);
    writer_.I32(rules.m_Starting.m_InfantryStrengthMax);
    writer_.I32(rules.m_Starting.m_ArtilleryCrew);
    writer_.I32(rules.m_Starting.m_Ammo);
    writer_.I32(rules.m_Starting.m_Morale);
    writer_.I32(rules.m_Starting.m_Cohesion);
    writer_.I32(rules.m_Starting.m_Discipline);
    writer_.I32(rules.m_Starting.m_Experience);
    writer_.I32(rules.m_Starting.m_Fatigue);
    writer_.I32(rules.m_Starting.m_Leadership);

    writer_.I32(rules.m_Morale.m_SteadyMin);
    writer_.I32(rules.m_Morale.m_ShakenMin);
    writer_.I32(rules.m_Morale.m_DisorderedMin);
    writer_.I32(rules.m_Morale.m_BreakingMin);
    writer_.I32(rules.m_Morale.m_RoutCohesionBelow);

    writer_.I32(rules.m_Combat.m_RangeFactorHalfBp);
    writer_.I32(rules.m_Combat.m_RearFlankFactorBp);
    writer_.I32(rules.m_Combat.m_RandomFactorMin);
    writer_.I32(rules.m_Combat.m_RandomFactorMax);
    writer_.I32(rules.m_Combat.m_CohesionLossBase);
    writer_.I32(rules.m_Combat.m_MoraleLossCap);
    writer_.I32(rules.m_Combat.m_ChargeWindupTicks);
    writer_.I32(rules.m_Combat.m_ChargeMoraleMin);
    writer_.I32(rules.m_Combat.m_ChargeCohesionMin);
    writer_.I32(rules.m_Combat.m_ChargeWinnerLossBp);
    writer_.I32(rules.m_Combat.m_ChargeLoserLossBp);
    writer_.I32(rules.m_Combat.m_ChargeLoserMorale);
    writer_.I32(rules.m_Combat.m_ChargeLoserCohesion);
    writer_.I32(rules.m_Combat.m_ChargeWinnerCohesion);
    writer_.I32(rules.m_Combat.m_ChargeVariationBp);

    writer_.I32(rules.m_Recovery.m_FatiguePerMove);
    writer_.I32(rules.m_Recovery.m_FatiguePerVolley);
    writer_.I32(rules.m_Recovery.m_FatiguePerCharge);
    writer_.I32(rules.m_Recovery.m_FatigueRecoverPerTick);
    writer_.I32(rules.m_Recovery.m_RallyTicks);
    writer_.I32(rules.m_Recovery.m_RallyMorale);
    writer_.I32(rules.m_Recovery.m_RallyCohesion);
    writer_.I32(rules.m_Recovery.m_RallyReturnMin);
    writer_.I32(rules.m_Recovery.m_FatigueMoveStep);
    writer_.I32(rules.m_Recovery.m_FatigueMovePenaltyBp);

    writer_.I32(rules.m_Objective.m_HoldTurns);
    writer_.I32(rules.m_Objective.m_TimeCapTurns);
    return writer_.Finish();
}

ValidationReport ValidateRules(const RulesProfile& rules)
{
    ValidationReport report_;
    if (rules.m_SchemaVersion != kSchemaVersion)
        report_.Add("schema_version", "schema_version", "unsupported rules schema_version");
    if (rules.m_RulesId.empty())
        report_.Add("rules_id", "missing_field", "rules_id is required");
    if (rules.m_RulesVersion.empty())
        report_.Add("rules_version", "missing_field", "rules_version is required");
    if (rules.m_HexSpacingM <= 0)
        report_.Add("hex_spacing_m", "negative_value", "hex_spacing_m must be positive");
    if (rules.m_ObservationRadius <= 0)
        report_.Add("observation_radius", "range", "observation_radius must be positive");
    if (rules.m_TicksPerTurn <= 0)
        report_.Add("ticks_per_turn", "range", "ticks_per_turn must be positive");
    if (rules.m_TickSeconds <= 0)
        report_.Add("tick_seconds", "range", "tick_seconds must be positive");
    if (rules.m_PlanningMinutes <= 0)
        report_.Add("planning_minutes", "range", "planning_minutes must be positive");
    if (rules.m_MaxActionsPerUnit <= 0)
        report_.Add("max_actions_per_unit", "range", "max_actions_per_unit must be positive");
    if (rules.m_StallAfterBlocks <= 0)
        report_.Add("stall_after_blocks", "range", "stall_after_blocks must be positive");

    const Terrain kRequired_[] = {Terrain::Road, Terrain::Open, Terrain::Woods, Terrain::Hill,
                                  Terrain::Water};
    for (const Terrain terrain_ : kRequired_) {
        if (rules.FindTerrain(terrain_) == nullptr)
            report_.Add("terrain", "missing_terrain",
                        std::string("missing terrain '") + TerrainName(terrain_) + "'");
    }
    for (const TerrainRules& row_ : rules.m_Terrain) {
        const std::string path_ = std::string("terrain.") + TerrainName(row_.m_Terrain);
        if (row_.m_CoverBp < 0)
            report_.Add(path_ + ".cover_bp", "negative_value", "cover_bp must be nonnegative");
        if (row_.m_Passable && row_.m_MoveCost <= 0)
            report_.Add(path_ + ".move_cost", "range",
                        "passable terrain needs a positive move_cost");
        if (!row_.m_Passable && row_.m_Terrain != Terrain::Water)
            report_.Add(path_ + ".passable", "range", "only water is impassable in Phase 1");
    }
    const TerrainRules* water_ = rules.FindTerrain(Terrain::Water);
    if (water_ != nullptr && water_->m_Passable)
        report_.Add("terrain.water.passable", "range", "water must be impassable");

    const Formation kForms_[] = {Formation::Line, Formation::Column, Formation::Limbered,
                                 Formation::Deployed};
    for (const Formation formation_ : kForms_) {
        if (rules.FindFormation(formation_) == nullptr)
            report_.Add("formations", "missing_formation",
                        std::string("missing formation '") + FormationName(formation_) + "'");
    }
    for (const FormationRules& row_ : rules.m_Formations) {
        if (row_.m_CanMove && row_.m_TicksPerHex <= 0)
            report_.Add(std::string("formations.") + FormationName(row_.m_Formation), "range",
                        "movable formation needs positive ticks_per_hex");
        if (row_.m_RotateTicksPerStep <= 0 || row_.m_ReformTicks <= 0)
            report_.Add(std::string("formations.") + FormationName(row_.m_Formation), "range",
                        "rotate and reform ticks must be positive");
    }
    const FormationRules* deployed_ = rules.FindFormation(Formation::Deployed);
    if (deployed_ != nullptr && deployed_->m_CanMove)
        report_.Add("formations.deployed.can_move", "range", "deployed artillery cannot move");

    if (rules.m_Weapons.empty())
        report_.Add("weapons", "missing_field", "at least one weapon profile is required");
    for (const WeaponRules& weapon_ : rules.m_Weapons) {
        if (weapon_.m_Id.empty())
            report_.Add("weapons", "missing_field", "weapon id is required");
        if (weapon_.m_Range < 0 || weapon_.m_ReloadTicks < 0 || weapon_.m_AmmoCost < 0 ||
            weapon_.m_CoefficientBp < 0)
            report_.Add("weapons." + weapon_.m_Id, "negative_value",
                        "weapon numeric fields must be nonnegative");
    }

    auto checkRating_ = [&](i32 value, const char* path) {
        if (value < 0 || value > 100)
            report_.Add(path, "range", "rating must be in 0..100");
    };
    if (rules.m_Starting.m_InfantryStrengthMin <= 0 ||
        rules.m_Starting.m_InfantryStrengthMax < rules.m_Starting.m_InfantryStrengthMin)
        report_.Add("starting.infantry_strength", "range", "infantry strength range is invalid");
    if (rules.m_Starting.m_ArtilleryCrew <= 0)
        report_.Add("starting.artillery_crew", "range", "artillery_crew must be positive");
    if (rules.m_Starting.m_Ammo < 0)
        report_.Add("starting.ammo", "negative_value", "ammo must be nonnegative");
    checkRating_(rules.m_Starting.m_Morale, "starting.morale");
    checkRating_(rules.m_Starting.m_Cohesion, "starting.cohesion");
    checkRating_(rules.m_Starting.m_Discipline, "starting.discipline");
    checkRating_(rules.m_Starting.m_Experience, "starting.experience");
    checkRating_(rules.m_Starting.m_Fatigue, "starting.fatigue");
    checkRating_(rules.m_Starting.m_Leadership, "starting.leadership");

    if (rules.m_Objective.m_HoldTurns <= 0)
        report_.Add("objective.hold_turns", "range", "hold_turns must be positive");
    if (rules.m_Objective.m_TimeCapTurns <= 0)
        report_.Add("objective.time_cap_turns", "range", "time_cap_turns must be positive");
    return report_;
}

namespace {

bool ReadTerrainTable(JsonReader& reader, const JsonValue& root, RulesProfile& rules)
{
    const JsonValue* table_ = reader.RequireField(root, "terrain", "rules");
    if (table_ == nullptr)
        return false;
    if (!table_->IsObject()) {
        reader.Fail("terrain", "type", "terrain must be an object");
        return false;
    }
    const char* allowed_[] = {"road", "open", "woods", "hill", "water"};
    reader.RejectUnknown(*table_, allowed_, 5, "terrain");
    bool ok_ = true;
    for (const char* name_ : allowed_) {
        const JsonValue* row_ = table_->Find(name_);
        if (row_ == nullptr) {
            reader.Fail(std::string("terrain.") + name_, "missing_terrain",
                        std::string("missing terrain '") + name_ + "'");
            ok_ = false;
            continue;
        }
        if (!row_->IsObject()) {
            reader.Fail(std::string("terrain.") + name_, "type", "terrain row must be an object");
            ok_ = false;
            continue;
        }
        const char* rowAllowed_[] = {"move_cost", "cover_bp", "elevation", "passable",
                                     "blocks_los"};
        reader.RejectUnknown(*row_, rowAllowed_, 5, std::string("terrain.") + name_);
        TerrainRules rulesRow_;
        const bool parsedTerrain_ = ParseTerrain(name_, rulesRow_.m_Terrain);
        (void)parsedTerrain_;
        const std::string path_ = std::string("terrain.") + name_;
        ok_ = reader.ReadI32(*row_, "move_cost", path_, rulesRow_.m_MoveCost, true) && ok_;
        ok_ = reader.ReadI32(*row_, "cover_bp", path_, rulesRow_.m_CoverBp, true) && ok_;
        ok_ = reader.ReadI32(*row_, "elevation", path_, rulesRow_.m_Elevation, true) && ok_;
        ok_ = reader.ReadBool(*row_, "passable", path_, rulesRow_.m_Passable, true) && ok_;
        ok_ = reader.ReadBool(*row_, "blocks_los", path_, rulesRow_.m_BlocksLos, true) && ok_;
        rules.m_Terrain.push_back(rulesRow_);
    }
    return ok_;
}

bool ReadFormations(JsonReader& reader, const JsonValue& root, RulesProfile& rules)
{
    const JsonValue* table_ = reader.RequireField(root, "formations", "rules");
    if (table_ == nullptr || !table_->IsObject()) {
        if (table_ != nullptr)
            reader.Fail("formations", "type", "formations must be an object");
        return false;
    }
    const char* allowed_[] = {"line", "column", "limbered", "deployed"};
    reader.RejectUnknown(*table_, allowed_, 4, "formations");
    bool ok_ = true;
    for (const char* name_ : allowed_) {
        const JsonValue* row_ = table_->Find(name_);
        if (row_ == nullptr) {
            reader.Fail(std::string("formations.") + name_, "missing_formation",
                        std::string("missing formation '") + name_ + "'");
            ok_ = false;
            continue;
        }
        if (!row_->IsObject()) {
            reader.Fail(std::string("formations.") + name_, "type", "formation must be an object");
            ok_ = false;
            continue;
        }
        const char* rowAllowed_[] = {"unit_type", "ticks_per_hex", "rotate_ticks_per_step",
                                     "reform_ticks", "can_move"};
        reader.RejectUnknown(*row_, rowAllowed_, 5, std::string("formations.") + name_);
        FormationRules form_;
        const bool parsedFormation_ = ParseFormation(name_, form_.m_Formation);
        (void)parsedFormation_;
        std::string typeName_;
        const std::string path_ = std::string("formations.") + name_;
        ok_ = reader.ReadString(*row_, "unit_type", path_, typeName_, true) && ok_;
        if (!typeName_.empty() && !ParseUnitType(typeName_.c_str(), form_.m_UnitType)) {
            reader.Fail(path_ + ".unit_type", "unknown_enum",
                        "unknown unit_type '" + typeName_ + "'");
            ok_ = false;
        }
        ok_ = reader.ReadI32(*row_, "ticks_per_hex", path_, form_.m_TicksPerHex, true) && ok_;
        ok_ = reader.ReadI32(*row_, "rotate_ticks_per_step", path_, form_.m_RotateTicksPerStep,
                             true) &&
              ok_;
        ok_ = reader.ReadI32(*row_, "reform_ticks", path_, form_.m_ReformTicks, true) && ok_;
        ok_ = reader.ReadBool(*row_, "can_move", path_, form_.m_CanMove, true) && ok_;
        rules.m_Formations.push_back(form_);
    }
    return ok_;
}

bool ReadWeapons(JsonReader& reader, const JsonValue& root, RulesProfile& rules)
{
    const JsonValue* list_ = reader.RequireField(root, "weapons", "rules");
    if (list_ == nullptr || !list_->IsArray()) {
        if (list_ != nullptr)
            reader.Fail("weapons", "type", "weapons must be an array");
        return false;
    }
    bool ok_ = true;
    int index_ = 0;
    for (const JsonValue& row_ : list_->m_Array) {
        const std::string path_ = "weapons[" + std::to_string(index_++) + "]";
        if (!row_.IsObject()) {
            reader.Fail(path_, "type", "weapon must be an object");
            ok_ = false;
            continue;
        }
        const char* allowed_[] = {
            "id",           "unit_type", "formation",      "range",
            "reload_ticks", "ammo_cost", "coefficient_bp", "requires_front_arc"};
        reader.RejectUnknown(row_, allowed_, 8, path_);
        WeaponRules weapon_;
        ok_ = reader.ReadString(row_, "id", path_, weapon_.m_Id, true) && ok_;
        std::string typeName_;
        std::string formName_;
        ok_ = reader.ReadString(row_, "unit_type", path_, typeName_, true) && ok_;
        ok_ = reader.ReadString(row_, "formation", path_, formName_, true) && ok_;
        if (!typeName_.empty() && !ParseUnitType(typeName_.c_str(), weapon_.m_UnitType)) {
            reader.Fail(path_ + ".unit_type", "unknown_enum", "unknown unit_type");
            ok_ = false;
        }
        if (!formName_.empty() && !ParseFormation(formName_.c_str(), weapon_.m_Formation)) {
            reader.Fail(path_ + ".formation", "unknown_enum", "unknown formation");
            ok_ = false;
        }
        ok_ = reader.ReadI32(row_, "range", path_, weapon_.m_Range, true) && ok_;
        ok_ = reader.ReadI32(row_, "reload_ticks", path_, weapon_.m_ReloadTicks, true) && ok_;
        ok_ = reader.ReadI32(row_, "ammo_cost", path_, weapon_.m_AmmoCost, true) && ok_;
        ok_ = reader.ReadI32(row_, "coefficient_bp", path_, weapon_.m_CoefficientBp, true) && ok_;
        ok_ =
            reader.ReadBool(row_, "requires_front_arc", path_, weapon_.m_RequiresFrontArc, true) &&
            ok_;
        rules.m_Weapons.push_back(weapon_);
    }
    return ok_;
}

bool ReadStarting(JsonReader& reader, const JsonValue& root, RulesProfile& rules)
{
    const JsonValue* obj_ = reader.RequireField(root, "starting", "rules");
    if (obj_ == nullptr || !obj_->IsObject()) {
        if (obj_ != nullptr)
            reader.Fail("starting", "type", "starting must be an object");
        return false;
    }
    const char* allowed_[] = {"infantry_strength_min",
                              "infantry_strength_max",
                              "artillery_crew",
                              "ammo",
                              "morale",
                              "cohesion",
                              "discipline",
                              "experience",
                              "fatigue",
                              "leadership"};
    reader.RejectUnknown(*obj_, allowed_, 10, "starting");
    StartingRatings& s_ = rules.m_Starting;
    bool ok_ = true;
    ok_ = reader.ReadI32(*obj_, "infantry_strength_min", "starting", s_.m_InfantryStrengthMin,
                         true) &&
          ok_;
    ok_ = reader.ReadI32(*obj_, "infantry_strength_max", "starting", s_.m_InfantryStrengthMax,
                         true) &&
          ok_;
    ok_ = reader.ReadI32(*obj_, "artillery_crew", "starting", s_.m_ArtilleryCrew, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "ammo", "starting", s_.m_Ammo, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "morale", "starting", s_.m_Morale, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "cohesion", "starting", s_.m_Cohesion, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "discipline", "starting", s_.m_Discipline, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "experience", "starting", s_.m_Experience, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "fatigue", "starting", s_.m_Fatigue, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "leadership", "starting", s_.m_Leadership, true) && ok_;
    return ok_;
}

bool ReadMorale(JsonReader& reader, const JsonValue& root, RulesProfile& rules)
{
    const JsonValue* obj_ = reader.RequireField(root, "morale_bands", "rules");
    if (obj_ == nullptr || !obj_->IsObject()) {
        if (obj_ != nullptr)
            reader.Fail("morale_bands", "type", "morale_bands must be an object");
        return false;
    }
    const char* allowed_[] = {"steady_min", "shaken_min", "disordered_min", "breaking_min",
                              "rout_cohesion_below"};
    reader.RejectUnknown(*obj_, allowed_, 5, "morale_bands");
    MoraleBands& m_ = rules.m_Morale;
    bool ok_ = true;
    ok_ = reader.ReadI32(*obj_, "steady_min", "morale_bands", m_.m_SteadyMin, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "shaken_min", "morale_bands", m_.m_ShakenMin, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "disordered_min", "morale_bands", m_.m_DisorderedMin, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "breaking_min", "morale_bands", m_.m_BreakingMin, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "rout_cohesion_below", "morale_bands", m_.m_RoutCohesionBelow,
                         true) &&
          ok_;
    return ok_;
}

bool ReadCombat(JsonReader& reader, const JsonValue& root, RulesProfile& rules)
{
    const JsonValue* obj_ = reader.RequireField(root, "combat", "rules");
    if (obj_ == nullptr || !obj_->IsObject()) {
        if (obj_ != nullptr)
            reader.Fail("combat", "type", "combat must be an object");
        return false;
    }
    const char* allowed_[] = {
        "range_factor_half_bp",  "rear_flank_factor_bp",   "random_factor_min",
        "random_factor_max",     "cohesion_loss_base",     "morale_loss_cap",
        "charge_windup_ticks",   "charge_morale_min",      "charge_cohesion_min",
        "charge_winner_loss_bp", "charge_loser_loss_bp",   "charge_loser_morale",
        "charge_loser_cohesion", "charge_winner_cohesion", "charge_variation_bp"};
    reader.RejectUnknown(*obj_, allowed_, 15, "combat");
    CombatRules& c_ = rules.m_Combat;
    bool ok_ = true;
    ok_ = reader.ReadI32(*obj_, "range_factor_half_bp", "combat", c_.m_RangeFactorHalfBp, true) &&
          ok_;
    ok_ = reader.ReadI32(*obj_, "rear_flank_factor_bp", "combat", c_.m_RearFlankFactorBp, true) &&
          ok_;
    ok_ = reader.ReadI32(*obj_, "random_factor_min", "combat", c_.m_RandomFactorMin, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "random_factor_max", "combat", c_.m_RandomFactorMax, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "cohesion_loss_base", "combat", c_.m_CohesionLossBase, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "morale_loss_cap", "combat", c_.m_MoraleLossCap, true) && ok_;
    ok_ =
        reader.ReadI32(*obj_, "charge_windup_ticks", "combat", c_.m_ChargeWindupTicks, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "charge_morale_min", "combat", c_.m_ChargeMoraleMin, true) && ok_;
    ok_ =
        reader.ReadI32(*obj_, "charge_cohesion_min", "combat", c_.m_ChargeCohesionMin, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "charge_winner_loss_bp", "combat", c_.m_ChargeWinnerLossBp, true) &&
          ok_;
    ok_ = reader.ReadI32(*obj_, "charge_loser_loss_bp", "combat", c_.m_ChargeLoserLossBp, true) &&
          ok_;
    ok_ =
        reader.ReadI32(*obj_, "charge_loser_morale", "combat", c_.m_ChargeLoserMorale, true) && ok_;
    ok_ =
        reader.ReadI32(*obj_, "charge_loser_cohesion", "combat", c_.m_ChargeLoserCohesion, true) &&
        ok_;
    ok_ = reader.ReadI32(*obj_, "charge_winner_cohesion", "combat", c_.m_ChargeWinnerCohesion,
                         true) &&
          ok_;
    ok_ =
        reader.ReadI32(*obj_, "charge_variation_bp", "combat", c_.m_ChargeVariationBp, true) && ok_;
    return ok_;
}

bool ReadRecovery(JsonReader& reader, const JsonValue& root, RulesProfile& rules)
{
    const JsonValue* obj_ = reader.RequireField(root, "recovery", "rules");
    if (obj_ == nullptr || !obj_->IsObject()) {
        if (obj_ != nullptr)
            reader.Fail("recovery", "type", "recovery must be an object");
        return false;
    }
    const char* allowed_[] = {"fatigue_per_move",   "fatigue_per_volley",
                              "fatigue_per_charge", "fatigue_recover_per_tick",
                              "rally_ticks",        "rally_morale",
                              "rally_cohesion",     "rally_return_min",
                              "fatigue_move_step",  "fatigue_move_penalty_bp"};
    reader.RejectUnknown(*obj_, allowed_, 10, "recovery");
    RecoveryRules& r_ = rules.m_Recovery;
    bool ok_ = true;
    ok_ = reader.ReadI32(*obj_, "fatigue_per_move", "recovery", r_.m_FatiguePerMove, true) && ok_;
    ok_ =
        reader.ReadI32(*obj_, "fatigue_per_volley", "recovery", r_.m_FatiguePerVolley, true) && ok_;
    ok_ =
        reader.ReadI32(*obj_, "fatigue_per_charge", "recovery", r_.m_FatiguePerCharge, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "fatigue_recover_per_tick", "recovery", r_.m_FatigueRecoverPerTick,
                         true) &&
          ok_;
    ok_ = reader.ReadI32(*obj_, "rally_ticks", "recovery", r_.m_RallyTicks, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "rally_morale", "recovery", r_.m_RallyMorale, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "rally_cohesion", "recovery", r_.m_RallyCohesion, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "rally_return_min", "recovery", r_.m_RallyReturnMin, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "fatigue_move_step", "recovery", r_.m_FatigueMoveStep, true) && ok_;
    ok_ = reader.ReadI32(*obj_, "fatigue_move_penalty_bp", "recovery", r_.m_FatigueMovePenaltyBp,
                         true) &&
          ok_;
    return ok_;
}

bool ReadObjective(JsonReader& reader, const JsonValue& root, RulesProfile& rules)
{
    const JsonValue* obj_ = reader.RequireField(root, "objective", "rules");
    if (obj_ == nullptr || !obj_->IsObject()) {
        if (obj_ != nullptr)
            reader.Fail("objective", "type", "objective must be an object");
        return false;
    }
    const char* allowed_[] = {"hold_turns", "time_cap_turns"};
    reader.RejectUnknown(*obj_, allowed_, 2, "objective");
    bool ok_ = true;
    ok_ = reader.ReadI32(*obj_, "hold_turns", "objective", rules.m_Objective.m_HoldTurns, true) &&
          ok_;
    ok_ = reader.ReadI32(*obj_, "time_cap_turns", "objective", rules.m_Objective.m_TimeCapTurns,
                         true) &&
          ok_;
    return ok_;
}

} // namespace

RulesLoadResult LoadRulesFromJson(std::string_view json)
{
    RulesLoadResult result_;
    const JsonParseResult parsed_ = ParseJson(json);
    if (!parsed_.m_Ok) {
        result_.m_Report.Add("rules", "json_parse", parsed_.m_Error);
        return result_;
    }
    JsonReader reader_(result_.m_Report);
    const JsonValue* root_ = reader_.RequireObject(parsed_.m_Value, "rules");
    if (root_ == nullptr)
        return result_;
    const char* allowed_[] = {"schema_version",
                              "rules_id",
                              "rules_version",
                              "hex_spacing_m",
                              "observation_radius",
                              "ticks_per_turn",
                              "tick_seconds",
                              "planning_minutes",
                              "max_actions_per_unit",
                              "stall_after_blocks",
                              "terrain",
                              "formations",
                              "weapons",
                              "starting",
                              "morale_bands",
                              "combat",
                              "recovery",
                              "objective"};
    reader_.RejectUnknown(*root_, allowed_, 18, "rules");
    reader_.ReadI32(*root_, "schema_version", "rules", result_.m_Rules.m_SchemaVersion, true);
    reader_.ReadString(*root_, "rules_id", "rules", result_.m_Rules.m_RulesId, true);
    reader_.ReadString(*root_, "rules_version", "rules", result_.m_Rules.m_RulesVersion, true);
    reader_.ReadI32(*root_, "hex_spacing_m", "rules", result_.m_Rules.m_HexSpacingM, true);
    reader_.ReadI32(*root_, "observation_radius", "rules", result_.m_Rules.m_ObservationRadius,
                    true);
    reader_.ReadI32(*root_, "ticks_per_turn", "rules", result_.m_Rules.m_TicksPerTurn, true);
    reader_.ReadI32(*root_, "tick_seconds", "rules", result_.m_Rules.m_TickSeconds, true);
    reader_.ReadI32(*root_, "planning_minutes", "rules", result_.m_Rules.m_PlanningMinutes, true);
    reader_.ReadI32(*root_, "max_actions_per_unit", "rules", result_.m_Rules.m_MaxActionsPerUnit,
                    true);
    reader_.ReadI32(*root_, "stall_after_blocks", "rules", result_.m_Rules.m_StallAfterBlocks,
                    true);
    ReadTerrainTable(reader_, *root_, result_.m_Rules);
    ReadFormations(reader_, *root_, result_.m_Rules);
    ReadWeapons(reader_, *root_, result_.m_Rules);
    ReadStarting(reader_, *root_, result_.m_Rules);
    ReadMorale(reader_, *root_, result_.m_Rules);
    ReadCombat(reader_, *root_, result_.m_Rules);
    ReadRecovery(reader_, *root_, result_.m_Rules);
    ReadObjective(reader_, *root_, result_.m_Rules);

    ValidationReport invariants_ = ValidateRules(result_.m_Rules);
    for (const ValidationIssue& issue_ : invariants_.m_Issues)
        result_.m_Report.m_Issues.push_back(issue_);

    if (!result_.m_Report.Ok())
        return result_;
    result_.m_Rules.m_ContentHash = ComputeRulesHash(result_.m_Rules);
    result_.m_Ok = true;
    return result_;
}

RulesLoadResult LoadRulesFromFile(const std::string& path)
{
    std::string error_;
    const std::string text_ = ReadFileToString(path, error_);
    if (!error_.empty()) {
        RulesLoadResult result_;
        result_.m_Report.Add(path, "io", error_);
        return result_;
    }
    return LoadRulesFromJson(text_);
}

} // namespace NationUnborn
