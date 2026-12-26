#include <algorithm>
#include <cmath>
#include <kit/Controls.hpp>
#include <numbers>

namespace kit
{
namespace
{
constexpr float rad = std::numbers::pi_v<float> / 180;
Point direction(float a)
{
    return {std::cos(a * rad), -std::sin(a * rad)};
}
float scale(Canvas &c)
{
    return c.GetContext()->GetDensityIndependentPixelRatio();
}
} // namespace
void Canvas::circle(Point p, float r, Color color)
{
    if (r <= 0)
        return;
    const int n = std::clamp(int(r * 2), 12, 72);
    int base = int(mesh.vertices.size());
    mesh.vertices.push_back({p, color, {}});
    for (int i = 0; i < n; ++i)
    {
        mesh.vertices.push_back({p + direction(-360.f * i / n) * r, color, {}});
        mesh.indices.insert(mesh.indices.end(), {base, base + 1 + i, base + 1 + (i + 1) % n});
    }
}
void Canvas::arc(Point p, float r, float start, float end, float stroke, Color color)
{
    int n = std::clamp(int(std::abs(end - start) * r * rad / 3), 8, 192);
    Point a = p + direction(start) * r;
    for (int i = 1; i <= n; ++i)
    {
        Point b = p + direction(std::lerp(start, end, float(i) / n)) * r;
        line(a, b, stroke, color);
        a = b;
    }
}
void Canvas::sprite(Rml::Texture texture, Point p, Point s, float angle, float opacity)
{
    if (opacity <= 0 || !texture)
        return;
    flush();
    Point x = direction(-angle) * (.5f * s.x), y = direction(-angle - 90) * (.5f * s.y);
    auto a = Rml::byte(255 * std::clamp(opacity, 0.f, 1.f));
    quad(p - x - y, p + x - y, p + x + y, p - x + y, {a, a, a, a});
    flush(texture);
}
float Axis::unit(double x) const
{
    if (!(end > start) || !std::isfinite(end - start) || !std::isfinite(x))
        throw std::invalid_argument("Invalid axis");
    return float(std::clamp((x - start) / (end - start), 0., 1.));
}
double Axis::at(float t) const
{
    if (!(end > start) || !std::isfinite(end - start) || !std::isfinite(t))
        throw std::invalid_argument("Invalid axis");
    return std::lerp(start, end, double(std::clamp(t, 0.f, 1.f)));
}
void PlotDomain::paintKeys(Canvas &c, Color color, std::span<const Point> keys) const
{
    Point prev{};
    bool first = true;
    for (auto key : keys)
    {
        auto p = unit(key);
        p.y = 1 - p.y;
        p *= c.size();
        if (!first)
            c.line(prev, p, scale(c), color);
        c.diamond(p, 3 * scale(c), color);
        first = false;
        prev = p;
    }
}
void RangeSlider::set(float fraction)
{
    if (!(value.step > 0) || !std::isfinite(value.step) || !std::isfinite(fraction))
        return;
    if (fraction >= 1)
        return value.set(value.maximum);
    float raw = std::lerp(value.minimum, value.maximum, std::clamp(fraction, 0.f, 1.f));
    value.set(value.minimum + std::round((raw - value.minimum) / value.step) * value.step);
}
void RangeSlider::paint(Canvas &c, const Palette &p) const
{
    float s = scale(c), r = 5 * s;
    auto [w, h] = c.size();
    if (value.maximum <= value.minimum)
        return;
    float t = (value.read().value_or(value.minimum) - value.minimum) / (value.maximum - value.minimum);
    float x = std::lerp(r, w - r, t);
    c.rect(r, h / 2 - 2 * s, w - 2 * r, 4 * s, p.border);
    c.rect(r, h / 2 - 2 * s, x - r, 4 * s, p.accent);
    c.circle({x, h / 2}, r, c.IsPseudoClassSet("hover") ? p.accent : p.text);
}
void AngleDial::paint(Canvas &c, const Palette &p) const
{
    auto size = c.size();
    float s = scale(c), r = std::min(size.x, size.y) * .45f;
    Point center = size * .5f;
    float a = low, b = high, v = value.read().value_or(0);
    for (float f : {.33f, .66f, 1.f})
        c.arc(center, f * r, 0, 360, s, p.grid);
    for (int i = 0; i < 360; i += 10)
        c.line(center + direction(float(i)) * r * .94f, center + direction(float(i)) * r, s, p.border);
    c.arc(center, r, a, b, 1.6f * s, a <= b ? p.accent : p.danger);
    for (auto limit : {a, b})
    {
        Point u = direction(limit);
        for (int i = 1; i < 10; i += 2)
            c.line(center + u * (i * r / 10), center + u * ((i + 1) * r / 10), s, p.muted);
        c.circle(center + u * r, 3 * s, p.accent);
    }
    c.line(center, center + direction(v) * r * .9f, 2 * s, p.text);
    c.circle(center + direction(v) * r * .9f, 4 * s, p.cursor);
    c.circle(center, 6 * s, p.cursor);
    c.circle(center, 2 * s, p.joint);
}
void AngleDial::move(Point p)
{
    p -= Point(.5f);
    if (p.Magnitude() < .02f)
        return;
    float a = low, b = high;
    if (a <= b && value.step > 0)
        value.set(std::clamp(std::round(std::atan2(-p.y, p.x) / rad / value.step) * value.step, a, b));
}
void drawSwitch(Canvas &c, const Palette &p, bool on)
{
    auto [w, h] = c.size();
    float r = std::min(w * .25f, h * .4f);
    auto bg = on ? p.accent : p.border;
    float left = std::max(0.f, (w - 4 * r) / 2);
    c.circle({left + r, h * .5f}, r, bg);
    c.circle({left + 3 * r, h * .5f}, r, bg);
    c.rect(left + r, h * .5f - r, 2 * r, 2 * r, bg);
    c.circle({left + (on ? 3 * r : r), h * .5f}, r * .73f, p.joint);
}
void drawGrid(Canvas &c, Color color, int columns, int rows)
{
    auto [w, h] = c.size();
    for (int i = 0; i <= columns && columns > 0; ++i)
        c.rect(i * w / columns, 0, 1, h, color);
    for (int j = 0; j <= rows && rows > 0; ++j)
        c.rect(0, j * h / rows, w, 1, color);
}
int DopeSheet::row(Canvas &c, float y, int count, float headerDp) const
{
    float top = headerDp * scale(c);
    return y < top ? -1 : int((y - top) * count / std::max(1.f, c.size().y - top));
}
void DopeSheet::paint(Canvas &c, const Palette &p, std::span<const Lane> lanes, float phase,
                      float headerDp) const
{
    if (lanes.empty())
        return;
    auto [w, h] = c.size();
    float s = scale(c), top = headerDp * s, rowH = (h - top) / float(lanes.size());
    c.rect(0, 0, w, top, p.header);
    for (size_t i = 0; i < lanes.size(); ++i)
        if (lanes[i].highlight)
            c.rect(0, top + i * rowH, w, rowH, p.selected);
    for (int i = 0; i <= 60; ++i)
    {
        float x = w * i / 60;
        c.rect(x, top - 5 * s, 1, 5 * s, p.muted);
        c.rect(x, top, 1, h - top, i % 5 ? p.minor : p.border);
    }
    for (size_t i = 0; i < lanes.size(); ++i)
    {
        float y = top + i * rowH;
        c.rect(0, y, w, 1, p.grid);
        for (float key : lanes[i].keys)
        {
            Point center{key * w, y + rowH / 2};
            Color color = lanes[i].highlight ? p.cursor : p.accent;
            c.diamond(center, 5.5f * s, color);
            c.diamond(center, 3.7f * s, lanes[i].highlight ? p.selected : p.canvas);
            c.diamond(center, 1.6f * s, color);
        }
    }
    c.rect(w * phase - s, 0, 1.5f * s, h, p.cursor);
}
float Series::sample(float time) const
{
    if (knots.empty())
        return 0;
    auto right = std::ranges::upper_bound(knots, time, {}, &Point::x);
    if (right == knots.begin())
        return knots.front().y;
    if (right == knots.end())
        return knots.back().y;
    auto a = right[-1], b = *right;
    float t = (time - a.x) / (b.x - a.x);
    return std::lerp(a.y, b.y, t * t * (3 - 2 * t));
}
int Series::nearest(Point p) const
{
    int index = -1;
    float min = .09f;
    for (int i = 0; i < int(knots.size()); ++i)
    {
        float d = (p - knots[i]).Magnitude();
        if (d < min)
        {
            index = i;
            min = d;
        }
    }
    return index;
}
void Series::move(int i, Point p)
{
    if (i < 0 || i >= int(knots.size()))
        return;
    if (i == 0 || i == int(knots.size()) - 1)
        p.x = knots[i].x;
    else
    {
        auto lo = std::nextafter(knots[i - 1].x, 1.f);
        auto hi = std::nextafter(knots[i + 1].x, 0.f);
        p.x = lo <= hi ? std::clamp(p.x, lo, hi) : knots[i].x;
    }
    knots[i] = {p.x, std::clamp(p.y, 0.f, 1.f)};
}
void Series::paint(Canvas &c, Color color, bool handles) const
{
    if (knots.size() < 2)
        return;
    auto size = c.size();
    float s = scale(c);
    auto map = [&](Point p) { return Point{p.x * size.x, (1 - p.y) * size.y}; };
    auto last = map(knots.front());
    for (int i = 1; i <= 192; ++i)
    {
        float t = i / 192.f;
        auto next = map({t, sample(t)});
        c.line(last, next, 1.65f * s, color);
        last = next;
    }
    if (handles)
        for (auto p : knots)
        {
            Point a = map(p);
            c.rect(a.x - 3 * s, a.y - 3 * s, 6 * s, 6 * s, color);
        }
}
} // namespace kit
