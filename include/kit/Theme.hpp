#pragma once
#include <RmlUi/Core.h>

namespace kit
{
using Color = Rml::ColourbPremultiplied;
struct Palette
{
#define KIT_COLOR(name, dark, light) Color name;
#define KIT_DP(name, value)
#include "Design.def"
#undef KIT_COLOR
#undef KIT_DP
    static Palette theme(bool light);
};
namespace dp
{
#define KIT_COLOR(name, dark, light)
#define KIT_DP(name, value) inline constexpr int name = value;
#include "Design.def"
#undef KIT_COLOR
#undef KIT_DP
}
struct Metrics
{
#define KIT_COLOR(name, dark, light)
#define KIT_DP(name, value) int name = value;
#include "Design.def"
#undef KIT_COLOR
#undef KIT_DP
};
struct Theme
{
    explicit Theme(bool light = false) : light(light), colors(Palette::theme(light)) {}
    bool light;
    Palette colors;
    Metrics metrics;
};
}
