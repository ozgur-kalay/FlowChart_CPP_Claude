#pragma once

#include <string>

// Rules for project and chart names (they become folder / file names on Windows).
namespace NameRules
{
    // Trims spaces at both ends.
    std::string Trim(const std::string& name);

    // Empty string = valid. Otherwise a short message for the user.
    std::string Validate(const std::string& name);

    // Case-insensitive compare (Windows file names are case-insensitive).
    bool EqualsIgnoreCase(const std::string& a, const std::string& b);
}
