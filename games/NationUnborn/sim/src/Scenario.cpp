#include "NationUnborn/Scenario.h"

#include "Json.h"
#include "LoadUtil.h"

#include <algorithm>
#include <map>
#include <set>

namespace NationUnborn {

bool Scenario::Contains(Hex hex) const
{
    return IsOnMap(hex, Bounds());
}

Terrain Scenario::TerrainAt(Hex hex) const
{
    if (!Contains(hex) || m_Cells.empty())
        return m_DefaultTerrain;
    const i32 index_ = hex.m_R * m_Width + hex.m_Q;
    if (index_ < 0 || index_ >= static_cast<i32>(m_Cells.size()))
        return m_DefaultTerrain;
    return m_Cells[static_cast<std::size_t>(index_)];
}

ContentHash ComputeScenarioHash(const Scenario& scenario)
{
    HashWriter writer_;
    writer_.Text("scenario");
    writer_.I32(scenario.m_SchemaVersion);
    writer_.Text(scenario.m_ScenarioId);
    writer_.Text(scenario.m_RulesId);
    writer_.U64(scenario.m_Seed);
    writer_.I32(scenario.m_Width);
    writer_.I32(scenario.m_Height);
    writer_.I32(scenario.m_HexSpacingM);
    writer_.Text(TerrainName(scenario.m_DefaultTerrain));
    for (i32 r_ = 0; r_ < scenario.m_Height; ++r_) {
        for (i32 q_ = 0; q_ < scenario.m_Width; ++q_)
            writer_.Text(TerrainName(scenario.TerrainAt(Hex{q_, r_})));
    }

    std::vector<FactionDef> factions_ = scenario.m_Factions;
    std::sort(factions_.begin(), factions_.end(),
              [](const FactionDef& a, const FactionDef& b) { return a.m_Id < b.m_Id; });
    for (const FactionDef& faction_ : factions_) {
        writer_.I32(faction_.m_Id);
        writer_.Text(faction_.m_Name);
        writer_.Text(MapEdgeName(faction_.m_DeploymentEdge));
        writer_.Text(MapEdgeName(faction_.m_RetreatEdge));
    }

    std::vector<BrigadeDef> brigades_ = scenario.m_Brigades;
    std::sort(brigades_.begin(), brigades_.end(),
              [](const BrigadeDef& a, const BrigadeDef& b) { return a.m_Id < b.m_Id; });
    for (const BrigadeDef& brigade_ : brigades_) {
        writer_.I32(brigade_.m_Id);
        writer_.I32(brigade_.m_Side);
        writer_.Text(brigade_.m_Name);
        writer_.I32(brigade_.m_CommanderRating);
        writer_.I32(brigade_.m_Objective.m_Q);
        writer_.I32(brigade_.m_Objective.m_R);
        writer_.Text(brigade_.m_Stance);
    }

    std::vector<UnitDef> units_ = scenario.m_Units;
    std::sort(units_.begin(), units_.end(),
              [](const UnitDef& a, const UnitDef& b) { return a.m_Id < b.m_Id; });
    for (const UnitDef& unit_ : units_) {
        writer_.I32(unit_.m_Id);
        writer_.I32(unit_.m_Side);
        writer_.I32(unit_.m_Brigade);
        writer_.Text(UnitTypeName(unit_.m_Type));
        writer_.I32(unit_.m_Hex.m_Q);
        writer_.I32(unit_.m_Hex.m_R);
        writer_.I32(unit_.m_Facing);
        writer_.Text(FormationName(unit_.m_Formation));
        writer_.I32(unit_.m_Strength);
        writer_.I32(unit_.m_Morale);
        writer_.I32(unit_.m_Cohesion);
        writer_.I32(unit_.m_Fatigue);
        writer_.I32(unit_.m_Experience);
        writer_.I32(unit_.m_Discipline);
        writer_.I32(unit_.m_Ammo);
        writer_.I32(unit_.m_Leadership);
    }

    writer_.I32(scenario.m_Objective.m_Hex.m_Q);
    writer_.I32(scenario.m_Objective.m_Hex.m_R);
    writer_.I32(scenario.m_Objective.m_HoldTurns);
    return writer_.Finish();
}

ValidationReport ValidateScenario(const Scenario& scenario, const RulesProfile& rules)
{
    ValidationReport report_;
    if (scenario.m_SchemaVersion != kSchemaVersion)
        report_.Add("schema_version", "schema_version", "unsupported scenario schema_version");
    if (scenario.m_ScenarioId.empty())
        report_.Add("scenario_id", "missing_field", "scenario_id is required");
    if (scenario.m_RulesId.empty())
        report_.Add("rules_id", "missing_field", "rules_id is required");
    else if (!rules.m_RulesId.empty() && scenario.m_RulesId != rules.m_RulesId)
        report_.Add("rules_id", "rules_mismatch", "scenario rules_id does not match loaded rules");
    if (scenario.m_Width <= 0 || scenario.m_Height <= 0)
        report_.Add("map", "range", "map width and height must be positive");
    if (scenario.m_HexSpacingM <= 0)
        report_.Add("map.hex_spacing_m", "negative_value", "hex_spacing_m must be positive");
    const i32 expectedCells_ = scenario.m_Width * scenario.m_Height;
    if (static_cast<i32>(scenario.m_Cells.size()) != expectedCells_)
        report_.Add("map.cells", "range", "terrain cell count must equal width * height");

    std::set<i32> factionIds_;
    for (const FactionDef& faction_ : scenario.m_Factions) {
        if (faction_.m_Id <= 0)
            report_.Add("factions", "range", "faction id must be positive");
        if (!factionIds_.insert(faction_.m_Id).second)
            report_.Add("factions", "duplicate_id", "duplicate faction id");
        if (faction_.m_Name.empty())
            report_.Add("factions", "missing_field", "faction name is required");
    }
    if (scenario.m_Factions.size() != 2)
        report_.Add("factions", "range", "Phase 1 fixture expects two factions");

    std::set<i32> brigadeIds_;
    for (const BrigadeDef& brigade_ : scenario.m_Brigades) {
        if (brigade_.m_Id <= 0)
            report_.Add("brigades", "range", "brigade id must be positive");
        if (!brigadeIds_.insert(brigade_.m_Id).second)
            report_.Add("brigades", "duplicate_id", "duplicate brigade id");
        if (factionIds_.find(brigade_.m_Side) == factionIds_.end())
            report_.Add("brigades", "unknown_ref", "brigade side is not a known faction");
        if (brigade_.m_CommanderRating < 0 || brigade_.m_CommanderRating > 100)
            report_.Add("brigades", "range", "commander rating must be in 0..100");
        if (!scenario.Contains(brigade_.m_Objective))
            report_.Add("brigades", "invalid_hex", "brigade objective is outside the map");
    }

    std::set<i32> unitIds_;
    std::map<std::pair<i32, i32>, i32> occupancy_;
    for (std::size_t i_ = 0; i_ < scenario.m_Units.size(); ++i_) {
        const UnitDef& unit_ = scenario.m_Units[i_];
        const std::string path_ = "units[" + std::to_string(i_) + "]";
        if (unit_.m_Id <= 0)
            report_.Add(path_ + ".id", "range", "unit id must be positive");
        if (!unitIds_.insert(unit_.m_Id).second)
            report_.Add(path_ + ".id", "duplicate_id", "duplicate unit id");
        if (factionIds_.find(unit_.m_Side) == factionIds_.end())
            report_.Add(path_ + ".side", "unknown_ref", "unit side is not a known faction");
        if (brigadeIds_.find(unit_.m_Brigade) == brigadeIds_.end())
            report_.Add(path_ + ".brigade", "unknown_ref", "unit brigade is unknown");
        if (!scenario.Contains(unit_.m_Hex))
            report_.Add(path_ + ".hex", "invalid_hex", "unit hex is outside the map");
        else if (!rules.IsPassable(scenario.TerrainAt(unit_.m_Hex)))
            report_.Add(path_ + ".hex", "impassable", "unit cannot deploy on impassable terrain");
        const auto occupied_ = occupancy_.find({unit_.m_Hex.m_Q, unit_.m_Hex.m_R});
        if (occupied_ != occupancy_.end())
            report_.Add(path_ + ".hex", "duplicate_occupancy", "two units occupy the same hex");
        else
            occupancy_[{unit_.m_Hex.m_Q, unit_.m_Hex.m_R}] = unit_.m_Id;
        if (!IsValidFacing(unit_.m_Facing))
            report_.Add(path_ + ".facing", "range", "facing must be 0..5");
        if (unit_.m_Type == UnitType::Infantry && unit_.m_Formation != Formation::Line &&
            unit_.m_Formation != Formation::Column)
            report_.Add(path_ + ".formation", "unknown_enum",
                        "infantry formation must be line or column");
        if (unit_.m_Type == UnitType::Artillery && unit_.m_Formation != Formation::Limbered &&
            unit_.m_Formation != Formation::Deployed)
            report_.Add(path_ + ".formation", "unknown_enum",
                        "artillery formation must be limbered or deployed");
        if (unit_.m_Strength < 0)
            report_.Add(path_ + ".strength", "negative_value", "strength must be nonnegative");
        if (unit_.m_Ammo < 0)
            report_.Add(path_ + ".ammo", "negative_value", "ammo must be nonnegative");
        auto rating_ = [&](i32 value, const char* field) {
            if (value < 0 || value > 100)
                report_.Add(path_ + "." + field, "range", "rating must be in 0..100");
        };
        rating_(unit_.m_Morale, "morale");
        rating_(unit_.m_Cohesion, "cohesion");
        rating_(unit_.m_Fatigue, "fatigue");
        rating_(unit_.m_Experience, "experience");
        rating_(unit_.m_Discipline, "discipline");
        rating_(unit_.m_Leadership, "leadership");
        for (const BrigadeDef& brigade_ : scenario.m_Brigades) {
            if (brigade_.m_Id == unit_.m_Brigade && brigade_.m_Side != unit_.m_Side)
                report_.Add(path_ + ".brigade", "unknown_ref", "unit side does not match brigade");
        }
    }

    if (!scenario.Contains(scenario.m_Objective.m_Hex))
        report_.Add("objective.hex", "invalid_hex", "objective hex is outside the map");
    else if (!rules.IsPassable(scenario.TerrainAt(scenario.m_Objective.m_Hex)))
        report_.Add("objective.hex", "impassable", "objective cannot sit on impassable terrain");
    if (scenario.m_Objective.m_HoldTurns <= 0)
        report_.Add("objective.hold_turns", "range", "objective hold_turns must be positive");
    return report_;
}

namespace {

void ApplyMissingUnitDefaults(UnitDef& unit, const JsonValue& row, const RulesProfile& rules)
{
    if (row.Find("strength") == nullptr)
        unit.m_Strength = unit.m_Type == UnitType::Artillery
                              ? rules.m_Starting.m_ArtilleryCrew
                              : rules.m_Starting.m_InfantryStrengthMin;
    if (row.Find("morale") == nullptr)
        unit.m_Morale = rules.m_Starting.m_Morale;
    if (row.Find("cohesion") == nullptr)
        unit.m_Cohesion = rules.m_Starting.m_Cohesion;
    if (row.Find("discipline") == nullptr)
        unit.m_Discipline = rules.m_Starting.m_Discipline;
    if (row.Find("experience") == nullptr)
        unit.m_Experience = rules.m_Starting.m_Experience;
    if (row.Find("leadership") == nullptr)
        unit.m_Leadership = rules.m_Starting.m_Leadership;
    if (row.Find("ammo") == nullptr)
        unit.m_Ammo = rules.m_Starting.m_Ammo;
    if (row.Find("fatigue") == nullptr)
        unit.m_Fatigue = rules.m_Starting.m_Fatigue;
}

bool ReadFactions(JsonReader& reader, const JsonValue& root, Scenario& scenario)
{
    const JsonValue* list_ = reader.RequireField(root, "factions", "scenario");
    if (list_ == nullptr || !list_->IsArray()) {
        if (list_ != nullptr)
            reader.Fail("factions", "type", "factions must be an array");
        return false;
    }
    bool ok_ = true;
    int index_ = 0;
    for (const JsonValue& row_ : list_->m_Array) {
        const std::string path_ = "factions[" + std::to_string(index_++) + "]";
        if (!row_.IsObject()) {
            reader.Fail(path_, "type", "faction must be an object");
            ok_ = false;
            continue;
        }
        const char* allowed_[] = {"id", "name", "deployment_edge", "retreat_edge"};
        reader.RejectUnknown(row_, allowed_, 4, path_);
        FactionDef faction_;
        std::string deploy_;
        std::string retreat_;
        ok_ = reader.ReadI32(row_, "id", path_, faction_.m_Id, true) && ok_;
        ok_ = reader.ReadString(row_, "name", path_, faction_.m_Name, true) && ok_;
        ok_ = reader.ReadString(row_, "deployment_edge", path_, deploy_, true) && ok_;
        ok_ = reader.ReadString(row_, "retreat_edge", path_, retreat_, true) && ok_;
        if (!deploy_.empty() && !ParseMapEdge(deploy_.c_str(), faction_.m_DeploymentEdge)) {
            reader.Fail(path_ + ".deployment_edge", "unknown_enum", "unknown deployment_edge");
            ok_ = false;
        }
        if (!retreat_.empty() && !ParseMapEdge(retreat_.c_str(), faction_.m_RetreatEdge)) {
            reader.Fail(path_ + ".retreat_edge", "unknown_enum", "unknown retreat_edge");
            ok_ = false;
        }
        scenario.m_Factions.push_back(faction_);
    }
    return ok_;
}

bool ReadBrigades(JsonReader& reader, const JsonValue& root, Scenario& scenario)
{
    const JsonValue* list_ = reader.RequireField(root, "brigades", "scenario");
    if (list_ == nullptr || !list_->IsArray()) {
        if (list_ != nullptr)
            reader.Fail("brigades", "type", "brigades must be an array");
        return false;
    }
    bool ok_ = true;
    int index_ = 0;
    for (const JsonValue& row_ : list_->m_Array) {
        const std::string path_ = "brigades[" + std::to_string(index_++) + "]";
        if (!row_.IsObject()) {
            reader.Fail(path_, "type", "brigade must be an object");
            ok_ = false;
            continue;
        }
        const char* allowed_[] = {"id", "side", "name", "commander_rating", "objective", "stance"};
        reader.RejectUnknown(row_, allowed_, 6, path_);
        BrigadeDef brigade_;
        ok_ = reader.ReadI32(row_, "id", path_, brigade_.m_Id, true) && ok_;
        ok_ = reader.ReadI32(row_, "side", path_, brigade_.m_Side, true) && ok_;
        ok_ = reader.ReadString(row_, "name", path_, brigade_.m_Name, true) && ok_;
        ok_ = reader.ReadI32(row_, "commander_rating", path_, brigade_.m_CommanderRating, true) &&
              ok_;
        ok_ = reader.ReadHex(row_, "objective", path_, brigade_.m_Objective, true) && ok_;
        ok_ = reader.ReadString(row_, "stance", path_, brigade_.m_Stance, true) && ok_;
        scenario.m_Brigades.push_back(brigade_);
    }
    return ok_;
}

bool ReadUnits(JsonReader& reader, const JsonValue& root, Scenario& scenario,
               const RulesProfile& rules)
{
    const JsonValue* list_ = reader.RequireField(root, "units", "scenario");
    if (list_ == nullptr || !list_->IsArray()) {
        if (list_ != nullptr)
            reader.Fail("units", "type", "units must be an array");
        return false;
    }
    bool ok_ = true;
    int index_ = 0;
    for (const JsonValue& row_ : list_->m_Array) {
        const std::string path_ = "units[" + std::to_string(index_++) + "]";
        if (!row_.IsObject()) {
            reader.Fail(path_, "type", "unit must be an object");
            ok_ = false;
            continue;
        }
        const char* allowed_[] = {"id",      "side",       "brigade",    "type",   "hex",
                                  "facing",  "formation",  "strength",   "morale", "cohesion",
                                  "fatigue", "experience", "discipline", "ammo",   "leadership"};
        reader.RejectUnknown(row_, allowed_, 15, path_);
        UnitDef unit_;
        std::string typeName_;
        std::string formName_;
        ok_ = reader.ReadI32(row_, "id", path_, unit_.m_Id, true) && ok_;
        ok_ = reader.ReadI32(row_, "side", path_, unit_.m_Side, true) && ok_;
        ok_ = reader.ReadI32(row_, "brigade", path_, unit_.m_Brigade, true) && ok_;
        ok_ = reader.ReadString(row_, "type", path_, typeName_, true) && ok_;
        ok_ = reader.ReadHex(row_, "hex", path_, unit_.m_Hex, true) && ok_;
        ok_ = reader.ReadI32(row_, "facing", path_, unit_.m_Facing, true) && ok_;
        ok_ = reader.ReadString(row_, "formation", path_, formName_, true) && ok_;
        reader.ReadI32(row_, "strength", path_, unit_.m_Strength, false);
        reader.ReadI32(row_, "morale", path_, unit_.m_Morale, false);
        reader.ReadI32(row_, "cohesion", path_, unit_.m_Cohesion, false);
        reader.ReadI32(row_, "fatigue", path_, unit_.m_Fatigue, false);
        reader.ReadI32(row_, "experience", path_, unit_.m_Experience, false);
        reader.ReadI32(row_, "discipline", path_, unit_.m_Discipline, false);
        reader.ReadI32(row_, "ammo", path_, unit_.m_Ammo, false);
        reader.ReadI32(row_, "leadership", path_, unit_.m_Leadership, false);
        if (!typeName_.empty() && !ParseUnitType(typeName_.c_str(), unit_.m_Type)) {
            reader.Fail(path_ + ".type", "unknown_enum", "unknown unit type '" + typeName_ + "'");
            ok_ = false;
        }
        if (!formName_.empty() && !ParseFormation(formName_.c_str(), unit_.m_Formation)) {
            reader.Fail(path_ + ".formation", "unknown_enum",
                        "unknown formation '" + formName_ + "'");
            ok_ = false;
        }
        ApplyMissingUnitDefaults(unit_, row_, rules);
        scenario.m_Units.push_back(unit_);
    }
    return ok_;
}

bool ReadMap(JsonReader& reader, const JsonValue& root, Scenario& scenario)
{
    const JsonValue* map_ = reader.RequireField(root, "map", "scenario");
    if (map_ == nullptr || !map_->IsObject()) {
        if (map_ != nullptr)
            reader.Fail("map", "type", "map must be an object");
        return false;
    }
    const char* allowed_[] = {"width",       "height",          "hex_spacing_m",
                              "orientation", "default_terrain", "terrain"};
    reader.RejectUnknown(*map_, allowed_, 6, "map");
    bool ok_ = true;
    ok_ = reader.ReadI32(*map_, "width", "map", scenario.m_Width, true) && ok_;
    ok_ = reader.ReadI32(*map_, "height", "map", scenario.m_Height, true) && ok_;
    ok_ = reader.ReadI32(*map_, "hex_spacing_m", "map", scenario.m_HexSpacingM, true) && ok_;
    std::string orientation_;
    ok_ = reader.ReadString(*map_, "orientation", "map", orientation_, true) && ok_;
    if (!orientation_.empty() && orientation_ != "pointy_top") {
        reader.Fail("map.orientation", "unknown_enum", "orientation must be pointy_top");
        ok_ = false;
    }
    std::string defaultTerrain_;
    if (reader.ReadString(*map_, "default_terrain", "map", defaultTerrain_, false) &&
        !defaultTerrain_.empty()) {
        if (!ParseTerrain(defaultTerrain_.c_str(), scenario.m_DefaultTerrain)) {
            reader.Fail("map.default_terrain", "unknown_enum", "unknown default_terrain");
            ok_ = false;
        }
    }
    if (scenario.m_Width > 0 && scenario.m_Height > 0) {
        scenario.m_Cells.assign(static_cast<std::size_t>(scenario.m_Width) *
                                    static_cast<std::size_t>(scenario.m_Height),
                                scenario.m_DefaultTerrain);
    }
    const JsonValue* terrain_ = map_->Find("terrain");
    if (terrain_ == nullptr)
        return ok_;
    if (!terrain_->IsArray()) {
        reader.Fail("map.terrain", "type", "terrain must be an array of overrides");
        return false;
    }
    int index_ = 0;
    for (const JsonValue& row_ : terrain_->m_Array) {
        const std::string path_ = "map.terrain[" + std::to_string(index_++) + "]";
        if (!row_.IsObject()) {
            reader.Fail(path_, "type", "terrain override must be an object");
            ok_ = false;
            continue;
        }
        const char* rowAllowed_[] = {"q", "r", "terrain"};
        reader.RejectUnknown(row_, rowAllowed_, 3, path_);
        i32 q_ = 0;
        i32 r_ = 0;
        std::string name_;
        ok_ = reader.ReadI32(row_, "q", path_, q_, true) && ok_;
        ok_ = reader.ReadI32(row_, "r", path_, r_, true) && ok_;
        ok_ = reader.ReadString(row_, "terrain", path_, name_, true) && ok_;
        Terrain parsed_ = Terrain::Open;
        if (!name_.empty() && !ParseTerrain(name_.c_str(), parsed_)) {
            reader.Fail(path_ + ".terrain", "unknown_enum", "unknown terrain '" + name_ + "'");
            ok_ = false;
            continue;
        }
        const Hex hex_{q_, r_};
        if (!scenario.Contains(hex_)) {
            reader.Fail(path_, "invalid_hex", "terrain override is outside the map");
            ok_ = false;
            continue;
        }
        scenario.m_Cells[static_cast<std::size_t>(r_) * static_cast<std::size_t>(scenario.m_Width) +
                         static_cast<std::size_t>(q_)] = parsed_;
    }
    return ok_;
}

} // namespace

ScenarioLoadResult LoadScenarioFromJson(std::string_view json, const RulesProfile& rules)
{
    ScenarioLoadResult result_;
    const JsonParseResult parsed_ = ParseJson(json);
    if (!parsed_.m_Ok) {
        result_.m_Report.Add("scenario", "json_parse", parsed_.m_Error);
        return result_;
    }
    JsonReader reader_(result_.m_Report);
    const JsonValue* root_ = reader_.RequireObject(parsed_.m_Value, "scenario");
    if (root_ == nullptr)
        return result_;
    const char* allowed_[] = {"schema_version", "scenario_id", "rules_id", "seed",     "map",
                              "factions",       "brigades",    "units",    "objective"};
    reader_.RejectUnknown(*root_, allowed_, 9, "scenario");
    reader_.ReadI32(*root_, "schema_version", "scenario", result_.m_Scenario.m_SchemaVersion, true);
    reader_.ReadString(*root_, "scenario_id", "scenario", result_.m_Scenario.m_ScenarioId, true);
    reader_.ReadString(*root_, "rules_id", "scenario", result_.m_Scenario.m_RulesId, true);
    reader_.ReadU64(*root_, "seed", "scenario", result_.m_Scenario.m_Seed, true);
    ReadMap(reader_, *root_, result_.m_Scenario);
    ReadFactions(reader_, *root_, result_.m_Scenario);
    ReadBrigades(reader_, *root_, result_.m_Scenario);
    ReadUnits(reader_, *root_, result_.m_Scenario, rules);

    const JsonValue* objective_ = reader_.RequireField(*root_, "objective", "scenario");
    if (objective_ != nullptr) {
        if (!objective_->IsObject()) {
            reader_.Fail("objective", "type", "objective must be an object");
        } else {
            const char* objAllowed_[] = {"hex", "hold_turns"};
            reader_.RejectUnknown(*objective_, objAllowed_, 2, "objective");
            reader_.ReadHex(*objective_, "hex", "objective", result_.m_Scenario.m_Objective.m_Hex,
                            true);
            if (objective_->Find("hold_turns") == nullptr)
                result_.m_Scenario.m_Objective.m_HoldTurns = rules.m_Objective.m_HoldTurns;
            else
                reader_.ReadI32(*objective_, "hold_turns", "objective",
                                result_.m_Scenario.m_Objective.m_HoldTurns, true);
        }
    }

    ValidationReport invariants_ = ValidateScenario(result_.m_Scenario, rules);
    for (const ValidationIssue& issue_ : invariants_.m_Issues)
        result_.m_Report.m_Issues.push_back(issue_);
    if (!result_.m_Report.Ok())
        return result_;
    result_.m_Scenario.m_ContentHash = ComputeScenarioHash(result_.m_Scenario);
    result_.m_Ok = true;
    return result_;
}

ScenarioLoadResult LoadScenarioFromFile(const std::string& path, const RulesProfile& rules)
{
    std::string error_;
    const std::string text_ = ReadFileToString(path, error_);
    if (!error_.empty()) {
        ScenarioLoadResult result_;
        result_.m_Report.Add(path, "io", error_);
        return result_;
    }
    return LoadScenarioFromJson(text_, rules);
}

} // namespace NationUnborn
