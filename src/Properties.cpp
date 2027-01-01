#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <kit/Properties.hpp>
#include "interaction/NumberDrag.hpp"
#include <stdexcept>

namespace kit
{
void previewState(Rml::Element &sample, VisualState state)
{
    static constexpr const char *classes[] = {"normal",   "hover",    "pressed", "focused",
                                              "disabled", "selected", "invalid"};
    for (int i = 0; i < 7; ++i)
        sample.SetClass(classes[i], int(state) == i);
    if (auto *control = dynamic_cast<Rml::ElementFormControl *>(&sample))
        control->SetDisabled(state == VisualState::Disabled);
}
namespace
{
template <typename T>
std::optional<T> parseNumber(const std::string &value, T minimum, T maximum)
{
    T result = 0;
    auto end = value.data() + value.size();
    auto [ptr, code] = std::from_chars(value.data(), end, result);
    if (code != std::errc{} || ptr != end || !std::isfinite(result) || result < minimum || result > maximum)
        return {};
    return result;
}
} // namespace
DecimalDraft::DecimalDraft(Rml::ElementFormControlInput &control, double minimum, double maximum,
                           std::string unit)
    : field(control), low(minimum), high(maximum), suffix(std::move(unit))
{
    if (!std::isfinite(low) || !std::isfinite(high) || low > high)
        throw std::invalid_argument("Invalid decimal range");
}
void DecimalDraft::begin(std::optional<double> value)
{
    if (value && (!std::isfinite(*value) || *value < low || *value > high))
        throw std::invalid_argument("Invalid decimal value");
    baseline = value ? std::format("{}", *value) : "";
    cancel();
}
void DecimalDraft::cancel()
{
    field.SetValue(baseline);
    if (field.GetValue() != baseline)
        throw std::invalid_argument("Decimal draft requires a non-truncating text input");
    field.SetClass("invalid", false);
}
bool DecimalDraft::mixed() const
{
    return baseline.empty() && field.GetValue().empty();
}
std::optional<double> DecimalDraft::read() const
{
    return parseNumber(field.GetValue(), low, high);
}
bool DecimalDraft::commit(const std::function<bool(double)> &apply)
{
    if (field.IsDisabled() || !field.IsVisible(true))
        return false;
    auto text = field.GetValue();
    if (text != baseline)
    {
        auto value = parseNumber(text, low, high);
        auto old = parseNumber(baseline, low, high);
        bool changed = value && (!old || *value != *old || std::signbit(*value) != std::signbit(*old));
        if (!value || (changed && (!apply || !apply(*value))))
        {
            field.SetClass("invalid", true);
            return false;
        }
        baseline = std::move(text);
    }
    field.SetClass("invalid", false);
    return true;
}
std::optional<float> NumericInput::read() const
{
    return parseNumber(field.GetValue(), minimum, maximum);
}
void NumericInput::set(float value)
{
    if (!std::isfinite(value) || !std::isfinite(minimum) || !std::isfinite(maximum) || minimum > maximum)
        throw std::invalid_argument("Invalid numeric range");
    value = std::clamp(value, minimum, maximum);
    if (!resetValue)
        resetValue = value;
    baseline = precision < 0 ? std::format("{}", value) : std::format("{:.{}f}", value, precision);
    field.SetValue(baseline);
    if (!read())
        field.SetValue(baseline = std::format("{}", value));
    field.SetClass("invalid", false);
}
void NumericInput::revert()
{
    if (!baseline.empty())
        field.SetValue(baseline);
    field.SetClass("invalid", false);
}
void NumericInput::drag(float origin, float deltaDp, float sensitivity)
{
    set(origin + detail::NumberDrag{}.advance(deltaDp, sensitivity) * step);
}
void NumericInput::increment(int direction)
{
    if (auto v = read())
        set(*v + direction * step);
    else
        field.SetClass("invalid", true);
}
std::optional<std::array<float, 3>> VectorEditor::read() const
{
    std::array<float, 3> out{};
    for (unsigned i = 0; i < 3; ++i)
    {
        auto v = axis[i].read();
        if (!v)
            return {};
        out[i] = *v;
    }
    return out;
}
void VectorEditor::set(const std::array<float, 3> &v)
{
    for (unsigned i = 0; i < 3; ++i)
        axis[i].set(v[i]);
}
PropertyView::~PropertyView()
{
    restoreStyles();
}
void PropertyView::restoreStyles()
{
    for (auto &s : styles)
        if (s.node)
        {
            s.node->SetClass("numeric", s.numeric);
            s.node->SetClass("invalid", s.invalid);
        }
    styles.clear();
}
void PropertyView::reset(View &view, std::span<const Spec> specs)
{
    std::vector<NumericInput> next;
    next.reserve(specs.size());
    std::vector<NumericInput *> refs;
    for (auto &s : specs)
    {
        if (!std::isfinite(s.minimum) || !std::isfinite(s.maximum) || s.minimum > s.maximum ||
            !std::isfinite(s.step) || s.step <= 0 || s.precision < -1 || s.precision > 12 ||
            std::ranges::any_of(next, [&](auto &n) { return n.field.GetId() == s.id; }))
            throw std::invalid_argument("Invalid property: " + s.id);
        refs.push_back(
            &next.emplace_back(NumericInput{view.input(s.id), s.minimum, s.maximum, s.step, s.precision}));
    }
    styles.reserve(next.size());
    restoreStyles();
    owned.swap(next);
    fields.swap(refs);
    for (auto *n : fields)
    {
        styles.push_back({n->field.GetObserverPtr(), n->field.IsClassSet("numeric"), n->field.IsClassSet("invalid")});
        n->field.SetClass("numeric", true);
    }
}
void PropertyView::bind(NumericInput &input)
{
    if (find(&input.field))
        return;
    styles.push_back({input.field.GetObserverPtr(), input.field.IsClassSet("numeric"), input.field.IsClassSet("invalid")});
    input.field.SetClass("numeric", true);
    fields.push_back(&input);
}
void PropertyView::bind(VectorEditor &input)
{
    for (auto &f : input.axis)
        bind(f);
}
bool PropertyView::validate() const
{
    Rml::Element *bad = nullptr;
    for (auto *field : fields)
    {
        if (field->field.IsDisabled() || !field->field.IsVisible(true))
            continue;
        bool invalid = !field->read();
        field->field.SetClass("invalid", invalid);
        if (invalid && !bad)
            bad = &field->field;
    }
    if (bad)
        bad->Focus(true);
    return !bad;
}
bool PropertyView::step(Rml::Element *focus, int direction)
{
    if (auto *field = find(focus))
    {
        field->increment(direction);
        return true;
    }
    return false;
}
NumericInput *PropertyView::find(Rml::Element *focus) const
{
    for (auto *field : fields)
        if (&field->field == focus)
            return field;
    return nullptr;
}
Rml::Element &View::get(const std::string &id) const
{
    auto *node = doc.GetElementById(id);
    if (!node)
        throw std::runtime_error("Missing element: " + id);
    return *node;
}
Canvas &View::canvas(const std::string &id) const
{
    return dynamic_cast<Canvas &>(get(id));
}
Rml::ElementFormControlInput &View::input(const std::string &id) const
{
    return dynamic_cast<Rml::ElementFormControlInput &>(get(id));
}
void View::text(const std::string &id, const std::string &value)
{
    auto &node = get(id);
    if (node.GetAttribute<std::string>("last", "") != value)
    {
        node.SetAttribute("last", value);
        node.SetInnerRML(Rml::StringUtilities::EncodeRml(value));
    }
}
void View::label(const std::string &id, std::string_view en, std::string_view zh)
{
    auto translated = locale.lookup ? locale.lookup(id, {}, {}) : std::string{};
    text(id, translated.empty() ? std::string(chinese ? zh : en) : translated);
}
void View::fold(const std::string &section, bool collapsed)
{
    if (get(section).IsClassSet("hidden") == collapsed)
        return;
    get(section).SetClass("hidden", collapsed);
    invalidate();
}
void View::style(const std::string &name)
{
    if (!styleName.empty())
        doc.SetClass(styleName, false);
    styleName = name;
    if (!name.empty())
        doc.SetClass(name, true);
    invalidate();
}
void View::reload()
{
    doc.ReloadStyleSheet();
    invalidate();
}
void View::updateTree(Tree &tree, int selected)
{
    auto &ctx = *doc.GetContext();
    if (tree.update(selected, ctx.GetDensityIndependentPixelRatio()))
        ctx.Update();
}
void View::update(const std::function<void()> &layout)
{
    auto &ctx = *doc.GetContext();
    if (dirty || size != ctx.GetDimensions() || scale != ctx.GetDensityIndependentPixelRatio())
    {
        size = ctx.GetDimensions();
        scale = ctx.GetDensityIndependentPixelRatio();
        dirty = false;
        if (layout)
            layout();
        ++layouts;
    }
    ctx.Update();
}
} // namespace kit
