#pragma once

#include <kit/Router.hpp>
#include <kit/TimelineView.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <memory>

class LaneDemo
{
  public:
    LaneDemo(kit::Host &owner, kit::Router &events, kit::View &view)
        : host(owner), router(events), ui(view)
    {
        auto &doc = *ui.get("menu").GetOwnerDocument();
        auto *layer = doc.AppendChild(doc.CreateElement("div"));
        layer->SetId("laneLayer");
        layer->SetClassNames("overlay scrim hidden");
        layer->SetInnerRML(R"rml(
        <div class="pop" style="left:6%;right:6%;top:6%;bottom:6%;overflow:auto">
          <div style="left:0;right:0;top:0;bottom:0;min-width:510dp;min-height:372dp">
            <div id="laneTitle" style="left:16dp;top:18dp;font-size:var(--heading);font-weight:bold"/>
            <button id="laneLess" style="right:166dp;top:12dp;width:44dp">-</button>
            <button id="laneMore" style="right:116dp;top:12dp;width:44dp">+</button>
            <button id="laneFit" style="right:16dp;top:12dp;width:94dp"/>
            <div id="laneHelp" class="muted" style="left:16dp;top:54dp"/>
            <div id="laneA" style="left:16dp;top:83dp"/>
            <div id="laneB" style="left:16dp;top:119dp"/>
            <div id="laneC" style="left:16dp;top:155dp"/>
            <canvas id="laneRows" style="left:106dp;right:16dp;top:74dp;height:108dp;border:1dp var(--border)"/>
            <div id="laneTraceLabel" class="muted" style="left:16dp;top:198dp"/>
            <canvas id="laneTrace" style="left:106dp;right:16dp;top:190dp;bottom:92dp;pointer-events:none;tab-index:none"/>
            <div id="laneStatus" style="left:16dp;bottom:60dp"/>
            <input id="laneSeconds" type="text" style="left:16dp;bottom:14dp;width:212dp"/>
            <div style="left:236dp;bottom:22dp">s</div>
            <button id="laneSeek" style="left:258dp;bottom:14dp;width:84dp"/>
            <button id="laneDone" class="primary" style="right:16dp;bottom:14dp;width:94dp"/>
          </div>
        </div>)rml");
        seconds = std::make_unique<kit::DecimalDraft>(ui.input("laneSeconds"), 0., 1., "s");
        for (int i = 0; i <= 128; ++i)
        {
            double t = i / 128.;
            path.push_back({t, amplitude(t)});
        }
        for (double t : times[0])
            markers.push_back({t, amplitude(t)});
        ui.canvas("laneRows").paint = [this](auto &c) { paint(c); };
        ui.canvas("laneTrace").paint = [this](auto &c) {
            auto &p = ui.colors;
            c.rect(0, 0, c.size().x, c.size().y, p.canvas);
            kit::drawGrid(c, p.grid, 10, 4);
            kit::paintTrace(c, window, {-1, 1}, path, markers, p.accent, kit::Markers::Auto);
            playhead(c);
        };
    }

    ~LaneDemo()
    {
        if (popup && popup->open())
            router.dismiss();
        auto &layer = ui.get("laneLayer");
        layer.GetParentNode()->RemoveChild(&layer);
    }

    void open()
    {
        if (popup && popup->open())
            return;
        auto *trigger = &ui.get("menu");
        if (!trigger->IsVisible(true) || host.context().GetFocusElement() == &ui.get("demoView"))
            trigger = &ui.get("demoView");
        std::vector<Rml::Element *> choices;
        for (auto id : {"laneRows", "laneLess", "laneMore", "laneFit", "laneSeconds", "laneSeek", "laneDone"})
            choices.push_back(&ui.get(id));
        popup = std::make_unique<kit::Popup>(*trigger, ui.get("laneLayer"), std::move(choices));
        popup->keepOpen = {"laneRows", "laneLess", "laneMore", "laneFit", "laneSeconds", "laneSeek"};
        bool zh = router.chinese;
        ui.text("laneTitle", zh ? "多轨关键帧与曲线" : "Keyframes and curves");
        ui.text("laneHelp", zh ? "单击选整组，Ctrl 加选。方向键切换轨道和原键。"
                               : "Click a group. Ctrl adds keys. Arrows step through tracks and keys.");
        ui.text("laneA", zh ? "振幅" : "Amplitude");
        ui.text("laneB", zh ? "相位" : "Phase");
        ui.text("laneC", zh ? "增益" : "Gain");
        ui.text("laneTraceLabel", zh ? "参考振幅" : "Ref. amplitude");
        ui.text("laneFit", zh ? "显示全部" : "Fit all");
        ui.text("laneSeek", zh ? "定位" : "Seek");
        ui.text("laneDone", zh ? "关闭" : "Close");
        seconds->begin(cursor);
        auto *source = host.context().GetFocusElement();
        router.open(*popup, 0, source && source->IsVisible(true) && !source->GetId().empty() ? source : trigger);
        update();
    }

    bool action(const std::string &id)
    {
        if (id == "laneDone")
            return true;
        if (!popup || !popup->open())
            return false;
        if (id == "laneFit")
            window.fit(1);
        else if (id == "laneMore" || id == "laneLess")
            window.zoom(id == "laneMore" ? 4. : .25, window.unit(cursor));
        else if (id == "laneSeconds" || id == "laneSeek")
        {
            if (!seconds->commit([&](double t) {
                    cursor = t;
                    window.reveal(t);
                    return true;
                }))
                popup->focus("laneSeconds");
        }
        else if (id != "laneRows")
            return false;
        update();
        return true;
    }

    bool route(const SDL_Event &e)
    {
        if (!popup || !popup->open() || router.menus.active() || host.composing())
            return false;
        auto &ctx = host.context();
        auto &rows = ui.canvas("laneRows");
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT)
        {
            auto pos = kit::Point{e.button.x, e.button.y} * SDL_GetWindowPixelDensity(host.window());
            if (ctx.GetElementAtPoint(pos) != &rows)
                return false;
            popup->focus("laneRows");
            auto uv = rows.relative(pos);
            lane = std::clamp(int(uv.y * 3), 0, 2);
            float width = rows.size().x / ctx.GetDensityIndependentPixelRatio();
            auto groups = kit::groupTimes(window, times[lane], width, kit::Markers::Auto);
            if (auto group = kit::hitGroup(window, times[lane], groups, width, uv.x * width))
                select(*group, SDL_GetModState() & SDL_KMOD_CTRL);
            else
            {
                cursor = window.at(uv.x);
                seconds->begin(cursor);
            }
            update();
            return true;
        }
        if (e.type != SDL_EVENT_KEY_DOWN || ctx.GetFocusElement() != &rows)
            return false;
        auto key = e.key.key;
        if (key == SDLK_UP || key == SDLK_DOWN)
            lane = (lane + (key == SDLK_UP ? 2 : 1)) % 3;
        else if (key != SDLK_LEFT && key != SDLK_RIGHT)
            return false;
        const auto &track = times[lane];
        auto i = key == SDLK_RIGHT ? std::ranges::upper_bound(track, cursor)
                                   : std::ranges::lower_bound(track, cursor);
        // Horizontal steps require a key in that direction. Only track changes clamp.
        if ((key == SDLK_LEFT && i == track.begin()) || (key == SDLK_RIGHT && i == track.end()))
            return true;
        if (key == SDLK_LEFT || i == track.end())
            --i;
        const auto index = size_t(i - track.begin());
        select({index, index + 1}, e.key.mod & SDL_KMOD_CTRL);
        update();
        return true;
    }

    void update()
    {
        if (!popup || !popup->open())
            return;
        bool zh = router.chinese;
        size_t count = selected[0].size() + selected[1].size() + selected[2].size();
        auto &status = ui.get("laneStatus");
        bool invalid = ui.input("laneSeconds").IsClassSet("invalid");
        if (invalid)
            ui.text("laneStatus", zh ? "请输入 0 到 1 之间的秒数。" : "Enter a time from 0 to 1 second.");
        else
            ui.text("laneStatus", zh ? std::format("已选 {} 键，视域 {:.6f} – {:.6f} s", count, window.first, window.last)
                                     : std::format("{} selected, range {:.6f} – {:.6f} s", count, window.first, window.last));
        status.SetClass("active-key", invalid);
    }

  private:
    kit::Host &host;
    kit::Router &router;
    kit::View &ui;
    std::unique_ptr<kit::Popup> popup;
    std::unique_ptr<kit::DecimalDraft> seconds;
    kit::TimeWindow window;
    int lane = 0;
    double cursor = 13. / 30.;
    const std::array<std::vector<double>, 3> times{{
        {.07, .22, 13. / 30., .4333333333333334, .434, .62, .82, .94},
        {.18, .31, .55, .86},
        {.08, .24, .45, .65, .651, .652, .91}}};
    std::array<std::vector<size_t>, 3> selected{{{2}, {}, {}}};
    std::vector<kit::TimedValue> path, markers;

    static double amplitude(double t) { return .72 * std::sin(t * 11.) + .14 * std::sin(t * 26.); }

    void select(kit::TimeGroup group, bool add)
    {
        if (!add)
            for (auto &indices : selected)
                indices.clear();
        auto &indices = selected[lane];
        for (size_t i = group.begin; i < group.end; ++i)
        {
            auto pos = std::ranges::lower_bound(indices, i);
            if (pos == indices.end() || *pos != i)
                indices.insert(pos, i);
        }
        cursor = times[lane][group.begin];
        seconds->begin(cursor);
        window.reveal(cursor);
    }

    void playhead(kit::Canvas &c)
    {
        float s = host.context().GetDensityIndependentPixelRatio();
        c.rect(float(window.unit(cursor) * c.size().x), 0, s, c.size().y, ui.colors.cursor);
    }

    void paint(kit::Canvas &c)
    {
        auto &p = ui.colors;
        float width = c.size().x, height = c.size().y / 3;
        float dp = width / host.context().GetDensityIndependentPixelRatio();
        for (int i = 0; i < 3; ++i)
        {
            auto background = lane == i ? p.selected : p.canvas;
            c.rect(0, height * i, width, height, background);
            auto groups = kit::groupTimes(window, times[i], dp, kit::Markers::Auto);
            kit::paintLaneState(c, window, times[i], groups, (i + .5f) * height, p.muted,
                                background, p.accent, selected[i]);
        }
        playhead(c);
    }
};
