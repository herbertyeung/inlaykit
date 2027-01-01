#include <kit/Router.hpp>
#include "NumberDrag.hpp"
#include <algorithm>

namespace kit
{
void Router::scrub(Canvas &area, Point screen, float &phase)
{
    auto old = phase;
    phase = area.relative(screen).x;
    host.capture(
        area, [&phase](Point p) { phase = p.x; }, nullptr,
        [&phase, old](bool ok) {
            if (!ok)
                phase = old;
        });
}
void Router::numberGesture(Rml::Element &area, NumericInput &input, std::function<void(Point)> move,
                           Rml::Element *space)
{
    // Finish a replaced gesture before snapshotting its possibly shared field.
    if (host.captured())
        host.cancel();
    auto initial = input.field.GetValue();
    auto reset = input.resetValue;
    bool invalid = input.field.IsClassSet("invalid");
    auto baseline = input.baseline;
    host.capture(area, std::move(move), space, [this, &input, initial, baseline, reset, invalid](bool accepted) {
        if (!accepted || input.field.IsDisabled() || initial == input.field.GetValue())
        {
            input.baseline = baseline;
            input.resetValue = reset;
            input.field.SetValue(initial);
            input.field.SetClass("invalid", invalid);
        }
        else
            submit(input);
    });
}
void Router::dragNumber(Rml::Element &area, Point screen, NumericInput &input)
{
    if (input.field.IsDisabled())
        return;
    auto start = input.read();
    if (!start)
        return;
    if (host.captured())
    {
        // Rolling back a preview can restore different text on this same field.
        host.cancel();
        start = input.read();
        if (input.field.IsDisabled() || !start)
            return;
    }
    float ratio = host.context().GetDensityIndependentPixelRatio();
    float width = float(host.context().GetDimensions().x);
    numberGesture(
        area, input,
        [&input, start, screen, drag = detail::NumberDrag{}, width, ratio](Point p) mutable {
            auto mods = SDL_GetModState();
            float factor = mods & SDL_KMOD_SHIFT ? .1f : mods & SDL_KMOD_CTRL ? 10.f : 1.f;
            const float units = drag.advance((p.x * width - screen.x) / ratio, factor);
            input.set(*start + units * input.step);
        },
        &doc);
}
void Router::slide(Canvas &area, Point screen, RangeSlider slider)
{
    if (slider.value.field.IsDisabled())
        return;
    auto move = [slider, &area](Point p) mutable {
        float r = 5 * area.GetContext()->GetDensityIndependentPixelRatio(), w = area.size().x;
        slider.set((p.x * w - r) / std::max(1.f, w - 2 * r));
    };
    numberGesture(area, slider.value, move, nullptr);
    move(area.relative(screen));
}
void Router::dial(Canvas &area, Point screen, AngleDial dial)
{
    if (dial.value.field.IsDisabled())
        return;
    auto move = [dial](Point p) mutable { dial.move(p); };
    numberGesture(area, dial.value, move, nullptr);
    move(area.relative(screen));
}
void Router::moveKnot(Canvas &area, Point screen, Series &series)
{
    auto p = area.relative(screen);
    int index = series.nearest({p.x, 1 - p.y});
    if (index < 0)
        return;
    auto initial = series.knots[index];
    host.capture(
        area, [index, &series](Point xy) { series.move(index, {xy.x, 1 - xy.y}); }, nullptr,
        [index, &series, initial](bool ok) {
            if (!ok)
                series.knots.at(index) = initial;
        });
}
void Router::edit(Canvas &area, Point screen, Curve &curve)
{
    auto old = curve.control;
    auto drag = [&curve](Point p) { curve.control = {std::clamp(p.x, .01f, .99f), 1 - p.y}; };
    drag(area.relative(screen));
    host.capture(area, drag, nullptr, [&curve, old](bool ok) {
        if (!ok)
            curve.control = old;
    });
}
void Router::split(Canvas &area, Rml::Element &parent, Dock &dock, View &ui)
{
    auto initial = dock;
    host.capture(
        area,
        [this, &dock, &ui, &parent](Point p) {
            bool vertical = dock.edge == Edge::Bottom;
            float extent = (vertical ? parent.GetClientHeight() : parent.GetClientWidth()) /
                           host.context().GetDensityIndependentPixelRatio();
            dock.move((vertical ? p.y : p.x) * extent, extent);
            ui.invalidate();
        },
        &parent,
        [&dock, &ui, initial](bool ok) {
            if (!ok)
            {
                dock = initial;
                ui.invalidate();
            }
        });
}
} // namespace kit
