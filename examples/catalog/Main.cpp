#include <kit/ItemView.hpp>
#include <kit/Router.hpp>
#include <algorithm>
#include <cmath>
#include <format>
#include <iostream>

namespace
{
using namespace kit;
struct Clip
{
    std::string name;
    int collection, seconds;
    float gain = 0;
};

// Deterministic illustrative samples, no audio device or files required.
void waveform(Canvas &canvas, Point origin, Point size, int id, float gain, Color color)
{
    const float amplitude = std::pow(10.f, gain / 20);
    const int bars = std::max(5, int(size.x / 4));
    for (int i = 0; i < bars; ++i)
    {
        const float wave = std::abs(std::sin(i * .47f + id) * std::cos(i * .13f + id * .81f));
        const float h = std::max(1.f, size.y * std::min(.93f, (.09f + wave * .76f) * amplitude));
        canvas.rect(origin.x + i * size.x / bars, origin.y + (size.y - h) / 2, size.x / bars * .63f, h, color);
    }
}
}

int main(int argc, char **argv)
try
{
    Host host("Field Notes / InlayKit", argc > 1 ? argv[1] : "auto", false, {1180, 730});
    auto &doc = host.loadDocument("Catalog.rml");
    View ui(doc);
    std::vector<Row> folders{{"All recordings", 0}, {"Coast", 1}, {"Forest", 1}, {"City", 1}};
    std::vector<Clip> clips;
    constexpr const char *names[]{"Tide", "Canopy", "Tram", "Harbor", "Rain", "Market"};
    for (int i = 0; i < 96; ++i)
        clips.push_back({std::format("{} {:02}", names[i % 6], i / 6 + 1), i % 3 + 1, 8 + i * 13 % 167});
    Tree tree(ui.canvas("folders"));
    tree.bind(folders);
    ItemView browser(ui.canvas("clips"));
    browser.mode = ItemView::Details;
    NumericInput gain{ui.input("gain"), -24, 12, .5f, 1};
    PropertyView properties;
    properties.bind(gain);
    int folder = 0, current = 0, dpi = 0;
    bool light = true, running = true;
    Router router(host, doc);
    router.close = [&] { running = false; };
    router.items = &browser;
    router.properties = &properties;
    router.slider(ui.canvas("slider"), gain);
    router.label(ui.get("gainTitle"), gain);
    auto select = [&](int id) {
        current = id;
        gain.resetValue = 0.f;
        gain.set(clips[id].gain);
        ui.text("clip", clips[id].name);
        ui.text("meta", std::format("WAV    /    48 kHz    /    {} s", clips[id].seconds));
    };
    auto browse = [&](int index) {
        folder = index;
        std::vector<Item> items;
        for (int i = 0; i < int(clips.size()); ++i)
            if (folder == 0 || clips[i].collection == folder)
                items.push_back({i, clips[i].name, std::format("{} s", clips[i].seconds)});
        const int id = items.front().id;
        browser.bind(std::move(items));
        browser.selection = {{id}, id, id};
        select(id);
    };
    router.tree(ui.canvas("folders"), tree, browse);
    browser.activate = select;
    browser.thumbnail = [&](Canvas &c, int id, Point pos, Point size) {
        waveform(c, pos, size, id, clips[id].gain, ui.colors.accent);
    };
    router.commit = [&](NumericInput &n) {
        if (auto value = n.read())
            clips[current].gain = *value;
    };
    ui.canvas("folders").paint = [&](Canvas &) { tree.paint(ui.colors); };
    ui.canvas("slider").paint = [&](Canvas &c) { RangeSlider{gain}.paint(c, ui.colors); };
    ui.canvas("wave").paint = [&](Canvas &c) {
        waveform(c, {}, c.size(), current, gain.read().value_or(clips[current].gain), ui.colors.accent);
    };
    router.press = [&](Canvas &c, Point p) {
        if (c.GetId() == "slider")
            router.slide(c, p, {gain});
        if (c.GetId() == "folders")
            if (int row = tree.press(p - c.GetAbsoluteOffset()); row >= 0)
                browse(row);
    };
    auto appearance = [&] {
        Theme theme(light);
        theme.metrics.radius = 7;
        if (light)
        {
            theme.colors.base = {231, 235, 227};
            theme.colors.panel = {253, 253, 248};
            theme.colors.chrome = {245, 248, 238};
            theme.colors.accent = {18, 106, 78};
            theme.colors.selected = {199, 231, 211};
            theme.colors.section = {237, 243, 233};
        }
        ui.theme(theme);
        router.chinese = ui.chinese;
        ui.label("view", "View", "视图");
        ui.input("query").SetAttribute("placeholder", ui.chinese ? "搜索录音" : "Search recordings");
        ui.label("foldersTitle", "Collections", "录音集");
        ui.label("clipTitle", "Clip settings", "片段设置");
        ui.label("gainTitle", "Gain (dB)", "增益 (dB)");
        ui.label("hint", "Filter by name. Drag the slider to change the illustrated waveform.",
                 "输入名称筛选。拖动滑杆可改变示意波形。");
        ui.label("mode", "Display", "显示方式");
        ui.label("reset", "Reset gain", "重置增益");
        ui.label("language", "中文", "English");
        ui.label("theme", light ? "Dark" : "Light", light ? "深色" : "浅色");
        ui.text("density", dpi ? std::format("DPI · {}%", 100 + dpi * 25) : "DPI · Auto");
    };
    router.menus.buttons = {"view"};
    router.menus.build = [&](const auto &) -> Menu {
        return {{"mode", ui.chinese ? "显示方式" : "Display options"},
                {"theme", ui.chinese ? "浅色" : "Light theme", 0, false, true, Action::Check, light},
                {"density", "DPI"}, {}, {"search", ui.chinese ? "搜索" : "Search", SDLK_F, true}};
    };
    router.command = [&](const std::string &id) {
        if (id == "search")
            ui.input("query").Focus();
        else if (id == "mode")
            browser.menu(router, ui.get("mode"));
        else if (id == "reset")
        {
            clips[current].gain = 0;
            gain.set(0);
        }
        else
        {
            if (id == "theme")
                light = !light;
            else if (id == "language")
                ui.chinese = !ui.chinese;
            else if (id == "density")
            {
                dpi = (dpi + 1) % 3;
                host.previewDpi(dpi ? 1.f + dpi * .25f : 0.f);
            }
            else
                return;
            appearance();
        }
    };
    appearance();
    browse(0);
    while (running)
    {
        SDL_Event e;
        while (SDL_PollEvent(&e))
        {
            router.dispatch(e);
            if (browser.selection.current >= 0 && current != browser.selection.current)
                select(browser.selection.current);
        }
        ui.update();
        ui.updateTree(tree, folder);
        browser.update(ui.colors, ui.input("query").GetValue(), ui.chinese);
        ui.text("summary", browser.summary());
        if (host.begin())
            host.end();
        else
            SDL_Delay(30);
    }
    host.cancel();
    return 0;
}
catch (const std::exception &error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
