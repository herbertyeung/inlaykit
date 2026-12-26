#pragma once
#include <functional>
#include <string>
#include <string_view>

namespace kit
{
// Return an empty string to use the built-in fallback. Arguments are borrowed for one call.
struct Locale
{
    using Lookup = std::function<std::string(std::string_view key, std::string_view first, std::string_view second)>;
    Lookup lookup;
    std::string text(std::string_view key, bool chinese = false,
                     std::string_view first = {}, std::string_view second = {}) const;
};
}
