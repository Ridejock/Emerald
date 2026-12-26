#pragma once

// Structured validation issues for rules and scenario loading. Loaders collect
// every issue they can rather than stopping at the first failure.

#include <string>
#include <vector>

namespace NationUnborn {

struct ValidationIssue {
    std::string m_Path;
    std::string m_Code;
    std::string m_Message;
};

struct ValidationReport {
    std::vector<ValidationIssue> m_Issues;

    [[nodiscard]] bool Ok() const { return m_Issues.empty(); }
    void Add(std::string path, std::string code, std::string message);
    [[nodiscard]] bool HasCode(const std::string& code) const;
};

} // namespace NationUnborn
