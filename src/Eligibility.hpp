#pragma once
#include <RmlUi/Core.h>
#include <RmlUi/Core/ComputedValues.h>

namespace kit::detail
{
inline bool enabled(Rml::Element *node)
{
    if (!node || !node->IsVisible(true))
        return false;
    for (; node; node = node->GetParentNode())
        if (node->HasAttribute("disabled") || node->IsClassSet("disabled") || node->IsClassSet("hidden"))
            return false;
    return true;
}
inline bool focusable(Rml::Element *node)
{
    return enabled(node) && node->GetComputedValues().focus() != Rml::Style::Focus::None;
}
inline void restore(Rml::Element *node)
{
    for (; node; node = node->GetParentNode())
        if (focusable(node) && node->Focus(true))
            break;
}
} // namespace kit::detail
