#include <kit/Layout.hpp>
#include <algorithm>
#include <format>
#include <stdexcept>

namespace kit
{
Tabs::Tabs(std::vector<Item> options) : items(std::move(options))
{
    if (items.empty() ||
        std::ranges::any_of(items, [](auto &e) { return !e.button || e.button->GetId().empty(); }))
        throw std::invalid_argument("Tabs require named buttons");
    select(items[0].button->GetId());
}
bool Tabs::select(const std::string &id)
{
    for (int i = 0; i < int(items.size()); ++i)
        if (items[i].button->GetId() == id)
        {
            active = i;
            for (auto &item : items)
            {
                bool on = item.button->GetId() == id;
                item.button->SetClass("selected", on);
                if (item.panel)
                    item.panel->SetClass("hidden", !on);
            }
            return true;
        }
    return false;
}
Rml::Element *Tabs::adjacent(Rml::Element *button, int step) const
{
    int n = int(items.size());
    for (int i = 0; i < n; ++i)
        if (items[i].button == button)
            return items[(i + step % n + n) % n].button;
    return nullptr;
}
float Splitter::limit(float requested, float available) const
{
    return std::clamp(requested, minimumPanel, std::max(minimumPanel, available - minimumCenter - gutter));
}
void Dock::move(float x, float available)
{
    width = limits.limit(edge == Edge::Left ? x : available - x, available);
}
bool Dock::snap(float x)
{
    if (edge == Edge::Bottom)
        return false;
    auto old = edge;
    if (x < .25f)
        edge = Edge::Left;
    else if (x > .75f)
        edge = Edge::Right;
    return old != edge;
}
void Dock::layout(Rml::Element &panel, Rml::Element &splitter, Rml::Element &center, float available)
{
    width = limits.limit(width, available);
    float gutter = limits.gutter;
    auto px = [](float n) { return std::format("{:.1f}dp", n); };
    if (edge == Edge::Bottom)
    {
        panel.SetProperty("bottom", "0dp");
        panel.SetProperty("height", px(width));
        splitter.SetProperty("bottom", px(width));
        splitter.SetProperty("height", px(gutter));
        center.SetProperty("bottom", px(width + gutter));
        return;
    }
    bool left = edge == Edge::Left;
    panel.SetProperty("left", px(left ? 0 : available - width));
    panel.SetProperty("width", px(width));
    splitter.SetProperty("left", px(left ? width : available - width - gutter));
    splitter.SetProperty("width", px(gutter));
    center.SetProperty("left", px(left ? width + gutter : 0));
    center.SetProperty("right", px(left ? 0 : width + gutter));
}
} // namespace kit
