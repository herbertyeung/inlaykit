#include <kit/Properties.hpp>
#include <format>
#include <stdexcept>

namespace kit
{
Palette Palette::theme(bool light)
{
    auto rgb = [](unsigned v) { return Color{Rml::byte(v >> 16), Rml::byte(v >> 8), Rml::byte(v)}; };
    Palette colors;
#define KIT_COLOR(name, a, b) colors.name = rgb(light ? b : a);
#define KIT_DP(name, value)
#include <kit/Design.def>
#undef KIT_COLOR
#undef KIT_DP
    return colors;
}

void View::theme(bool light)
{
    if (customTheme)
    {
#define KIT_COLOR(name, a, b) doc.RemoveProperty("--" #name);
#define KIT_DP(name, value) doc.RemoveProperty("--" #name);
#include <kit/Design.def>
#undef KIT_COLOR
#undef KIT_DP
        customTheme = false;
    }
    doc.SetClass("light", light);
    colors = Palette::theme(light);
    metrics = {};
    invalidate();
}

void View::theme(const Theme &preset)
{
    // Design tokens use opaque sRGB. Validate all values before changing the document.
#define KIT_COLOR(name, a, b) if (preset.colors.name.alpha != 255) throw std::invalid_argument("Expected opaque " #name);
#define KIT_DP(name, value) if (preset.metrics.name < 0) throw std::invalid_argument("Negative " #name);
#include <kit/Design.def>
#undef KIT_COLOR
#undef KIT_DP
    auto hex = [](Color c) { return std::format("#{:02x}{:02x}{:02x}", c.red, c.green, c.blue); };
    doc.SetClass("light", preset.light);
#define KIT_COLOR(name, a, b) doc.SetProperty("--" #name, hex(preset.colors.name));
#define KIT_DP(name, value) doc.SetProperty("--" #name, std::to_string(preset.metrics.name) + "dp");
#include <kit/Design.def>
#undef KIT_COLOR
#undef KIT_DP
    customTheme = true;
    colors = preset.colors;
    metrics = preset.metrics;
    invalidate();
}
}
