#include "document/name_rules.hpp"

#include "constants/file_constants.hpp"

#include <algorithm>
#include <array>
#include <cctype>

namespace NameRules
{
    std::string Trim(const std::string& name)
    {
        const auto first = name.find_first_not_of(' ');
        if (first == std::string::npos)
            return {};
        const auto last = name.find_last_not_of(' ');
        return name.substr(first, last - first + 1);
    }

    bool EqualsIgnoreCase(const std::string& a, const std::string& b)
    {
        return a.size() == b.size() &&
               std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
                   return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
               });
    }

    std::string Validate(const std::string& name)
    {
        if (name.empty())
            return "Please enter a name.";
        if (static_cast<int>(name.size()) > FileConstants::kMaxNameLength)
            return "Name is too long (max " + std::to_string(FileConstants::kMaxNameLength) + " characters).";

        constexpr std::string_view kForbidden = "\\/:*?\"<>|";
        for (const char c : name)
        {
            if (kForbidden.find(c) != std::string_view::npos)
                return "Name cannot contain  \\ / : * ? \" < > |";
            if (static_cast<unsigned char>(c) < 32)
                return "Name contains an invalid character.";
        }
        if (name.back() == '.' || name.back() == ' ')
            return "Name cannot end with a dot or space.";

        // Windows reserved device names.
        constexpr std::array<const char*, 22> kReserved = {
            "CON", "PRN", "AUX", "NUL",
            "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
            "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9",
        };
        for (const char* reserved : kReserved)
            if (EqualsIgnoreCase(name, reserved))
                return "That name is reserved by Windows.";

        return {};
    }
}
