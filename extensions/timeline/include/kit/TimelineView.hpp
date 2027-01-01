#pragma once
#include <cstddef>
#include <kit/Controls.hpp>
#include <optional>
#include <span>
#include <vector>

namespace kit
{
// View coordinates only. Inputs are sorted in ascending time, in caller units.
struct TimeWindow
{
    double duration = 1, first = 0, last = 1;
    void fit(double length);
    void zoom(double multiplier, double anchor);
    // A fraction of the visible interval, not the full clip duration.
    void pan(double fraction);
    void reveal(double time);
    double at(double x) const;
    double unit(double time) const;
    double factor() const
    {
        return duration / (last - first);
    }
};
enum class KeyPresence
{
    None,
    Between,
    Nearby,
    Exact
};
KeyPresence presence(std::span<const double> times, double cursor, double proximity);
std::optional<double> nearestTime(std::span<const double> times, double time);
struct TimeGroup
{
    size_t begin, end; // half-open indices into the original array, never generated samples
    size_t count() const
    {
        return end - begin;
    }
};
struct TimedValue
{
    double time, value;
};
enum class Markers
{
    Auto,
    All,
    Endpoints,
    Hidden
};
std::vector<TimeGroup> groupTimes(const TimeWindow &, std::span<const double>, float widthDp, Markers);
void paintLane(Canvas &, const TimeWindow &, std::span<const double>, std::span<const TimeGroup>, float y,
               Color ink, Color background);
// Closed selection in source time. Call once per participating lane; reversed drags are valid.
TimeGroup keysInRange(std::span<const double> times, double from, double to);
// Use the same groups, view and logical width as groupTimes; x is local in dp.
// Returns the entire bracket. Ties resolve to the earlier group.
std::optional<TimeGroup> hitGroup(const TimeWindow &, std::span<const double>, std::span<const TimeGroup>,
                                  float widthDp, float xDp, float paddingDp = 2);
// Selected source indices must be sorted and unique. A notch indicates partial selection.
// As in paintLane, y is a local physical pixel offset.
void paintLaneState(Canvas &, const TimeWindow &, std::span<const double>, std::span<const TimeGroup>,
                    float y, Color ink, Color background, Color accent,
                    std::span<const size_t> selected, bool disabled = false);
// A trace may have a different sampling rate than its key markers.
void paintTrace(Canvas &, const TimeWindow &, Axis values, std::span<const TimedValue> path,
                std::span<const TimedValue> keys, Color ink, Markers);
} // namespace kit
