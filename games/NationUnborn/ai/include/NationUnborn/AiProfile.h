#pragma once

// Configurable tactical AI presets. Behavioral weights change planning, not
// combat, resources, or intelligence. Public headers stay free of JSON.

#include <string>
#include <string_view>

#include "NationUnborn/Types.h"
#include "NationUnborn/Validation.h"

namespace NationUnborn {

struct AiPreset {
    std::string m_Name;
    bool m_Coordinated = false;
    bool m_UseColumnForMove = true;
    bool m_FocusFire = false;
    bool m_ReserveUntilContact = false;
    bool m_PreferCover = false;
    bool m_AllowCharge = true;
    i32 m_AdvanceWeight = 0;
    i32 m_FireWeight = 0;
    i32 m_ChargeWeight = 0;
    i32 m_RallyWeight = 0;
    i32 m_WithdrawWeight = 0;
    i32 m_CoverWeight = 0;
    i32 m_FlankWeight = 0;
    i32 m_RatingScaleBp = 10000;
};

struct AiProfile {
    i32 m_SchemaVersion = 0;
    std::string m_AiId;
    AiPreset m_Basic{};
    AiPreset m_Coordinated{};

    [[nodiscard]] const AiPreset* FindPreset(std::string_view name) const;
};

struct AiLoadResult {
    bool m_Ok = false;
    AiProfile m_Profile{};
    ValidationReport m_Report{};
};

[[nodiscard]] AiLoadResult LoadAiFromJson(std::string_view json);
[[nodiscard]] AiLoadResult LoadAiFromFile(const std::string& path);
[[nodiscard]] std::string DefaultAiPath();

} // namespace NationUnborn
