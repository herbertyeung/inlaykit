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
std::string Popup::highlighted() const
{
    return choices.at(highlight)->GetId();
}
bool Popup::contains(const std::string &id) const
{
    return std::ranges::any_of(choices, [&](auto *choice) { return choice->GetId() == id; });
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
        choices[highlight]->Focus(true);
    else
        trigger.Focus();
}
void Popup::step(int direction)
{
    highlight = (highlight + direction + int(choices.size())) % int(choices.size());
    choices[highlight]->Focus(true);
}
void Popup::focus(const std::string &id)
{
    for (int i = 0; i < int(choices.size()); ++i)
        if (choices[i]->GetId() == id)
        {
            highlight = i;
            choices[i]->Focus(true);
            return;
        }
}
void AssetPicker::choose(const std::string &id)
{
    for (int i = 0; i < int(items.size()); ++i)
        if (items[i].button->GetId() == id)
            current = i;
}

} // namespace kit
