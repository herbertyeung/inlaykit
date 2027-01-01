#pragma once
#include "Components.hpp"
#include "Layout.hpp"
#include "Locale.hpp"
#include <RmlUi/Core/Elements/ElementFormControlInput.h>
#include <array>
#include <optional>

namespace kit
{
enum class VisualState
{
    Normal,
    Hover,
    Pressed,
    Focused,
    Disabled,
    Selected,
    Invalid
};
// Preview-only state classes. Do not synthesize pointer or focus events.
void previewState(Rml::Element &sample, VisualState state);
struct NumericInput
{
    Rml::ElementFormControlInput &field;
    float minimum, maximum, step;
    int precision = -1;
    std::string baseline;
    std::optional<float> resetValue;
    void revert();
    std::optional<float> read() const;
    void set(float value);
    void increment(int direction);
    void drag(float origin, float deltaDp, float sensitivity = 1);
};
// Exact, locale-independent property editor over a borrowed text field.
// Render unit() beside the field. Drive commit only after IME composition ends.
// The callback may veto a change; it must not rebind or destroy the draft/field.
class DecimalDraft
{
  public:
    DecimalDraft(Rml::ElementFormControlInput &, double minimum, double maximum, std::string unit = {});
    DecimalDraft(const DecimalDraft &) = delete;
    void begin(std::optional<double> value);
    void cancel();
    bool mixed() const;
    std::string_view unit() const { return suffix; }
    std::optional<double> read() const;
    bool commit(const std::function<bool(double)> &apply);

  private:
    Rml::ElementFormControlInput &field;
    double low, high;
    std::string suffix, baseline;
};
struct VectorEditor
{
    std::array<NumericInput, 3> axis;
    std::optional<std::array<float, 3>> read() const;
    void set(const std::array<float, 3> &values);
};
// validate() checks visible, enabled fields. A Router commit concerns one field only.
class PropertyView
{
  public:
    PropertyView() = default;
    PropertyView(const PropertyView &) = delete;
    ~PropertyView();
    struct Spec
    {
        std::string id;
        float minimum, maximum, step;
        int precision = -1;
    };
    // Rebind after a schema change, between gestures. Controls belong to the document.
    void reset(class View &, std::span<const Spec>);
    void bind(NumericInput &input);
    void bind(VectorEditor &input);
    bool validate() const;
    bool step(Rml::Element *focused, int direction);
    NumericInput *find(Rml::Element *focused) const;

  private:
    struct BindingStyle
    {
        Rml::ObserverPtr<Rml::Element> node;
        bool numeric, invalid;
    };
    std::vector<BindingStyle> styles;
    void restoreStyles();
    std::vector<NumericInput> owned;
    std::vector<NumericInput *> fields;
};
class View
{
  public:
    explicit View(Rml::ElementDocument &root) : doc(root) {}
    Rml::Element &get(const std::string &id) const;
    Canvas &canvas(const std::string &id) const;
    Rml::ElementFormControlInput &input(const std::string &id) const;
    void text(const std::string &id, const std::string &value);
    void label(const std::string &id, std::string_view english, std::string_view chinese);
    Locale locale;
    bool chinese = false;
    void fold(const std::string &section, bool collapsed);
    void theme(bool light);
    void theme(const Theme &);
    Metrics metrics;
    void style(const std::string &name);
    Palette colors = Palette::theme(false);
    void invalidate()
    {
        dirty = true;
    }
    void update(const std::function<void()> &layout = {});
    void updateTree(Tree &, int selected);
    void reload();
    unsigned layouts = 0;

  private:
    Rml::ElementDocument &doc;
    bool dirty = true;
    bool customTheme = false;
    std::string styleName;
    Rml::Vector2i size{};
    float scale = 0;
};
} // namespace kit
