#pragma once
#include "Models.hpp"
#include "Theme.hpp"
#include <RmlUi/Core.h>
#include <exception>
#include <functional>
#include <span>

namespace kit
{
using Point = Rml::Vector2f;

// The element clips and batches its primitives. Coordinates are local physical pixels.
class Canvas final : public Rml::Element
{
  public:
    using Element::Element;
    std::function<void(Canvas &)> paint;
    void rect(float x, float y, float w, float h, Color color);
    void line(Point a, Point b, float thickness, Color color);
    void diamond(Point center, float radius, Color color);
    void circle(Point center, float radius, Color color);
    void arc(Point center, float radius, float from, float to, float width, Color color);
    void sprite(Rml::Texture texture, Point center, Point size, float degrees, float opacity = 1);
    void image(Rml::Texture texture, Point origin, Point size, bool flip = false);
    Point size()
    {
        return {GetClientWidth(), GetClientHeight()};
    }
    Point relative(Point screen);

  private:
    friend class Host;
    std::exception_ptr *frameError = nullptr;
    Rml::Mesh mesh;
    void quad(Point a, Point b, Point c, Point d, Color color, bool flip = false);
    void flush(Rml::Texture texture = {});
    void OnRender() override;
};
struct Timeline
{
    float phase = 0;
    void paint(Canvas &, const Palette &, std::span<const float> keys) const;
};
// The document owns all focus targets. Router serializes popup lifetime.
class Popup
{
  public:
    Popup(Rml::Element &trigger, Rml::Element &overlay, std::vector<Rml::Element *> options);
    void show(bool open, int index = 0);
    void step(int direction);
    bool open() const
    {
        return visible;
    }
    Rml::Element &layer() const
    {
        return overlay;
    }
    std::string highlighted() const;
    bool contains(const std::string &id) const;
    // Form actions stay modal. Accept and cancel still close before dispatch.
    std::vector<std::string> keepOpen;
    void focus(const std::string &id);
    void edge(bool last);

  private:
    friend class Router;
    void seek(int start, int delta);
    bool eligible(Rml::Element *node) const;
    void validateIndex(int index) const;
    Rml::Element &trigger, &overlay;
    std::vector<Rml::Element *> choices;
    int highlight = 0;
    bool visible = false;
};
class AssetPicker
{
  public:
    struct Option
    {
        Rml::Element *button;
        Canvas *thumbnail;
        Rml::Texture image;
    };
    AssetPicker(Rml::Element &trigger, Canvas &preview, Rml::Element &overlay, std::vector<Option> items,
                bool flip);
    ~AssetPicker();
    AssetPicker(const AssetPicker &) = delete;
    AssetPicker &operator=(const AssetPicker &) = delete;
    Popup popup;
    bool open() const
    {
        return popup.open();
    }
    void choose(const std::string &id);
    void select(int index);
    int selected() const
    {
        return current;
    }

  private:
    std::vector<Rml::ObserverPtr<Rml::Element>> bound;
    std::vector<Option> items;
    int current = 0;
};
using ImagePicker = AssetPicker;
struct Curve
{
    Point control{.38f, .84f};
    void paint(Canvas &, const Palette &, float phase) const;
    float sample(float t) const;
};
class Tree
{
  public:
    explicit Tree(Canvas &area);
    ~Tree();
    Tree(const Tree &) = delete;
    float rowHeight = 26, indent = 10;
    std::function<void(Canvas &, int, float, float)> decorate;
    // Input order is depth-first. Call bind again on topology changes.
    void bind(std::span<const Row> rows);
    // True only when the pooled labels changed and need a second RML layout.
    bool update(int selected, float scale);
    void scroll(int delta);
    int press(Point local);
    enum class Navigation
    {
        Up,
        Down,
        Home,
        End,
        Left,
        Right,
        PageUp,
        PageDown
    };
    int navigate(Navigation);
    // Open the ancestor path and scroll to a source index, without changing selection.
    bool reveal(int rowIndex);
    void paint(const Palette &);
    int first() const
    {
        return offset;
    }
    int visible() const
    {
        return count;
    }

  private:
    Canvas &area;
    int offset = 0, count = 0, total = 0, active = -1;
    float height = 26;
    std::vector<Rml::ObserverPtr<Rml::Element>> labels;
    std::span<const Row> rows;
    std::vector<int> order;
    std::vector<bool> folded;
    void rebuild();
    void revealPosition(int pos);
    bool branch(int i) const;
};
} // namespace kit
