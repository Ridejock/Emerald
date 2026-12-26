#include "NationUnborn/Validation.h"

namespace NationUnborn {

void ValidationReport::Add(std::string path, std::string code, std::string message)
{
    m_Issues.push_back(ValidationIssue{std::move(path), std::move(code), std::move(message)});
}

bool ValidationReport::HasCode(const std::string& code) const
{
    for (const ValidationIssue& issue_ : m_Issues) {
        if (issue_.m_Code == code)
            return true;
    }
    return false;
}

} // namespace NationUnborn
