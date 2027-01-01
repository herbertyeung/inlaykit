#include <cmath>
#include <iostream>
#include <kit/TimelineView.hpp>
#include <stdexcept>
using namespace kit;
void require(bool ok)
{
    if (!ok)
        throw std::runtime_error("Timeline contract");
}
int main()
{
    TimeWindow view;
    view.fit(2.6333228);
    std::vector<double> times;
    for (int i = 0; i < 632; ++i)
        times.push_back(i / 240.);
    times.push_back(view.duration);
    auto original = times;
    auto check = [&](Markers mode, float dp) {
        auto marks = groupTimes(view, times, dp, mode);
        size_t index = 0;
        while (index < times.size() && times[index] < view.first)
            ++index;
        for (auto group : marks)
        {
            require(group.begin == index && group.end > index && times[group.end - 1] <= view.last);
            if (mode == Markers::All)
                require(group.count() == 1);
            index = group.end;
        }
        require(index == times.size() || times[index] > view.last);
        return marks.size();
    };
    require(check(Markers::Auto, 640) <= 33 && check(Markers::All, 640) == 633);
    require(groupTimes(view, times, 640, Markers::Hidden).empty());
    auto ends = groupTimes(view, times, 640, Markers::Endpoints);
    require(ends.size() == 2 && ends[0].begin == 0 && ends[1].begin == 632);
    require(presence(times, times[4], .005) == KeyPresence::Exact);
    require(presence(times, times[4] + 1.e-8, .005) == KeyPresence::Nearby);
    require(presence(times, .003, .00001) == KeyPresence::Between);
    require(presence({}, 0, .1) == KeyPresence::None);
    double anchor = view.at(.36);
    view.zoom(64, .36);
    require(groupTimes(view, times, 640, Markers::Endpoints).empty());
    require(std::abs(view.at(.36) - anchor) < 1.e-12);
    require(check(Markers::Auto, 640) == check(Markers::All, 640));
    const auto beforePan = view.first;
    const auto visible = view.last - view.first;
    view.pan(.25);
    require(std::abs(view.first - beforePan - visible * .25) < 1.e-12);
    view.reveal(1.75);
    require(std::abs(view.at(.5) - 1.75) < 1.e-12);
    view.pan(1000);
    require(view.last == view.duration);
    view.reveal(0);
    require(view.first == 0);
    view.zoom(.0001, 1);
    require(view.first == 0 && view.last == view.duration);
    std::vector<double> same{0, 0, 0, .1};
    require(groupTimes(view, same, 640, Markers::Auto).front().count() == 3);
    require(original == times && nearestTime(times, 999) == view.duration);
    view.fit(1);
    std::vector<double> lanes[] = {{.1, .1, .10000000001}, {.05, .13}, {.1, .2}};
    size_t total = 0;
    for (auto &lane : lanes)
        total += keysInRange(lane, .2, .05).count();
    require(total == 7);
    require(keysInRange(lanes[0], .1, .1).count() == 2);
    require(keysInRange(lanes[0], .10000000001, .10000000001).begin == 2);
    require(keysInRange({}, 0, 1).count() == 0);
    auto cluster = groupTimes(view, lanes[0], 500, Markers::Auto);
    require(hitGroup(view, lanes[0], cluster, 500, 55).value().count() == 3);
    require(!hitGroup(view, lanes[0], cluster, 500, 58));
    require(!hitGroup(view, lanes[0], cluster, 500, -1));
    auto singles = groupTimes(view, lanes[0], 500, Markers::All);
    require(hitGroup(view, lanes[0], singles, 500, 50).value().begin == 0);
    std::vector<double> overlap{.49, .5};
    singles = groupTimes(view, overlap, 200, Markers::All);
    require(hitGroup(view, overlap, singles, 200, 100).value().begin == 1);
    std::vector<double> tail{1, 1};
    auto endMarks = groupTimes(view, tail, 200, Markers::Auto);
    require(hitGroup(view, tail, endMarks, 200, 196, 0).value().count() == 2);
    require(!hitGroup(view, {}, endMarks, 200, 196));
    view.zoom(64, .1);
    for (float scale : {1.f, 1.25f, 1.5f, 2.f})
    {
        // Keep the drawable at 500 px, scale a 5 dp minimum-width bracket.
        float width = 500 / scale;
        cluster = groupTimes(view, lanes[0], width, Markers::Auto);
        require(hitGroup(view, lanes[0], cluster, width, (50 + 4 * scale) / scale).value().count() == 3);
        require(!hitGroup(view, lanes[0], cluster, width, (50 + 8 * scale) / scale));
    }
    std::cout << "PASS range, three lanes, subframes, grouped and single hit tests\n";
    std::cout << "PASS exact/near/between/none, 633 raw keys, grouped coverage, zoom, pan, coincident keys\n";
}
