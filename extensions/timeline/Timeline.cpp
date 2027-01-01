#include <algorithm>
#include <cmath>
#include <kit/TimelineView.hpp>
#include <stdexcept>

namespace kit
{
void TimeWindow::fit(double length)
{
    if (!std::isfinite(length) || length <= 0)
        throw std::invalid_argument("Invalid timeline duration");
    duration = last = length;
    first = 0;
}
double TimeWindow::unit(double t) const
{
    return (t - first) / (last - first);
}
double TimeWindow::at(double x) const
{
    return std::lerp(first, last, std::clamp(x, 0., 1.));
}
void TimeWindow::zoom(double multiplier, double anchor)
{
    if (!std::isfinite(multiplier) || multiplier <= 0 || !std::isfinite(anchor))
        return;
    anchor = std::clamp(anchor, 0., 1.);
    double width = std::clamp((last - first) / multiplier, duration / 65536, duration);
    first = std::clamp(at(anchor) - width * anchor, 0., duration - width);
    last = std::min(duration, first + width);
}
void TimeWindow::pan(double fraction)
{
    if (!std::isfinite(fraction))
        return;
    double width = last - first;
    first = std::clamp(first + fraction * width, 0., std::max(0., duration - width));
    last = std::min(duration, first + width);
}
void TimeWindow::reveal(double t)
{
    if (t < first || t > last)
        pan(unit(t) - .5);
}
std::optional<double> nearestTime(std::span<const double> times, double t)
{
    if (times.empty())
        return {};
    auto it = std::ranges::lower_bound(times, t);
    if (it == times.end())
        return times.back();
    if (it == times.begin() || *it - t < t - it[-1])
        return *it;
    return it[-1];
}
KeyPresence presence(std::span<const double> times, double cursor, double proximity)
{
    auto nearest = nearestTime(times, cursor);
    if (!nearest)
        return KeyPresence::None;
    if (cursor == *nearest)
        return KeyPresence::Exact;
    if (std::abs(cursor - *nearest) <= proximity)
        return KeyPresence::Nearby;
    return cursor > times.front() && cursor < times.back() ? KeyPresence::Between : KeyPresence::None;
}
namespace
{
template <class T, class Time>
std::vector<TimeGroup> groups(const TimeWindow &view, std::span<const T> input, float width, Markers mode,
                              Time time)
{
    std::vector<TimeGroup> result;
    if (width <= 0 || mode == Markers::Hidden)
        return result;
    auto lo = std::ranges::lower_bound(input, view.first, {}, time);
    auto hi = std::ranges::upper_bound(input, view.last, {}, time);
    if (mode == Markers::Endpoints)
    {
        if (lo != hi && lo == input.begin())
            result.push_back({0, 1});
        if (lo != hi && hi == input.end() && input.size() > 1)
            result.push_back({input.size() - 1, input.size()});
        return result;
    }
    while (lo < hi)
    {
        auto end = lo + 1;
        if (mode == Markers::Auto)
        {
            double limit = time(*lo) + (view.last - view.first) * 20 / width;
            end = std::lower_bound(end, hi, limit, [&](const T &v, double t) { return time(v) < t; });
        }
        result.push_back({size_t(lo - input.begin()), size_t(end - input.begin())});
        lo = end;
    }
    return result;
}
float scale(Canvas &c)
{
    return c.GetContext()->GetDensityIndependentPixelRatio();
}
} // namespace
std::vector<TimeGroup> groupTimes(const TimeWindow &view, std::span<const double> times, float width,
                                  Markers mode)
{
    return groups(view, times, width, mode, [](double t) { return t; });
}
TimeGroup keysInRange(std::span<const double> times, double from, double to)
{
    if (!std::isfinite(from) || !std::isfinite(to))
        return {0, 0};
    if (from > to)
        std::swap(from, to);
    auto begin = std::ranges::lower_bound(times, from);
    auto end = std::upper_bound(begin, times.end(), to);
    return {size_t(begin - times.begin()), size_t(end - times.begin())};
}
namespace
{
constexpr float radius = 4.5f;
struct Bounds
{
    float left, right;
};
Bounds bounds(const TimeWindow &view, std::span<const double> times, TimeGroup group, float width, float s)
{
    auto x = [&](size_t i) { return float(view.unit(times[i]) * width); };
    float a = x(group.begin);
    if (group.count() == 1)
        return {a - radius * s, a + radius * s};
    // Grow coincident end markers inward so the bracket stays visible.
    float minimum = std::min(width, 5 * s);
    float b = std::min(width, std::max(a + minimum, x(group.end - 1)));
    return {std::min(a, b - minimum), b};
}
} // namespace
std::optional<TimeGroup> hitGroup(const TimeWindow &view, std::span<const double> times,
                                  std::span<const TimeGroup> marks, float width, float x, float padding)
{
    if (!std::isfinite(width) || !std::isfinite(x) || !std::isfinite(padding) ||
        width <= 0 || x < 0 || x > width || padding < 0)
        return {};
    std::optional<TimeGroup> best;
    float distance = 0;
    for (auto group : marks)
    {
        if (group.begin >= group.end || group.end > times.size())
            continue;
        auto [a, b] = bounds(view, times, group, width, 1);
        if (a > x + padding + 5)
            break;
        if (x < a - padding || x > b + padding)
            continue;
        // Overlapping diamonds in All mode are disambiguated by nearest center.
        float d = group.count() == 1 ? std::abs(x - (a + b) / 2) : std::abs(x - std::clamp(x, a, b));
        if (!best || d < distance)
        {
            distance = d;
            best = group;
        }
    }
    return best;
}
void paintLane(Canvas &c, const TimeWindow &view, std::span<const double> times,
               std::span<const TimeGroup> marks, float y, Color ink, Color background)
{
    paintLaneState(c, view, times, marks, y, ink, background, ink, {});
}
void paintLaneState(Canvas &c, const TimeWindow &view, std::span<const double> times,
                    std::span<const TimeGroup> marks, float y, Color ink, Color background, Color accent,
                    std::span<const size_t> selected, bool disabled)
{
    float s = scale(c), width = c.size().x;
    for (auto group : marks)
    {
        if (group.begin >= group.end || group.end > times.size())
            continue;
        auto [a, b] = bounds(view, times, group, width, s);
        auto first = std::ranges::lower_bound(selected, group.begin);
        auto count = size_t(std::lower_bound(first, selected.end(), group.end) - first);
        Color color = count ? accent : ink;
        if (group.count() == 1)
        {
            Point center{(a + b) / 2, y};
            c.diamond(center, radius * s, color);
            if (!count)
                c.diamond(center, 2.5f * s, background);
        }
        else
        {
            // Brackets span actual source timestamps, including coincident keys.
            c.rect(a, y - s, b - a, 2 * s, color);
            for (auto edge : {a, b - s})
                c.rect(edge, y - 3 * s, s, 6 * s, color);
            if (count)
                c.rect(a, y + 4 * s, count == group.count() ? b - a : 2 * s, 2 * s, color);
        }
        if (disabled)
            c.line({a, y + 5 * s}, {b, y - 5 * s}, s, ink);
    }
}
void paintTrace(Canvas &c, const TimeWindow &view, Axis values, std::span<const TimedValue> path,
                std::span<const TimedValue> keys, Color ink, Markers mode)
{
    auto [w, h] = c.size();
    float s = scale(c);
    auto xy = [&](const TimedValue &p) {
        return Point{float(view.unit(p.time) * w), (1 - values.unit(p.value)) * h};
    };
    auto it = std::ranges::lower_bound(path, view.first, {}, &TimedValue::time);
    if (it != path.begin())
        --it;
    for (; it != path.end() && it + 1 != path.end() && it->time <= view.last; ++it)
        c.line(xy(*it), xy(it[1]), 1.7f * s, ink);
    for (auto group : groups(view, keys, w / s, mode, [](auto &p) { return p.time; }))
    {
        auto pos = xy(keys[group.begin]);
        if (group.count() == 1)
            c.diamond(pos, 3.4f * s, ink);
        else
            c.circle(pos, 1.9f * s, ink);
    }
}
} // namespace kit
