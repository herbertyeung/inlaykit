#include "Gallery.hpp"
#include "Showcase.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <windows.h>

#include <psapi.h>

namespace
{
void check(bool test, const std::string &message)
{
    if (!test)
        throw std::runtime_error(message);
}
struct Input
{
    Showcase &app;
    void mouse(Uint32 type, const char *id, float fraction = .5f, float height = .5f,
               Uint8 button = SDL_BUTTON_LEFT, Uint8 clicks = 1)
    {
        auto &node = app.ui.get(id);
        auto p = (node.GetAbsoluteOffset() +
                  kit::Point{fraction * node.GetClientWidth(), height * node.GetClientHeight()}) /
                 SDL_GetWindowPixelDensity(app.host.window());
        SDL_Event e{};
        e.type = type;
        if (type == SDL_EVENT_MOUSE_MOTION)
        {
            e.motion.x = p.x;
            e.motion.y = p.y;
        }
        else
        {
            e.button.x = p.x;
            e.button.y = p.y;
            e.button.button = button;
            e.button.clicks = clicks;
        }
        app.route(e);
    }
    void click(const char *id)
    {
        mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, id);
        mouse(SDL_EVENT_MOUSE_BUTTON_UP, id);
        check(app.frame(), "Click render");
    }
    void key(SDL_Keycode code, SDL_Keymod mod = 0)
    {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.key = code;
        e.key.mod = mod;
        app.route(e);
    }
    void right(const char *id)
    {
        mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, id, .5f, .5f, SDL_BUTTON_RIGHT);
        mouse(SDL_EVENT_MOUSE_BUTTON_UP, id, .5f, .5f, SDL_BUTTON_RIGHT);
        app.frame();
    }
    void twice(const char *id)
    {
        click(id);
        mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, id, .5f, .5f, SDL_BUTTON_LEFT, 2);
        mouse(SDL_EVENT_MOUSE_BUTTON_UP, id, .5f, .5f, SDL_BUTTON_LEFT, 2);
        app.frame();
    }
};
// Use the real widget editing path without replacing the user's Windows clipboard.
struct TestClipboard : Rml::SystemInterface
{
    Rml::SystemInterface *previous = Rml::GetSystemInterface();
    std::string text;
    TestClipboard()
    {
        Rml::SetSystemInterface(this);
    }
    ~TestClipboard() override
    {
        Rml::SetSystemInterface(previous);
    }
    double GetElapsedTime() override
    {
        return previous->GetElapsedTime();
    }
    void GetClipboardText(std::string &out) override
    {
        out = text;
    }
    void SetClipboardText(const std::string &value) override
    {
        text = value;
    }
};
void desktopTests(Showcase &a, Input &input)
{
    auto &ui = a.ui;
    auto &browser = a.catalog->browser;
    input.click("desktopTab");
    check(browser.count() == 10000 && ui.get("itemArea").GetNumChildren() < 200, "Virtual pool");
    input.click("demoFile");
    input.click("kitMenu0_3");
    check(a.router.modal() && ui.get("kitMenu0_3").IsClassSet("disabled"), "Disabled command");
    input.mouse(SDL_EVENT_MOUSE_MOTION, "demoView");
    a.frame();
    check(ui.get("demoView").IsClassSet("chosen"), "Hover switches menu bar");
    input.click("kitMenu0_0");
    check(a.state.ghost, "Check action");
    input.click("demoView");
    input.click("kitMenu0_0");
    input.click("demoView");
    input.mouse(SDL_EVENT_MOUSE_MOTION, "kitMenu0_2");
    input.mouse(SDL_EVENT_MOUSE_MOTION, "kitMenu1_0");
    a.frame();
    check(ui.get("kitMenu2_1").IsVisible(true), "Nested hover");
    input.key(SDLK_ESCAPE);
    check(a.router.modal(), "Escape closes one level");
    input.key(SDLK_ESCAPE);
    input.key(SDLK_LEFT);
    check(ui.get("demoEdit").IsClassSet("chosen"), "Keyboard switches bar");
    input.key(SDLK_ESCAPE);
    input.key(SDLK_F10);
    input.key(SDLK_END);
    input.key(SDLK_ESCAPE);
    check(!a.router.modal(), "Keyboard dismissal");
    input.key(SDLK_F, SDL_KMOD_CTRL);
    check(a.host.context().GetFocusElement() == &ui.input("itemSearch"), "Menu shortcut");
    auto &area = ui.canvas("itemArea");
    auto at = [&](Uint32 type, float x, float y) {
        float ratio = a.host.context().GetDensityIndependentPixelRatio();
        input.mouse(type, "itemArea", x * ratio / area.size().x, y * ratio / area.size().y);
    };
    at(SDL_EVENT_MOUSE_BUTTON_DOWN, 28, 25);
    at(SDL_EVENT_MOUSE_BUTTON_UP, 28, 25);
    auto first = browser.selection.current;
    check(first >= 0 && browser.selection.ids.size() == 1,
          "Item select id=" + std::to_string(first) +
              " size=" + std::to_string(browser.selection.ids.size()));
    input.key(SDLK_RIGHT, SDL_KMOD_SHIFT);
    check(browser.selection.ids.size() == 2, "Range selection");
    input.key(SDLK_RIGHT, SDL_KMOD_CTRL);
    input.key(SDLK_SPACE, SDL_KMOD_CTRL);
    check(browser.selection.ids.size() == 3, "Toggle selection");
    auto selected = browser.selection.ids;
    for (int mode : {1, 2, 3, 4, 0})
    {
        input.click("viewMode");
        input.click(("kitMenu0_" + std::to_string(mode)).c_str());
        check(browser.mode == mode && browser.selection.ids == selected, "Mode retains IDs");
    }
    input.click("viewMode");
    input.mouse(SDL_EVENT_MOUSE_MOTION, "kitMenu0_6");
    input.click("kitMenu1_1");
    check(browser.selection.ids == selected, "Sort retains IDs");
    input.click("itemSearch");
    SDL_Event text{};
    text.type = SDL_EVENT_TEXT_INPUT;
    text.text.text = "orchid";
    a.router.dispatch(text);
    a.frame();
    check(browser.count() == 3333 && browser.selection.ids == selected, "Search retains IDs");
    input.key(SDLK_ESCAPE);
    a.frame();
    check(browser.count() == 10000, "Search rollback");
    at(SDL_EVENT_MOUSE_BUTTON_DOWN, 1, 1);
    at(SDL_EVENT_MOUSE_MOTION, 150, 60);
    at(SDL_EVENT_MOUSE_BUTTON_UP, 150, 60);
    check(browser.selection.ids.size() == 2, "Box selection");
    at(SDL_EVENT_MOUSE_BUTTON_DOWN, 30, 30);
    input.mouse(SDL_EVENT_MOUSE_MOTION, "dropZone");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "dropZone");
    a.frame();
    check(ui.get("dropZone").GetInnerRML().ends_with("2"), "Drag selected payload");
    input.right("itemArea");
    input.click("kitMenu0_7");
    check(browser.selection.ids.size() == 10000, "Context select all");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "itemArea", .98f, .99f, SDL_BUTTON_RIGHT);
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "itemArea", .98f, .99f, SDL_BUTTON_RIGHT);
    auto &last = ui.get("kitMenu0_8");
    auto bounds = a.host.context().GetDimensions();
    check(last.GetAbsoluteLeft() + last.GetOffsetWidth() <= bounds.x &&
              last.GetAbsoluteTop() + last.GetOffsetHeight() <= bounds.y,
          "Context bounds");
    input.key(SDLK_ESCAPE);
    input.click("basicTab");
    input.click("tryCombo");
    input.key(SDLK_END);
    input.key(SDLK_ESCAPE);
    check(ui.get("tryCombo").GetInnerRML().starts_with("Lagoon"), "Combo cancel");
    input.key(SDLK_F4);
    input.key(SDLK_DOWN);
    input.key(SDLK_RETURN);
    check(ui.get("tryCombo").GetInnerRML().starts_with("Amber"), "Combo apply");
    {
        TestClipboard clipboard;
        auto initial = ui.input("tryInput").GetValue();
        input.twice("tryInput");
        input.right("tryInput");
        input.click("kitMenu0_1");
        check(clipboard.text == initial, "Double click + copy");
        input.right("tryInput");
        input.click("kitMenu0_0");
        check(ui.input("tryInput").GetValue().empty(), "Cut");
        clipboard.text = "中文 text";
        input.right("tryInput");
        input.click("kitMenu0_2");
        check(ui.input("tryInput").GetValue() == clipboard.text, "UTF8 paste");
        input.right("tryInput");
        input.click("kitMenu0_4");
        input.key(SDLK_ESCAPE);
        check(ui.input("tryInput").GetValue() == initial, "Text cancel");
    }
    input.click("fieldTab");
    auto drag = [&](SDL_Keymod mod) {
        SDL_SetModState(mod);
        input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "tn", .15f);
        input.mouse(SDL_EVENT_MOUSE_MOTION, "tn", .35f);
        input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "tn", .35f);
        SDL_SetModState(0);
        auto delta = std::stof(ui.input("tn").GetValue()) - 48;
        input.right("tn");
        input.click("kitMenu0_5");
        check(ui.input("tn").GetValue() == "48", "Reset number");
        return delta;
    };
    auto fine = drag(SDL_KMOD_SHIFT), normal = drag(0), fast = drag(SDL_KMOD_CTRL);
    check(fine > 0 && fine < normal && normal < fast, "Direct drag modifier speeds");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "tn", .2f);
    input.mouse(SDL_EVENT_MOUSE_MOTION, "tn", .7f);
    input.key(SDLK_ESCAPE);
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "tn", .7f);
    check(!a.host.captured() && ui.input("tn").GetValue() == "48", "Direct drag cancelled");
    input.twice("tn");
    text.text.text = "26";
    a.router.dispatch(text);
    input.key(SDLK_RETURN);
    check(ui.input("tn").GetValue() == "26", "Numeric text enter");
    input.twice("tn");
    text.text.text = "39";
    a.router.dispatch(text);
    input.key(SDLK_ESCAPE);
    check(ui.input("tn").GetValue() == "26", "Numeric text escape");
    input.click("tryRange");
    input.key(SDLK_END);
    check(ui.input("tn").GetValue() == "100", "Slider end");
    input.click("tryAsset");
    input.key(SDLK_END);
    input.key(SDLK_RETURN);
    check(a.assets.selected() == 2, "Combo end");
    input.click("canvasTab");
    input.click("tryTree");
    input.key(SDLK_END);
    a.frame();
    check(ui.get("feedback").GetInnerRML().find("10000") != std::string::npos,
          "Tree end: " + ui.get("feedback").GetInnerRML());
    input.key(SDLK_HOME);
    a.frame();
    std::cout << "PASS menu hover/keyboard/submenus, item modes/search/sort/box/drop/10000, text clipboard, "
                 "numeric drag/reset, tree, slider, combo\n";
}
size_t privateBytes()
{
    PROCESS_MEMORY_COUNTERS_EX p{};
    check(
        GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&p), sizeof(p)),
        "Memory");
    return p.PrivateUsage;
}
} // namespace
void galleryTests(Showcase &a)
{
    Input input{a};
    auto &ui = a.ui;
    auto &ctx = a.host.context();
    a.frame();
    input.click("galleryTab");
    check(a.state.gallery && !ui.get("workspace").IsVisible(true), "Page visibility");
    desktopTests(a, input);
    constexpr const char *states[]{"normal",   "hover",    "pressed", "focused",
                                   "disabled", "selected", "invalid"};
    for (auto id : {"basicTab", "fieldTab", "canvasTab", "panelTab"})
    {
        input.click(id);
        check(ui.get(id).IsClassSet("selected"), id);
        for (int row = 0; row < 5; ++row)
            for (int col = 0; col < 7; ++col)
            {
                auto &node = ui.get("cell" + std::to_string(row) + std::to_string(col));
                check(node.IsVisible(true) && node.IsClassSet(states[col]) && node.GetClientWidth() > 20,
                      "State matrix");
            }
    }
    input.click("tryDialog");
    check(a.router.modal(), "Dialog");
    input.key(SDLK_ESCAPE);
    a.frame();
    check(ctx.GetFocusElement() == &ui.get("tryDialog"), "Return focus to actual trigger");
    input.click("tryMenu");
    input.click("kitMenu0_0");
    check(!a.router.modal(), "Menu reload");
    input.click("tryB");
    check(ui.get("tryWorkspace").IsVisible(true), "Nested tab");
    input.key(SDLK_LEFT);
    a.frame();
    check(a.catalog->exampleTabs.index() == 0, "Tab keyboard");
    input.click("tryDock");
    float before = ui.get("sampleDock").GetClientWidth();
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "trySplit");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "panelPage", .5f);
    a.frame();
    check(ui.get("sampleDock").GetClientWidth() != before, "Sample dock");
    input.click("canvasTab");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "tryTime", .2f);
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "tryTime", .7f);
    check(std::abs(a.state.phase - .7f) < .01f, "Gallery seek");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "tryCurve", .55f, .65f);
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "tryCurve", .55f, .65f);
    check(std::abs(a.curve.control.y - .35f) < .01f, "Gallery curve");
    input.click("basicTab");
    input.click("tryToggle");
    check(ui.get("tryToggle").IsClassSet("chosen"), "Live toggle");
    input.click("tryInput");
    input.key(SDLK_SPACE);
    check(!a.state.playing, "Input stole space");
    input.click("fieldTab");
    {
        kit::PropertyView group;
        std::array<kit::PropertyView::Spec, 1> schema{{{"tn", -5, 5, 3, 1}}};
        group.reset(ui, schema);
        auto *number = group.find(&ui.input("tn"));
        check(number != nullptr, "Dynamic numeric binding");
        auto text = number->field.GetValue();
        kit::RangeSlider{*number}.set(1);
        check(number->read() == 5.f, "Slider upper endpoint");
        number->step = .5f;
        kit::AngleDial{-5, 5, *number}.move({1, .48f});
        check(number->read() == 2.5f, "Dial precision");
        number->field.SetValue(text);
        group.reset(ui, {});
        check(!group.find(&ui.input("tn")), "Dynamic unbind");
    }
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "tryRange", .7f);
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "tryRange", .7f);
    auto saved = ui.input("tn").GetValue();
    check(std::stof(saved) > 65 && std::stof(saved) < 75, "Range slider");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "tryDrag", .3f);
    input.mouse(SDL_EVENT_MOUSE_MOTION, "tryDrag", .7f);
    check(std::stof(ui.input("tn").GetValue()) > std::stof(saved), "Numeric drag");
    input.key(SDLK_ESCAPE);
    check(ui.input("tn").GetValue() == saved && !a.host.captured(), "Numeric cancel");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "tryDial", .5f, .1f);
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "tryDial", .5f, .1f);
    check(std::abs(std::stof(ui.input("tn").GetValue()) - 90) < 3, "Angle dial");
    ui.input("tn").SetValue("nan");
    input.click("tryApply");
    check(ui.input("tn").IsClassSet("invalid"), "Invalid number");
    ui.input("tn").SetValue("22");
    input.key(SDLK_UP);
    check(ui.input("tn").GetValue() == "23", "Shared numeric stepping");
    input.click("tryAsset");
    input.click("a2");
    check(a.assets.selected() == 2 && ctx.GetFocusElement() == &ui.get("tryAsset"), "Asset return");
    input.click("theme");
    input.click("style");
    input.click("lang");
    check(a.state.light && a.state.studio && !a.state.zh &&
              ui.get("groupTitle").GetInnerRML() == "Properties",
          "Live skin");
    for (int n = 1; n <= 6; ++n)
    {
        input.click("dpi");
        a.events();
        a.frame();
        float expected = n == 6 ? SDL_GetWindowDisplayScale(a.host.window()) : .75f + n * .25f;
        check(std::abs(ctx.GetDensityIndependentPixelRatio() - expected) < .01f, "DPI preview");
        check(ui.get("tryApply").GetAbsoluteTop() + ui.get("tryApply").GetOffsetHeight() <=
                  ctx.GetDimensions().y,
              "DPI overflow");
        check(ui.input("tn").GetValue() == "23", "Draft lost");
        input.click("tryApply");
        check(ui.get("feedback").GetInnerRML().find("23") != std::string::npos, "DPI hit test");
    }
    input.click("layoutTab");
    input.click("curveTab");
    check(a.tracks.index() == 1 && ui.canvas("curve").IsVisible() && !ui.canvas("time").IsVisible(),
          "Track tab");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "horizontal");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "center", .5f, .55f);
    a.frame();
    check(a.state.lower > 175 && !a.host.captured(), "Vertical split");
    input.click("dock");
    input.click("asset");
    input.key(SDLK_ESCAPE);
    a.frame();
    check(a.state.dock.edge == kit::Edge::Left && !a.router.modal(), "Docked picker");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "grip");
    input.mouse(SDL_EVENT_MOUSE_MOTION, "workspace", .9f);
    a.frame();
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "workspace", .9f);
    check(a.state.dock.edge == kit::Edge::Right && !a.host.captured(), "Drag to dock");
    input.click("menu");
    input.click("kitMenu0_2");
    check(a.state.lower == 158 && a.state.dock.edge == kit::Edge::Right, "Nested layout reset");
    std::cout << "PASS 140 state samples, live controls, DPI, tabs, both splitters, popup return and layout "
                 "reset\n";
}
void interactions(Showcase &a)
{
    Input input{a};
    auto &ui = a.ui;
    a.frame();
    auto layouts = ui.layouts;
    a.frame();
    check(layouts == ui.layouts, "Redundant relayout");
    input.click("theme");
    input.click("lang");
    check(a.state.light && !a.state.zh, "Theme / language");
    input.click("menu");
    check(a.router.modal(), "Menu opened");
    input.key(SDLK_ESCAPE);
    a.frame();
    check(!a.router.modal() && a.host.context().GetFocusElement() == &ui.get("menu"), "Menu focus");
    input.click("reset");
    input.click("theme");
    check(!a.router.modal() && a.state.light, "Dialog click leaked");
    input.click("dock");
    check(a.state.dock.edge == kit::Edge::Left, "Dock edge");
    auto before = a.state.dock.width;
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "split");
    input.mouse(SDL_EVENT_MOUSE_MOTION, "workspace", .49f);
    input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "workspace", .49f);
    a.frame();
    check(!a.host.captured() && a.state.dock.width != before, "Splitter capture");
    input.click("menu");
    input.click("kitMenu0_2");
    check(a.state.dock.edge == kit::Edge::Right, "Layout reset");
    ui.input("x").SetValue("0.25");
    for (auto value : {"nan", "2.0x", "1e90", "-3", ""})
    {
        ui.input("scale").SetValue(value);
        input.click("apply");
        check(a.state.offset[0] == 0 && ui.input("scale").IsClassSet("invalid"),
              "Invalid partial vector commit");
    }
    ui.input("scale").SetValue("1.25");
    input.key(SDLK_UP);
    input.click("apply");
    check(a.state.offset[0] == .25f && std::abs(a.state.scale - 1.3f) < .001f, "Numeric step / commit");
    input.click("reset");
    input.click("confirm");
    check(a.state.offset[0] == 0 && a.state.scale == 1, "Dialog reset");
    input.click("asset");
    input.key(SDLK_DOWN);
    input.key(SDLK_RETURN);
    a.frame();
    check(a.assets.selected() == 1 && !a.router.modal(), "Asset keyboard");
    ui.input("name").SetValue("Rebuilt");
    input.click("apply");
    input.key(SDLK_F5);
    a.frame();
    check(a.state.material == 1 && a.state.name == "Rebuilt", "Reload state");
    input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "time");
    input.mouse(SDL_EVENT_MOUSE_MOTION, "time", 1.4f);
    check(a.host.captured() && a.state.phase == 1, "Timeline capture");
    SDL_Event e{};
    e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    a.router.dispatch(e);
    check(!a.host.captured(), "Focus loss");
    for (float ratio : {1.f, 1.25f, 1.5f, 2.f})
    {
        auto &ctx = a.host.context();
        ctx.SetDimensions({int(1240 * ratio), int(780 * ratio)});
        ctx.SetDensityIndependentPixelRatio(ratio);
        ui.update();
        check(std::abs(ui.get("header").GetClientHeight() - 60 * ratio) < 2, "DPI layout");
    }
    a.host.resize();
    a.ui.invalidate();
    a.frame();
    std::cout << "PASS theme, locale, docking, splitter, popup, keyboard, invalid input, vector, RCSS "
                 "reload, DPI layout\n";
}
void galleryBenchmark(Showcase &a)
{
    a.action("galleryTab");
    a.action("desktopTab");
    a.frame();
    auto &area = a.ui.get("itemArea");
    auto &search = a.ui.input("itemSearch");
    const auto center = (area.GetAbsoluteOffset() + kit::Point{area.GetClientWidth(), area.GetClientHeight()} * .5f)
                        / SDL_GetWindowPixelDensity(a.host.window());
    std::cout << "operation,p50_ms,p95_ms,p99_ms,peak_labels,private_start,private_end\n";
    auto sample = [&](const char *operation, auto action) {
        std::array<double, 300> ms{};
        int labels = 0;
        const auto before = privateBytes();
        for (int i = -15; i < int(ms.size()); ++i)
        {
            a.events();
            check(!a.quit && !a.restart, "Benchmark interrupted");
            const auto start = SDL_GetTicksNS();
            action(i + 15);
            check(a.frame(), "Benchmark window minimized");
            const auto elapsed = SDL_GetTicksNS() - start;
            if (i >= 0)
                ms[i] = elapsed / 1e6;
            labels = std::max(labels, area.GetNumChildren());
        }
        std::ranges::sort(ms);
        std::cout << operation << ',' << ms[149] << ',' << ms[284] << ',' << ms[296] << ','
                  << labels << ',' << before << ',' << privateBytes() << '\n';
    };
    sample("scroll", [&](int i) {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_WHEEL;
        event.wheel.mouse_x = center.x;
        event.wheel.mouse_y = center.y;
        event.wheel.y = i % 100 < 50 ? -1.f : 1.f;
        a.router.dispatch(event);
    });
    sample("filter", [&](int i) { search.SetValue(i % 2 ? "orchid" : ""); });
    search.SetValue("");
    sample("menu", [&](int i) {
        if (i % 2)
            a.router.dismiss();
        else
            a.router.menus.open("demoView");
    });
    a.router.dismiss();
}

void benchmark(Showcase &a, int seconds)
{
    Input input{a};
    auto device = a.host.device();
    std::cout << "static_bytes=" << a.scene.gpu->staticBytes()
              << " uniform_bytes_per_batch=" << sizeof(mesh::Pose) << '\n';
    auto measure = [&](int grid, int rows, int duration) {
        a.grid = grid;
        a.bind(rows);
        a.state.ghost = true;
        for (int i = 0; i < 60; i++)
        {
            a.events();
            a.frame();
        }
        mesh::require(SDL_WaitForGPUIdle(device));
        auto startMemory = privateBytes(), peak = startMemory;
        std::vector<double> times;
        times.reserve(duration ? duration * 65 : 600);
        auto begin = SDL_GetTicksNS();
        int i = 0, captures = 0, interrupted = 0;
        do
        {
            auto t = SDL_GetTicksNS();
            bool released = false;
            SDL_Event event;
            while (SDL_PollEvent(&event))
            {
                bool held = a.host.captured();
                a.router.dispatch(event);
                if (held && !a.host.captured())
                {
                    std::cout << "capture cancelled frame=" << i << " event=" << event.type << std::endl;
                    check(event.type == SDL_EVENT_WINDOW_FOCUS_LOST ||
                              event.type == SDL_EVENT_MOUSE_BUTTON_UP ||
                              event.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED ||
                              event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED,
                          "Unexplained capture cancellation");
                    released = true;
                    ++interrupted;
                }
            }
            check(!a.quit && !a.restart, "Window interrupted");
            a.tree.scroll(i % 200 < 100 ? 73 : -73);
            if (i % 120 == 0 || (released && i % 120 < 100))
            {
                input.mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, "time");
                ++captures;
            }
            if (i % 120 < 100)
            {
                if (!a.host.captured())
                {
                    std::cerr << "frame=" << i << " modal=" << a.router.modal()
                              << " time x=" << a.ui.get("time").GetAbsoluteOffset().x << '\n';
                    throw std::runtime_error("Lost capture");
                }
                input.mouse(SDL_EVENT_MOUSE_MOTION, "time", (i % 100) / 100.f);
            }
            if (i % 120 == 100)
            {
                input.mouse(SDL_EVENT_MOUSE_BUTTON_UP, "time", .99f);
                check(!a.host.captured(), "Retained capture after release");
            }
            if (duration && i % 300 == 110)
            {
                a.action("theme");
                a.action("lang");
                a.action("dock");
            }
            check(a.frame(), "Skipped frame");
            auto elapsed = SDL_GetTicksNS() - t;
            times.push_back(double(elapsed) / 1e6);
            if (i % 120 == 0)
                peak = std::max(peak, privateBytes());
            if (duration && elapsed < 16666667)
                SDL_DelayPrecise(16666667 - elapsed);
            ++i;
        } while (duration ? SDL_GetTicksNS() - begin < Uint64(duration) * 1000000000ull : i < 600);
        a.host.cancel();
        mesh::require(SDL_WaitForGPUIdle(device));
        auto elapsed = double(SDL_GetTicksNS() - begin) / 1e9;
        std::sort(times.begin(), times.end());
        auto quantile = [&](double p) { return times[size_t(std::ceil(times.size() * p)) - 1]; };
        std::cout << "rows=" << rows << " instances=" << grid * grid
                  << " triangles=" << a.scene.count / 3 * grid * grid * 2 << " frames=" << i
                  << " seconds=" << elapsed << " captures=" << captures << " interrupted=" << interrupted
                  << " p50=" << quantile(.5) << " p95=" << quantile(.95) << " p99=" << quantile(.99)
                  << " max=" << times.back() << " over16="
                  << std::count_if(times.begin(), times.end(), [](auto t) { return t > 1000. / 60; })
                  << " private_start=" << startMemory << " sampled_peak=" << peak
                  << " private_end=" << privateBytes() << std::endl;
    };
    if (seconds)
        measure(3, 10000, seconds);
    else
    {
        measure(1, 1000, 0);
        measure(4, 10000, 0);
        measure(10, 100000, 0);
    }
}

void qualityReview(Showcase &app, bool capture)
{
    Input input{app};
    auto &ui = app.ui;
    auto snapshot = [&](const char *name) {
        check(app.frame() && app.frame(capture ? name : nullptr), name);
    };
    snapshot("quality-layout.png");
    {
        kit::MenuBar plain(*ui.get("menu").GetOwnerDocument());
        plain.context({}, {{"save", "Long menu caption for the shortcut layout", SDLK_PRINTSCREEN, true}}, {});
        auto &entry = ui.get("kitMenu0_0");
        Rml::ElementList captions, hints;
        entry.GetElementsByClassName(captions, "kitCaption");
        entry.GetElementsByClassName(hints, "kitHint");
        check(captions.size() == 1 && hints.size() == 1 && hints.front()->GetOffsetWidth() > 0 &&
              captions.front()->GetAbsoluteOffset().x + captions.front()->GetOffsetWidth() <=
                  hints.front()->GetAbsoluteOffset().x, "shortcut overlaps menu caption");
    }
    input.click("menu");
    snapshot("quality-menu.png");
    input.click("kitMenu0_4");
    check(app.router.modal() && ui.input("formValue0").IsVisible(true), "menu opens prompt");
    ui.input("formValue0").SetValue("Evening");
    input.click("formApply");
    check(app.state.name == "Evening" && ui.input("name").GetValue() == "Evening" &&
          ui.get("title").GetInnerRML() == "Evening", "rename did not reach playground");
    app.action("form0");
    check(ui.input("formValue0").GetValue() == "Evening", "rename draft out of sync");
    ui.input("formValue0").SetValue("Discard");
    input.key(SDLK_ESCAPE);
    check(app.state.name == "Evening", "cancel applied rename");
    app.action("galleryTab");
    snapshot("quality-gallery.png");
    for (int kind = 0; kind < 4; ++kind)
    {
        app.action("form" + std::to_string(kind));
        snapshot(std::array{"quality-name.png", "quality-numeric.png", "quality-preview.png", "quality-batch.png"}[kind]);
        if (kind == 3)
        {
            auto &last = ui.input("formValue95");
            check(last.GetOffsetWidth() > .35f * ui.get("formBody").GetOffsetWidth(), "batch field width");
            last.SetValue("900");
            input.click("formApply");
            check(app.host.context().GetFocusElement() == &ui.input("formValue95"), "first error");
            snapshot("quality-error.png");
        }
        input.key(SDLK_ESCAPE);
        check(!app.router.modal(), "return from form");
    }
    input.key(SDLK_K, SDL_Keymod(SDL_KMOD_CTRL | SDL_KMOD_SHIFT));
    check(ui.get("laneLayer").IsVisible(true), "chord opens lanes");
    input.key(SDLK_RIGHT);
    input.key(SDLK_DOWN, SDL_KMOD_CTRL);
    input.click("laneMore");
    snapshot("quality-lanes.png");
    input.click("laneFit");
    auto &seconds = ui.input("laneSeconds");
    auto checkBoundary = [&](const char *time, SDL_Keycode outward, SDL_Keycode inward, const char *nearest) {
        seconds.SetValue(time);
        input.click("laneSeek");
        auto &rows = ui.canvas("laneRows");
        check(rows.Focus(true), "focus timeline rows");
        const auto status = ui.get("laneStatus").GetInnerRML();
        input.key(outward);
        check(seconds.GetValue() == time && ui.get("laneStatus").GetInnerRML() == status &&
              app.host.context().GetFocusElement() == &rows, "outward arrow changed timeline state");
        input.key(inward);
        check(seconds.GetValue() == nearest, "inward arrow missed boundary key");
    };
    checkBoundary("1", SDLK_RIGHT, SDLK_LEFT, "0.86");
    checkBoundary("0", SDLK_LEFT, SDLK_RIGHT, "0.18");
    input.click("laneDone");
    check(!app.router.modal(), "close lanes");
    app.action("theme");
    app.action("lang");
    app.action("freeze");
    snapshot("quality-items.png");
    auto ids = app.catalog->browser.selection.ids;
    input.right("itemArea");
    check(app.router.modal() && app.catalog->browser.selection.ids == ids, "context keeps prior selection");
    input.key(SDLK_ESCAPE);
    app.action("jump");
    input.key(SDLK_END);
    input.key(SDLK_RETURN);
    check(app.frame() && app.catalog->browser.selection.ids == ids, "reveal without selecting");
    check(ui.get("itemArea").GetInnerRML().find("9999") != std::string::npos, "destination rendered");
    app.state.selected = 21;
    app.action("density");
    check(app.frame() && app.tree.rowHeight == 36 &&
          app.tree.first() <= 21 && 21 < app.tree.first() + app.tree.visible(), "density switch");
    app.action("drawer");
    snapshot("quality-drawer.png");
    check(ui.get("itemArea").IsVisible(true) && !app.state.gallery, "drawer reuses browser");
    input.key(SDLK_ESCAPE);
    check(app.frame() && !ui.get("itemArea").IsVisible(true), "drawer closed");
    app.action("mixed");
    check(app.frame() && ui.input("formValue0").GetValue().empty(), "mixed without a fabricated value");
    ui.input("formValue0").SetValue("bad");
    input.click("formApply");
    check(ui.input("formValue0").IsClassSet("invalid"), "invalid mixed");
    ui.input("formValue0").SetValue("");
    check(app.frame() && !ui.input("formValue0").IsClassSet("invalid"), "empty restores mixed");
    input.click("formApply");
    app.action("mixed");
    check(ui.input("formValue0").GetValue().empty(), "untouched mixed stays mixed");
    ui.input("formValue0").SetValue("0.1234567890123");
    input.click("formApply");
    app.action("mixed");
    check(ui.input("formValue0").GetValue() == "0.1234567890123", "mixed exact edit persisted");
    input.key(SDLK_ESCAPE);
    app.action("dpi");
    app.action("dpi");
    app.action("form3");
    snapshot("quality-light.png");
    input.key(SDLK_ESCAPE);
    for (int i = 0; i < 20; ++i)
    {
        app.action("form0");
        input.key(SDLK_ESCAPE);
        check(!app.router.modal(), "repeat modal close");
    }
    std::cout << "PASS forms, error focus, lanes, frozen context, reveal, density, reopen\n";
}
