#include "NationUnborn/Replay.h"

#include "Json.h"
#include "JsonWrite.h"
#include "LoadUtil.h"
#include "NationUnborn/Battle.h"

#include <algorithm>
#include <vector>

namespace NationUnborn {

namespace {

void WriteHex(JsonWriter& writer, Hex hex)
{
    writer.BeginObject();
    writer.Key("q");
    writer.I32(hex.m_Q);
    writer.Key("r");
    writer.I32(hex.m_R);
    writer.EndObject();
}

void WriteUnitOrder(JsonWriter& writer, const UnitOrder& order)
{
    writer.BeginObject();
    writer.Key("unit_id");
    writer.I32(order.m_UnitId);
    writer.Key("kind");
    writer.String(OrderKindName(order.m_Kind));
    writer.Key("destination");
    WriteHex(writer, order.m_Destination);
    writer.Key("path");
    writer.BeginArray();
    for (const Hex hex_ : order.m_Path)
        WriteHex(writer, hex_);
    writer.EndArray();
    writer.Key("has_final_facing");
    writer.Bool(order.m_FinalFacing.has_value());
    writer.Key("final_facing");
    writer.I32(order.m_FinalFacing.value_or(0));
    writer.Key("facing");
    writer.I32(order.m_Facing);
    writer.Key("formation");
    writer.String(FormationName(order.m_Formation));
    writer.Key("target_id");
    writer.I32(order.m_TargetId);
    writer.Key("hold_fire");
    writer.Bool(order.m_HoldFire);
    writer.EndObject();
}

void WriteOrderSet(JsonWriter& writer, const OrderSet& orders)
{
    writer.BeginObject();
    writer.Key("side");
    writer.I32(orders.m_Side);
    writer.Key("turn");
    writer.I32(orders.m_Turn);
    writer.Key("revision");
    writer.I32(orders.m_Revision);
    writer.Key("orders");
    writer.BeginArray();
    for (const UnitOrder& order_ : orders.m_Orders)
        WriteUnitOrder(writer, order_);
    writer.EndArray();
    writer.Key("brigade_orders");
    writer.BeginArray();
    for (const BrigadeOrder& order_ : orders.m_BrigadeOrders) {
        writer.BeginObject();
        writer.Key("brigade_id");
        writer.I32(order_.m_BrigadeId);
        writer.Key("kind");
        writer.String(BrigadeOrderKindName(order_.m_Kind));
        writer.Key("objective");
        WriteHex(writer, order_.m_Objective);
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
}

bool ReadHexValue(JsonReader& reader, const JsonValue& object, const std::string& path, Hex& out)
{
    return reader.ReadHex(object, "destination", path, out, false);
}

bool ParseUnitOrder(JsonReader& reader, const JsonValue& value, const std::string& path,
                    UnitOrder& order)
{
    const JsonValue* object_ = reader.RequireObject(value, path);
    if (object_ == nullptr)
        return false;
    const char* allowed_[] = {"unit_id",          "kind",         "destination", "path",
                              "has_final_facing", "final_facing", "facing",      "formation",
                              "target_id",        "hold_fire"};
    reader.RejectUnknown(*object_, allowed_, 10, path);
    reader.ReadI32(*object_, "unit_id", path, order.m_UnitId, true);
    std::string kind_;
    if (reader.ReadString(*object_, "kind", path, kind_, true) &&
        !ParseOrderKind(kind_.c_str(), order.m_Kind))
        reader.Fail(path + ".kind", "unknown_enum", "unknown order kind");
    ReadHexValue(reader, *object_, path, order.m_Destination);
    const JsonValue* pathValue_ = object_->Find("path");
    if (pathValue_ != nullptr) {
        if (!pathValue_->IsArray())
            reader.Fail(path + ".path", "type", "path must be an array");
        else {
            for (std::size_t i_ = 0; i_ < pathValue_->m_Array.size(); ++i_) {
                const JsonValue& hexValue_ = pathValue_->m_Array[i_];
                const std::string hexPath_ = path + ".path[" + std::to_string(i_) + "]";
                if (!hexValue_.IsObject()) {
                    reader.Fail(hexPath_, "type", "path hex must be an object");
                    continue;
                }
                Hex hex_{};
                i32 q_ = 0;
                i32 r_ = 0;
                reader.ReadI32(hexValue_, "q", hexPath_, q_, true);
                reader.ReadI32(hexValue_, "r", hexPath_, r_, true);
                hex_.m_Q = q_;
                hex_.m_R = r_;
                order.m_Path.push_back(hex_);
            }
        }
    }
    bool hasFinal_ = false;
    reader.ReadBool(*object_, "has_final_facing", path, hasFinal_, true);
    i32 finalFacing_ = 0;
    reader.ReadI32(*object_, "final_facing", path, finalFacing_, true);
    if (hasFinal_)
        order.m_FinalFacing = finalFacing_;
    reader.ReadI32(*object_, "facing", path, order.m_Facing, true);
    std::string formation_;
    if (reader.ReadString(*object_, "formation", path, formation_, true) &&
        !ParseFormation(formation_.c_str(), order.m_Formation))
        reader.Fail(path + ".formation", "unknown_enum", "unknown formation");
    reader.ReadI32(*object_, "target_id", path, order.m_TargetId, true);
    reader.ReadBool(*object_, "hold_fire", path, order.m_HoldFire, true);
    return true;
}

bool ParseOrderSet(JsonReader& reader, const JsonValue& value, const std::string& path,
                   OrderSet& orders)
{
    const JsonValue* object_ = reader.RequireObject(value, path);
    if (object_ == nullptr)
        return false;
    const char* allowed_[] = {"side", "turn", "revision", "orders", "brigade_orders"};
    reader.RejectUnknown(*object_, allowed_, 5, path);
    reader.ReadI32(*object_, "side", path, orders.m_Side, true);
    reader.ReadI32(*object_, "turn", path, orders.m_Turn, true);
    reader.ReadI32(*object_, "revision", path, orders.m_Revision, true);
    const JsonValue* unitOrders_ = reader.RequireField(*object_, "orders", path);
    if (unitOrders_ != nullptr) {
        if (!unitOrders_->IsArray())
            reader.Fail(path + ".orders", "type", "orders must be an array");
        else {
            for (std::size_t i_ = 0; i_ < unitOrders_->m_Array.size(); ++i_) {
                UnitOrder order_;
                ParseUnitOrder(reader, unitOrders_->m_Array[i_],
                               path + ".orders[" + std::to_string(i_) + "]", order_);
                orders.m_Orders.push_back(order_);
            }
        }
    }
    const JsonValue* brigadeOrders_ = reader.RequireField(*object_, "brigade_orders", path);
    if (brigadeOrders_ != nullptr) {
        if (!brigadeOrders_->IsArray())
            reader.Fail(path + ".brigade_orders", "type", "brigade_orders must be an array");
        else {
            for (std::size_t i_ = 0; i_ < brigadeOrders_->m_Array.size(); ++i_) {
                const std::string itemPath_ = path + ".brigade_orders[" + std::to_string(i_) + "]";
                const JsonValue* item_ =
                    reader.RequireObject(brigadeOrders_->m_Array[i_], itemPath_);
                if (item_ == nullptr)
                    continue;
                const char* allowedBrigade_[] = {"brigade_id", "kind", "objective"};
                reader.RejectUnknown(*item_, allowedBrigade_, 3, itemPath_);
                BrigadeOrder order_;
                reader.ReadI32(*item_, "brigade_id", itemPath_, order_.m_BrigadeId, true);
                std::string kind_;
                if (reader.ReadString(*item_, "kind", itemPath_, kind_, true) &&
                    !ParseBrigadeOrderKind(kind_.c_str(), order_.m_Kind))
                    reader.Fail(itemPath_ + ".kind", "unknown_enum", "unknown brigade order kind");
                reader.ReadHex(*item_, "objective", itemPath_, order_.m_Objective, true);
                orders.m_BrigadeOrders.push_back(order_);
            }
        }
    }
    return true;
}

} // namespace

ReplayFile MakeReplay(const RulesProfile& rules, const Scenario& scenario,
                      const BattleState& finished)
{
    ReplayFile replay_;
    replay_.m_SchemaVersion = kSchemaVersion;
    replay_.m_ReplayVersion = kReplayVersion;
    replay_.m_RulesId = rules.m_RulesId;
    replay_.m_RulesVersion = rules.m_RulesVersion;
    replay_.m_RulesHash = rules.m_ContentHash;
    replay_.m_ScenarioId = scenario.m_ScenarioId;
    replay_.m_ScenarioHash = scenario.m_ContentHash;
    replay_.m_Seed = finished.GetSeed();
    replay_.m_CommittedTurns = finished.GetCommittedTurns();
    Battle battle_(finished);
    replay_.m_FinalHash = battle_.CanonicalHash();
    return replay_;
}

std::string SerializeReplay(const ReplayFile& replay)
{
    JsonWriter writer_;
    writer_.BeginObject();
    writer_.Key("schema_version");
    writer_.I32(replay.m_SchemaVersion);
    writer_.Key("replay_version");
    writer_.I32(replay.m_ReplayVersion);
    writer_.Key("rules_id");
    writer_.String(replay.m_RulesId);
    writer_.Key("rules_version");
    writer_.String(replay.m_RulesVersion);
    writer_.Key("rules_hash");
    writer_.String(FormatContentHash(replay.m_RulesHash));
    writer_.Key("scenario_id");
    writer_.String(replay.m_ScenarioId);
    writer_.Key("scenario_hash");
    writer_.String(FormatContentHash(replay.m_ScenarioHash));
    writer_.Key("seed");
    writer_.U64(replay.m_Seed);
    writer_.Key("committed_turns");
    writer_.BeginArray();
    for (const CommittedTurn& turn_ : replay.m_CommittedTurns) {
        writer_.BeginObject();
        writer_.Key("turn");
        writer_.I32(turn_.m_Turn);
        writer_.Key("sides");
        writer_.BeginArray();
        for (const OrderSet& orders_ : turn_.m_Sides)
            WriteOrderSet(writer_, orders_);
        writer_.EndArray();
        writer_.EndObject();
    }
    writer_.EndArray();
    writer_.Key("final_hash");
    writer_.String(FormatContentHash(replay.m_FinalHash));
    writer_.EndObject();
    return writer_.Str() + "\n";
}

ReplayLoadResult LoadReplayFromJson(std::string_view json)
{
    ReplayLoadResult result_;
    const JsonParseResult parsed_ = ParseJson(json);
    if (!parsed_.m_Ok) {
        result_.m_Report.Add("replay", "malformed_json", parsed_.m_Error);
        return result_;
    }
    JsonReader reader_(result_.m_Report);
    const JsonValue* root_ = reader_.RequireObject(parsed_.m_Value, "replay");
    if (root_ == nullptr)
        return result_;
    const char* allowed_[] = {"schema_version",  "replay_version", "rules_id",      "rules_version",
                              "rules_hash",      "scenario_id",    "scenario_hash", "seed",
                              "committed_turns", "final_hash"};
    reader_.RejectUnknown(*root_, allowed_, 10, "replay");
    reader_.ReadI32(*root_, "schema_version", "replay", result_.m_Replay.m_SchemaVersion, true);
    reader_.ReadI32(*root_, "replay_version", "replay", result_.m_Replay.m_ReplayVersion, true);
    reader_.ReadString(*root_, "rules_id", "replay", result_.m_Replay.m_RulesId, true);
    reader_.ReadString(*root_, "rules_version", "replay", result_.m_Replay.m_RulesVersion, true);
    std::string rulesHash_;
    std::string scenarioHash_;
    std::string finalHash_;
    reader_.ReadString(*root_, "rules_hash", "replay", rulesHash_, true);
    reader_.ReadString(*root_, "scenario_id", "replay", result_.m_Replay.m_ScenarioId, true);
    reader_.ReadString(*root_, "scenario_hash", "replay", scenarioHash_, true);
    reader_.ReadU64(*root_, "seed", "replay", result_.m_Replay.m_Seed, true);
    reader_.ReadString(*root_, "final_hash", "replay", finalHash_, true);
    if (!ParseContentHash(rulesHash_, result_.m_Replay.m_RulesHash))
        result_.m_Report.Add("replay.rules_hash", "malformed_hash",
                             "rules_hash must be 16 hex digits");
    if (!ParseContentHash(scenarioHash_, result_.m_Replay.m_ScenarioHash))
        result_.m_Report.Add("replay.scenario_hash", "malformed_hash",
                             "scenario_hash must be 16 hex digits");
    if (!ParseContentHash(finalHash_, result_.m_Replay.m_FinalHash))
        result_.m_Report.Add("replay.final_hash", "malformed_hash",
                             "final_hash must be 16 hex digits");
    if (result_.m_Replay.m_SchemaVersion != kSchemaVersion)
        result_.m_Report.Add("replay.schema_version", "incompatible_version",
                             "unsupported replay schema_version");
    if (result_.m_Replay.m_ReplayVersion != kReplayVersion)
        result_.m_Report.Add("replay.replay_version", "incompatible_version",
                             "unsupported replay_version");

    const JsonValue* turns_ = reader_.RequireField(*root_, "committed_turns", "replay");
    if (turns_ != nullptr) {
        if (!turns_->IsArray())
            result_.m_Report.Add("replay.committed_turns", "type",
                                 "committed_turns must be an array");
        else {
            for (std::size_t i_ = 0; i_ < turns_->m_Array.size(); ++i_) {
                const std::string path_ = "replay.committed_turns[" + std::to_string(i_) + "]";
                const JsonValue* object_ = reader_.RequireObject(turns_->m_Array[i_], path_);
                if (object_ == nullptr)
                    continue;
                const char* allowedTurn_[] = {"turn", "sides"};
                reader_.RejectUnknown(*object_, allowedTurn_, 2, path_);
                CommittedTurn turn_;
                reader_.ReadI32(*object_, "turn", path_, turn_.m_Turn, true);
                const JsonValue* sides_ = reader_.RequireField(*object_, "sides", path_);
                if (sides_ != nullptr) {
                    if (!sides_->IsArray())
                        result_.m_Report.Add(path_ + ".sides", "type", "sides must be an array");
                    else {
                        for (std::size_t s_ = 0; s_ < sides_->m_Array.size(); ++s_) {
                            OrderSet orders_;
                            ParseOrderSet(reader_, sides_->m_Array[s_],
                                          path_ + ".sides[" + std::to_string(s_) + "]", orders_);
                            turn_.m_Sides.push_back(orders_);
                        }
                    }
                }
                result_.m_Replay.m_CommittedTurns.push_back(turn_);
            }
        }
    }
    result_.m_Ok = result_.m_Report.Ok();
    return result_;
}

ReplayLoadResult LoadReplayFromFile(const std::string& path)
{
    ReplayLoadResult result_;
    std::string error_;
    const std::string text_ = ReadFileToString(path, error_);
    if (!error_.empty()) {
        result_.m_Report.Add(path, "io", error_);
        return result_;
    }
    return LoadReplayFromJson(text_);
}

bool SaveReplayToFile(const ReplayFile& replay, const std::string& path, std::string& error)
{
    return WriteFileToString(path, SerializeReplay(replay), error);
}

ReplayRunResult ReplayBattle(const RulesProfile& rules, const Scenario& scenario,
                             const ReplayFile& replay)
{
    ReplayRunResult result_;
    if (replay.m_SchemaVersion != kSchemaVersion || replay.m_ReplayVersion != kReplayVersion) {
        result_.m_Report.Add("replay", "incompatible_version", "replay version is not supported");
        return result_;
    }
    if (rules.m_RulesId != replay.m_RulesId || rules.m_RulesVersion != replay.m_RulesVersion ||
        rules.m_ContentHash != replay.m_RulesHash) {
        result_.m_Report.Add("replay", "rules_mismatch",
                             "replay rules identity or content hash does not match loaded rules");
        return result_;
    }
    Scenario seeded_ = scenario;
    seeded_.m_Seed = replay.m_Seed;
    seeded_.m_ContentHash = ComputeScenarioHash(seeded_);
    if (seeded_.m_ScenarioId != replay.m_ScenarioId ||
        seeded_.m_ContentHash != replay.m_ScenarioHash) {
        result_.m_Report.Add(
            "replay", "scenario_mismatch",
            "replay scenario identity, seed, or content hash does not match loaded scenario");
        return result_;
    }

    const BattleLoadResult loaded_ = CreateInitialBattleState(rules, seeded_);
    if (!loaded_.m_Ok) {
        result_.m_Report = loaded_.m_Report;
        return result_;
    }
    Battle battle_(loaded_.m_State);
    std::vector<i32> factionIds_;
    factionIds_.reserve(seeded_.m_Factions.size());
    for (const FactionDef& faction_ : seeded_.m_Factions)
        factionIds_.push_back(faction_.m_Id);
    std::sort(factionIds_.begin(), factionIds_.end());
    for (const CommittedTurn& turn_ : replay.m_CommittedTurns) {
        if (battle_.GetPhase() != BattlePhase::Planning) {
            result_.m_Report.Add("replay", "unexpected_phase",
                                 "replay expected a planning boundary before committed orders");
            return result_;
        }
        if (battle_.GetTurn() != turn_.m_Turn) {
            result_.m_Report.Add("replay", "turn_mismatch",
                                 "replay turn does not match battle turn");
            return result_;
        }
        if (turn_.m_Sides.size() != factionIds_.size()) {
            result_.m_Report.Add("replay", "incomplete_turn",
                                 "committed turn must include every faction");
            return result_;
        }
        std::vector<i32> seenSides_;
        for (const OrderSet& orders_ : turn_.m_Sides) {
            if (orders_.m_Side == 0 || orders_.m_Turn != turn_.m_Turn) {
                result_.m_Report.Add("replay", "malformed_turn",
                                     "committed orders are missing side or turn");
                return result_;
            }
            if (std::find(seenSides_.begin(), seenSides_.end(), orders_.m_Side) !=
                seenSides_.end()) {
                result_.m_Report.Add("replay", "duplicate_side",
                                     "committed turn repeats a faction");
                return result_;
            }
            seenSides_.push_back(orders_.m_Side);
        }
        std::sort(seenSides_.begin(), seenSides_.end());
        if (seenSides_ != factionIds_) {
            result_.m_Report.Add("replay", "incomplete_turn",
                                 "committed turn faction ids do not match the scenario");
            return result_;
        }
        for (const OrderSet& orders_ : turn_.m_Sides) {
            if (!orders_.m_Orders.empty() || !orders_.m_BrigadeOrders.empty() ||
                orders_.m_Revision != 0) {
                const OrderValidation draft_ = battle_.SetDraftOrders(orders_);
                if (!draft_.m_Ok) {
                    result_.m_Report.Add("replay", "illegal_orders",
                                         "replay committed orders failed validation");
                    return result_;
                }
            }
            if (!battle_.CommitSide(orders_.m_Side)) {
                result_.m_Report.Add("replay", "commit_failed",
                                     "replay could not commit a faction");
                return result_;
            }
        }
        battle_.RunUntilPlanningOrEnd();
    }
    result_.m_State = battle_.State();
    result_.m_FinalHash = battle_.CanonicalHash();
    if (result_.m_FinalHash != replay.m_FinalHash) {
        result_.m_Report.Add("replay.final_hash", "hash_mismatch",
                             "replay final hash does not match the recorded hash");
        return result_;
    }
    result_.m_Ok = true;
    return result_;
}

} // namespace NationUnborn
