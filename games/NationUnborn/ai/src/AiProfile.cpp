#include "NationUnborn/AiProfile.h"

#include "Json.h"
#include "LoadUtil.h"
#include "NationUnborn/BattleState.h"

namespace NationUnborn {

const AiPreset* AiProfile::FindPreset(std::string_view name) const
{
    if (name == m_Basic.m_Name)
        return &m_Basic;
    if (name == m_Coordinated.m_Name)
        return &m_Coordinated;
    return nullptr;
}

namespace {

bool ReadPreset(JsonReader& reader, const JsonValue& object, const std::string& path,
                AiPreset& preset)
{
    const char* allowed_[] = {"coordinated",           "use_column_for_move", "focus_fire",
                              "reserve_until_contact", "prefer_cover",        "allow_charge",
                              "advance_weight",        "fire_weight",         "charge_weight",
                              "rally_weight",          "withdraw_weight",     "cover_weight",
                              "flank_weight",          "rating_scale_bp"};
    reader.RejectUnknown(object, allowed_, 14, path);
    reader.ReadBool(object, "coordinated", path, preset.m_Coordinated, true);
    reader.ReadBool(object, "use_column_for_move", path, preset.m_UseColumnForMove, true);
    reader.ReadBool(object, "focus_fire", path, preset.m_FocusFire, true);
    reader.ReadBool(object, "reserve_until_contact", path, preset.m_ReserveUntilContact, true);
    reader.ReadBool(object, "prefer_cover", path, preset.m_PreferCover, true);
    reader.ReadBool(object, "allow_charge", path, preset.m_AllowCharge, true);
    reader.ReadI32(object, "advance_weight", path, preset.m_AdvanceWeight, true);
    reader.ReadI32(object, "fire_weight", path, preset.m_FireWeight, true);
    reader.ReadI32(object, "charge_weight", path, preset.m_ChargeWeight, true);
    reader.ReadI32(object, "rally_weight", path, preset.m_RallyWeight, true);
    reader.ReadI32(object, "withdraw_weight", path, preset.m_WithdrawWeight, true);
    reader.ReadI32(object, "cover_weight", path, preset.m_CoverWeight, true);
    reader.ReadI32(object, "flank_weight", path, preset.m_FlankWeight, true);
    reader.ReadI32(object, "rating_scale_bp", path, preset.m_RatingScaleBp, true);
    return true;
}

} // namespace

AiLoadResult LoadAiFromJson(std::string_view json)
{
    AiLoadResult result_;
    const JsonParseResult parsed_ = ParseJson(json);
    if (!parsed_.m_Ok) {
        result_.m_Report.Add("ai", "malformed_json", parsed_.m_Error);
        return result_;
    }
    JsonReader reader_(result_.m_Report);
    const JsonValue* root_ = reader_.RequireObject(parsed_.m_Value, "ai");
    if (root_ == nullptr)
        return result_;
    const char* allowed_[] = {"schema_version", "ai_id", "presets"};
    reader_.RejectUnknown(*root_, allowed_, 3, "ai");
    reader_.ReadI32(*root_, "schema_version", "ai", result_.m_Profile.m_SchemaVersion, true);
    reader_.ReadString(*root_, "ai_id", "ai", result_.m_Profile.m_AiId, true);
    if (result_.m_Profile.m_SchemaVersion != kSchemaVersion)
        result_.m_Report.Add("ai.schema_version", "incompatible_version", "unsupported AI schema");
    const JsonValue* presets_ = reader_.RequireField(*root_, "presets", "ai");
    if (presets_ != nullptr) {
        const JsonValue* object_ = reader_.RequireObject(*presets_, "ai.presets");
        if (object_ != nullptr) {
            const char* allowedPresets_[] = {"basic", "coordinated"};
            reader_.RejectUnknown(*object_, allowedPresets_, 2, "ai.presets");
            const JsonValue* basic_ = reader_.RequireField(*object_, "basic", "ai.presets");
            const JsonValue* coordinated_ =
                reader_.RequireField(*object_, "coordinated", "ai.presets");
            if (basic_ != nullptr) {
                const JsonValue* basicObject_ = reader_.RequireObject(*basic_, "ai.presets.basic");
                if (basicObject_ != nullptr) {
                    result_.m_Profile.m_Basic.m_Name = "basic";
                    ReadPreset(reader_, *basicObject_, "ai.presets.basic",
                               result_.m_Profile.m_Basic);
                }
            }
            if (coordinated_ != nullptr) {
                const JsonValue* coordinatedObject_ =
                    reader_.RequireObject(*coordinated_, "ai.presets.coordinated");
                if (coordinatedObject_ != nullptr) {
                    result_.m_Profile.m_Coordinated.m_Name = "coordinated";
                    ReadPreset(reader_, *coordinatedObject_, "ai.presets.coordinated",
                               result_.m_Profile.m_Coordinated);
                }
            }
        }
    }
    result_.m_Ok = result_.m_Report.Ok();
    return result_;
}

AiLoadResult LoadAiFromFile(const std::string& path)
{
    AiLoadResult result_;
    std::string error_;
    const std::string text_ = ReadFileToString(path, error_);
    if (!error_.empty()) {
        result_.m_Report.Add(path, "io", error_);
        return result_;
    }
    return LoadAiFromJson(text_);
}

std::string DefaultAiPath()
{
    return DefaultContentRoot() + "/ai/phase1_ai_v1.json";
}

} // namespace NationUnborn
