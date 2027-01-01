#include "Eligibility.hpp"
#include <RmlUi/Core/ComputedValues.h>
#include <algorithm>
#include <cmath>
#include <kit/Components.hpp>
#include <stdexcept>


namespace kit
{
Popup::Popup(Rml::Element &button, Rml::Element &layer, std::vector<Rml::Element *> options)
    : trigger(button), overlay(layer), choices(std::move(options))
{
    if (choices.empty() || std::ranges::any_of(choices, [](auto *e) { return !e || e->GetId().empty(); }))
        throw std::invalid_argument("Popup requires focus targets with IDs");
}
namespace
{
// Compare addresses in the live subtree before touching a borrowed choice.
bool attached(Rml::Element &root, Rml::Element *choice)
{
    for (int i = 0; i < root.GetNumChildren(); ++i)
    {
        auto *child = root.GetChild(i);
        if (child == choice || attached(*child, choice))
            return true;
    }
    return false;
}
}
bool Popup::eligible(Rml::Element *node) const
{
    return visible && attached(overlay, node) && detail::focusable(node);
}
std::string Popup::highlighted() const
{
    auto *node = choices.at(highlight);
    return eligible(node) ? node->GetId() : std::string{};
}
bool Popup::contains(const std::string &id) const
{
    auto *node = overlay.GetElementById(id);
    return node && std::ranges::find(choices, node) != choices.end();
}
AssetPicker::AssetPicker(Rml::Element &button, Canvas &preview, Rml::Element &layer,
                         std::vector<Option> options, bool flip)
    : popup(button, layer,
            [&] {
                std::vector<Rml::Element *> result;
                for (auto &o : options)
                    result.push_back(o.button);
                return result;
            }()),
      items(std::move(options))
{
    if (items.empty())
        throw std::invalid_argument("Image picker requires an option");
    for (const auto &item : items)
        if (!item.button || !item.thumbnail || !item.image)
            throw std::invalid_argument("Incomplete image option");

    // Stage all potentially throwing allocations before replacing any live callbacks.
    std::vector<std::function<void(Canvas &)>> paints;
    paints.reserve(items.size() + 1);
    bound.reserve(items.size() + 1);
    for (const auto &item : items)
    {
        bound.push_back(item.thumbnail->GetObserverPtr());
        paints.emplace_back([image = item.image, flip](Canvas &c) {
            c.image(image, {0, 0}, c.size(), flip);
        });
    }
    bound.push_back(preview.GetObserverPtr());
    paints.emplace_back([this, flip](Canvas &c) { c.image(items.at(current).image, {0, 0}, c.size(), flip); });
    for (size_t i = 0; i < bound.size(); ++i)
        static_cast<Canvas *>(bound[i].get())->paint.swap(paints[i]);
}
AssetPicker::~AssetPicker()
{
    for (auto &node : bound)
        if (node)
            static_cast<Canvas *>(node.get())->paint = {};
}
void AssetPicker::select(int index)
{
    if (index < 0 || index >= int(items.size()))
        throw std::out_of_range("Invalid choice");
    current = index;
}
void Popup::validateIndex(int index) const
{
    if (index < 0 || index >= int(choices.size()))
        throw std::out_of_range("Popup focus index");
}
void Popup::show(bool open, int index)
{
    validateIndex(index);
    visible = open;
    overlay.SetClass("hidden", !open);
    highlight = index;
    if (open)
        seek(index, 1);
    else
        detail::restore(&trigger);
}
void Popup::seek(int start, int delta)
{
    if (!visible)
        return;
    overlay.GetOwnerDocument()->UpdateDocument();
    const int count = int(choices.size());
    for (int n = 0, i = start; n < count; ++n, i = (i + delta + count) % count)
        if (eligible(choices[i]) && choices[i]->Focus(true))
        {
            highlight = i;
            return;
        }
    overlay.Focus(true);
}
void Popup::step(int direction)
{
    auto *focus = overlay.GetContext()->GetFocusElement();
    auto it = std::ranges::find(choices, focus);
    if (it != choices.end())
        highlight = int(it - choices.begin());
    int count = int(choices.size());
    seek((highlight + direction % count + count) % count, direction < 0 ? -1 : 1);
}
void Popup::edge(bool last)
{
    seek(last ? int(choices.size()) - 1 : 0, last ? -1 : 1);
}
void Popup::focus(const std::string &id)
{
    auto *node = overlay.GetElementById(id);
    auto it = std::ranges::find(choices, node);
    if (it != choices.end() && eligible(node) && node->Focus(true))
        highlight = int(it - choices.begin());
}
void AssetPicker::choose(const std::string &id)
{
    for (int i = 0; i < int(items.size()); ++i)
        if (items[i].button->GetId() == id)
            current = i;
}

} // namespace kit
