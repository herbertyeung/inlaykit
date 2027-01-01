# InlayKitTimeline 0.1.1

This C++20 extension depends on InlayKit 0.1.2 Widgets, not SDL. Use
`find_package(InlayKitTimeline 0.1.1 EXACT CONFIG REQUIRED)` and link
`InlayKit::Timeline`. With a source build, link the target directly.

Keep one ascending array of finite double times per track, in the same units
as the playhead. Duplicates are valid. Use `TimeWindow::fit` to reset the
view. The zoom anchor is a fraction of its width. `pan(fraction)` moves by
`fraction * (last - first)`, clamped to the clip. For a two-second view,
`pan(0.25)` moves half a second at any zoom level. `unit` can return
coordinates outside the view; `at` clamps.
`presence` distinguishes an exact time from a nearby key within the supplied
tolerance. `nearestTime` returns the original time.

```cpp
auto groups = kit::groupTimes(window, times, widthDp, kit::Markers::Auto);
if (auto hit = kit::hitGroup(window, times, groups, widthDp, localXDp)) {
    for (size_t index = hit->begin; index < hit->end; ++index)
        selectKey(index);
}
```

Regroup after data, width or window changes. Auto groups visible markers
within 20dp of the first marker in a group; All preserves each index.
Endpoints shows only visible endpoints of the original series. Hidden shows
no markers. A hit returns the whole group, not a sampled time.

Use `keysInRange(times, a, b)` on each relevant track. A reversed drag selects
the same keys, including duplicates at both boundaries. The result is a
half-open index range. Pass sorted unique selected indices to `paintLaneState`.
Its y coordinate is in physical pixels. A notch distinguishes partial selection.
`paintTrace` accepts separate curve samples and key markers. See
[LaneDemo.hpp](../../examples/showcase/LaneDemo.hpp) for a working example.
