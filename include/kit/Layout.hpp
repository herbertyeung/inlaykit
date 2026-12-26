#pragma once
#include <RmlUi/Core.h>

namespace kit
{
class Tabs
{
  public:
    struct Item
    {
        Rml::Element *button;
        Rml::Element *panel;
    };
    explicit Tabs(std::vector<Item> items);
    bool select(const std::string &id);
    int index() const
    {
        return active;
    }
    Rml::Element *adjacent(Rml::Element *button, int step) const;

  private:
    std::vector<Item> items;
    int active = -1;
};
enum class Edge
{
    Left,
    Right,
    Bottom
};
struct Splitter
{
    float minimumPanel = 270, minimumCenter = 374, gutter = 6;
    float limit(float panelWidth, float available) const;
};
struct Dock
{
    Edge edge = Edge::Right;
    float width = 300;
    Splitter limits;
    void layout(Rml::Element &panel, Rml::Element &splitter, Rml::Element &center, float available);
    void move(float pointer, float available);
    bool snap(float normalizedX);
};
} // namespace kit
