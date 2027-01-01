#include "Showcase.hpp"
#include "Gallery.hpp"
#include "Forms.hpp"
#include "LaneDemo.hpp"
#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

using namespace kit;
Showcase::Showcase(Host &h, Settings &s)
    : host(h), state(s), ui(h.loadDocument("Showcase.rml")), scene(h), tree(ui.canvas("tree")),
      dialog(ui.get("reset"), ui.get("shade"), {&ui.get("cancel"), &ui.get("confirm")}),
      assets(ui.get("asset"), ui.canvas("sample"), ui.get("assets"),
             {{&ui.get("a0"), &ui.canvas("c0"), scene.swatches[0]},
              {&ui.get("a1"), &ui.canvas("c1"), scene.swatches[1]},
              {&ui.get("a2"), &ui.canvas("c2"), scene.swatches[2]}},
             false),
      scale{ui.input("scale"), .25f, 2.f, .05f}, angle{ui.input("angle"), -180, 180, 5},
      position{{NumericInput{ui.input("x"), -.7f, .7f, .05f}, NumericInput{ui.input("y"), -.7f, .7f, .05f},
                NumericInput{ui.input("z"), -.15f, .15f, .01f}}},
      pages({{&ui.get("layoutTab"), &ui.get("playground")}, {&ui.get("galleryTab"), &ui.get("gallery")}}),
      tracks({{&ui.get("timeTab"), &ui.get("time")}, {&ui.get("curveTab"), &ui.get("curve")}}),
      catalog(std::make_unique<Gallery>(*this)), router(h, *ui.get("panel").GetOwnerDocument())
{
    pages.select(state.gallery ? "galleryTab" : "layoutTab");
    router.tabs = {&pages, &tracks, &catalog->categories, &catalog->exampleTabs};
    if (state.dpi)
        host.previewDpi(state.previewScale());
    properties.bind(scale);
    properties.bind(angle);
    properties.bind(position);
    router.properties = state.gallery ? &catalog->properties : &properties;
    router.command = [this](auto &id) { action(id); };
    forms = std::make_unique<Forms>(host, router, ui, state.name);
    lanes = std::make_unique<LaneDemo>(host, router, ui);
    router.menus.decorate([this](const Action &a) {
        MenuAppearance style;
        if (a.id == "save")
            style.disabledReason = state.zh ? "只读示例" : "Read-only demo";
        if (a.id == "reset" || a.id == "defaults")
            style.danger = true;
        if (a.id == "lanes")
        {
            style.icon = "\uE768";
            style.shift = true;
        }
        if (a.id == "jump")
            style.icon = "\uE721";
        if (a.id == "form0")
            style.icon = "\uE70F";
        return style;
    });
    router.menus.buttons = {"demoFile", "demoEdit", "demoView", "menu"};
    router.menus.build = [this](auto &id) -> Menu {
        bool z = state.zh;
        if (id == "demoFile")
            return {{"layoutTab", z ? "布局实验室" : "Open playground"},
                    {},
                    {"reset", z ? "重置预览…" : "Reset preview…"},
                    {"save", z ? "保存" : "Save", SDLK_S, true, false}};
        if (id == "demoEdit")
            return {{"findAssets", z ? "查找资源" : "Find assets", SDLK_F, true},
                    {"viewMode", z ? "显示方式…" : "View mode…"}};
        if (id == "demoView")
            return {{"ghost", z ? "透明外壳" : "Shell", 0, false, true, Action::Check, state.ghost},
                    {},
                    {"appearance",
                     z ? "外观" : "Appearance",
                     0,
                     false,
                     true,
                     Action::Plain,
                     false,
                     {{"themeChoice",
                       z ? "主题" : "Theme",
                       0,
                       false,
                       true,
                       Action::Plain,
                       false,
                       {{"dark", z ? "深色" : "Dark", 0, false, true, Action::Radio, !state.light},
                        {"light", z ? "浅色" : "Light", 0, false, true, Action::Radio, state.light}}},
                      {"lang", z ? "English" : "简体中文"}}},
                    {"dpi", z ? "切换 DPI" : "Cycle DPI"}};
        return {{"reload", z ? "重载样式" : "Reload RCSS", SDLK_F5},
                {"rebuild", z ? "重建设备" : "Rebuild device", SDLK_F8},
                {"defaults", z ? "恢复面板布局" : "Restore layout"},
                {"", z ? "编辑示例" : "Editing examples", 0, false, true, Action::Heading},
                {"form0", z ? "重命名片段…" : "Rename take…"},
                {"form1", z ? "播放参数…" : "Playback parameters…"},
                {"form2", z ? "预览时长…" : "Preview timing…"},
                {"form3", z ? "批量核对…" : "Review batch…"},
                {"lanes", z ? "多轨关键帧…" : "Track keys…", SDLK_K, true},
                {"density", z ? "宽松树行" : "Roomy tree rows", 0, false, true, Action::Check, tree.rowHeight > 26},
                {"freeze", z ? "右键保留选择" : "Keep selection", 0, false, true, Action::Check, catalog->freeze},
                {"jump", z ? "定位资源…" : "Locate asset…"},
                {"drawer", z ? "资源抽屉" : "Asset drawer", 0, false, true, Action::Check, drawerHome != nullptr},
                {"mixed", z ? "批量编辑延迟…" : "Edit delays…"}};
    };
    router.tree(ui.canvas("tree"), tree, [this](int i) { selectRow(i); });
    tree.decorate = [this](Canvas &c, int i, float y, float height) {
        if (i != state.selected && extraRows.contains(i))
            c.rect(0, y, c.size().x, height, ui.colors.selected);
    };
    router.label(ui.get("scaleTitle"), scale);
    router.label(ui.get("angleTitle"), angle);
    catalog->connect();
    router.close = [this] { quit = true; };
    router.press = [this](Canvas &c, Point p) { press(c, p); };
    router.shortcut = [this](SDL_Keycode key) {
        action(key == SDLK_F5 ? "reload" : key == SDLK_F8 ? "rebuild" : "play");
    };
    router.scroll = [this](Canvas &c, float step) {
        if (c.GetId() == "tryTree")
            catalog->scroll(step);
        if (c.GetId() == "tree")
            tree.scroll(-int(std::round(3 * step)));
        if (c.GetId() == "preview" || c.GetId() == "tryViewport")
        {
            state.scale = std::clamp(state.scale * std::exp(step * .1f), scale.minimum, scale.maximum);
            scale.set(state.scale);
        }
    };
    ui.canvas("mark").paint = [this](Canvas &c) {
        float r = c.size().x / 4;
        for (auto p : {Point{1, 1}, Point{3, 1}, Point{1, 3}, Point{3, 3}})
            c.diamond(p * r, r * .94f, p.x + p.y == 6 ? ui.colors.cursor : ui.colors.accent);
    };
    ui.canvas("tree").paint = [this](Canvas &) { tree.paint(ui.colors); };
    ui.canvas("grip").paint = [this](Canvas &c) {
        float unit = c.size().y / 21;
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 3; ++j)
                c.rect((3 + i * 2.5f) * unit, (7 + j * 3) * unit, unit, unit, ui.colors.muted);
    };
    ui.canvas("preview").paint = [this](Canvas &c) { paintPreview(c); };
    ui.canvas("curve").paint = [this](Canvas &c) { curve.paint(c, ui.colors, state.phase); };
    ui.canvas("time").paint = [this](Canvas &c) {
        constexpr float keys[]{0, .25f, .5f, .75f, 1};
        Timeline{state.phase}.paint(c, ui.colors, keys);
    };
    bind(state.rows);
    ui.text("driver", host.driver() + "    /    SDL_GPU");
    sync();
    last = SDL_GetTicksNS();
}
Showcase::~Showcase() = default;
void Showcase::paintPreview(Canvas &c)
{
    auto size = c.size();
    float side = std::min(size.x, size.y);
    for (float x = 22; x < size.x; x += 32)
        for (float y = 18; y < size.y; y += 32)
            c.rect(x, y, 2, 2, ui.colors.grid);
#ifdef KIT_PATTERN_PREVIEW
    const Point center = size * .5f + Point{state.offset[0], state.offset[1]} * side * .5f;
    const float phase = curve.sample(state.phase) * 360.f + state.angle;
    const float radius = side * state.scale * (.18f + state.offset[2] * .35f);
    if (state.ghost)
        c.sprite(scene.target.texture, center, Point(radius * 4.1f), -phase, .24f);
    for (int i = 0; i < 9; ++i)
    {
        const float angle = phase + 40.f * i;
        const float a = angle * .017453293f;
        c.sprite(scene.swatches[state.material], center + Point{std::cos(a), std::sin(a)} * radius,
                 Point{radius * 1.7f, radius * .56f}, angle + 48.f, .85f);
    }
#else
    c.image(scene.target.texture, (size - Point(side)) * .5f, Point(side));
#endif
}
void Showcase::bind(int count)
{
    rows.clear();
    rows.reserve(count);
    for (int i = 0; i < count; ++i)
        rows.push_back({std::format("{} {:05}", i % 8 ? "Part" : "Group", i + 1), i % 8 ? 1 : 0});
    state.rows = count;
    state.selected = std::min(state.selected, count - 1);
    extraRows.clear();
    tree.bind(rows);
    ui.text("count", std::to_string(count));
}
void Showcase::localize()
{
    router.chinese = state.zh;
    auto tr = [&](auto id, auto cn, auto en) { ui.text(id, state.zh ? cn : en); };
    tr("galleryTab", "组件图鉴", "Gallery");
    tr("layoutTab", "布局实验室", "Playground");
    tr("timeTab", "时间轴", "Timeline");
    tr("curveTab", "曲线", "Curve");
    tr("style", state.studio ? "样式 · 暖橙" : "样式 · 青绿", state.studio ? "Amber" : "Lagoon");
    ui.text("dpi", state.dpi ? std::format("DPI {}%", 75 + 25 * state.dpi) : "DPI Auto");
    tr("menu", "视图  ▼", "View  ▼");
    tr("dock", state.dock.edge == Edge::Right ? "停靠到左侧" : "停靠到右侧",
       state.dock.edge == Edge::Right ? "Dock left" : "Dock right");
    tr("lang", "English", "简体中文");
    tr("theme", state.light ? "深色" : "浅色", state.light ? "Dark" : "Light");
    tr("closeDrawer", "收起", "Close");
    tr("hierarchy", "层级示例", "Hierarchy");
    tr("size", "切换数据规模", "Change row count");
    tr("props", "属性", "Properties");
    tr("nameTitle", "名称", "Name");
    tr("posTitle", "位置   X   /   Y   /   Z", "Position   X   /   Y   /   Z");
    tr("scaleTitle", "缩放", "Scale");
    tr("angleTitle", "旋转角度", "Angle (°)");
    tr("materialTitle", "材质", "Material");
    tr("ghost", state.ghost ? "透明外壳   开" : "透明外壳   关", state.ghost ? "Shell   on" : "Shell   off");
    tr("apply", "应用", "Apply");
    tr("reset", "重置", "Reset");
    tr("question", "重置预览参数？", "Reset preview?");
    tr("detail", "将恢复初始材质、位置和角度。", "Restore the original material and transform.");
    tr("cancel", "取消", "Cancel");
    tr("confirm", "确认重置", "Reset");
    tr("play", state.playing ? "暂停" : "播放", state.playing ? "Pause" : "Play");
    tr("hint", "拖动旋转   /   滚轮缩放", "Drag to rotate   /   Scroll to zoom");
    tr("message", "方向键微调数值", "Arrow keys adjust values");
    ui.theme(state.light);
    ui.style(state.studio ? "studio" : "");
    if (state.studio)
    {
        ui.colors.accent = ui.colors.altAccent;
        ui.colors.selected = ui.colors.altSelected;
    }
    if (state.gallery || drawerHome)
        catalog->localize();
    ui.invalidate();
}
void Showcase::sync()
{
    scale.set(state.scale);
    angle.set(state.angle);
    position.set(state.offset);
    ui.input("name").SetValue(state.name);
    assets.select(state.material);
    ui.theme(state.light);
    localize();
}
float Showcase::width() const
{
    auto &ctx = host.context();
    return ctx.GetDimensions().x / ctx.GetDensityIndependentPixelRatio() - 206;
}
void Showcase::layout()
{
    state.dock.layout(ui.get("panel"), ui.get("split"), ui.get("center"), width());
    float h = host.context().GetDimensions().y / host.context().GetDensityIndependentPixelRatio();
    auto lower = std::clamp(state.lower, 112.f, std::max(112.f, h - 318));
    ui.get("strip").SetProperty("height", std::format("{}dp", lower));
    ui.get("horizontal").SetProperty("bottom", std::format("{}dp", lower));
    ui.get("stage").SetProperty("bottom", std::format("{}dp", lower + 5));
    if (state.gallery)
        catalog->layout();
    float left = 222 + (state.dock.edge == Edge::Right ? width() - state.dock.width : 0);
    if (state.gallery)
        left = width() * .56f + 155;
    ui.get("choices").SetProperty("left", std::format("{:.1f}dp", left));
    ui.get("choices").SetProperty("top", state.gallery ? (h <= 720 ? "297dp" : "393dp") : "410dp");
}
void Showcase::action(const std::string &id)
{
    if (forms->action(id) || lanes->action(id))
        return;
    if (id.size() == 5 && id.starts_with("form") && id[4] >= '0' && id[4] <= '3')
        return forms->open(id[4] - '0');
    if (id == "mixed")
        return forms->open(1, true);
    if (id == "drawer" || id == "closeDrawer")
    {
        host.cancel();
        auto &panel = ui.get("desktopPage");
        if (drawerHome)
        {
            drawerHome->AppendChild(panel.GetParentNode()->RemoveChild(&panel));
            drawerHome = nullptr;
            panel.SetClass("drawer", false);
            ui.get("menu").Focus(true);
        }
        else
        {
            action("layoutTab");
            catalog->action("desktopTab");
            drawerHome = panel.GetParentNode();
            ui.get("playground").AppendChild(drawerHome->RemoveChild(&panel));
            panel.SetClass("drawer", true);
            panel.GetOwnerDocument()->UpdateDocument();
            ui.get("itemSearch").Focus(true);
        }
        return;
    }
    if (drawerHome && id == "galleryTab")
        action("drawer");
    if (drawerHome && id == "viewMode")
        return catalog->browser.menu(router, ui.get(id));
    if (id == "lanes")
        return lanes->open();
    if (id == "density")
    {
        action("layoutTab");
        tree.rowHeight = tree.rowHeight == 26 ? 36.f : 26.f;
        tree.indent = tree.rowHeight == 26 ? 10.f : 16.f;
        ui.update([this] { layout(); });
        ui.updateTree(tree, state.selected);
        tree.reveal(state.selected);
        return;
    }
    if (id == "freeze")
    {
        catalog->freeze = !catalog->freeze;
        action("galleryTab");
        action("desktopTab");
        return;
    }
    if (id == "jump")
    {
        Menu destinations;
        for (int i = 0; i < 100; ++i)
            destinations.push_back({std::to_string(i * 101), std::format("{} {:04}", state.zh ? "资源" : "Asset", i * 101)});
        router.menus.context(ui.get("menu").GetAbsoluteOffset(), std::move(destinations), [this](auto &target) {
            action("galleryTab");
            action("desktopTab");
            ui.input("itemSearch").SetValue("");
            ui.update([this] { layout(); });
            catalog->update();
            catalog->browser.revealId(std::stoi(target));
            ui.get("itemArea").Focus(true);
            ui.text("dropZone", (state.zh ? "已定位 #" : "Located #") + target);
        });
        return;
    }
    if (pages.select(id))
    {
        host.cancel();
        state.gallery = pages.index() == 1;
        router.properties = state.gallery ? &catalog->properties : &properties;
        localize();
        return;
    }
    if (tracks.select(id))
        return;
    if (state.gallery && catalog->action(id))
        return;
    if (id == "style")
        state.studio = !state.studio;
    if (id == "dpi")
    {
        state.dpi = (state.dpi + 1) % 6;
        host.previewDpi(state.previewScale());
    }
    if (id == "menu")
        return router.menus.open(id);
    if (id == "findAssets")
    {
        ui.input("itemSearch").Focus(true);
        ui.input("itemSearch").Select();
        return;
    }
    if (id == "dark" || id == "light")
        state.light = id == "light";
    if (id == "reset")
        return router.open(dialog);
    if (id == "asset")
        return router.open(assets.popup, assets.selected());
    if (assets.popup.contains(id))
    {
        assets.choose(id);
        return;
    }
    if (id == "cancel")
        return;
    if (id == "confirm")
    {
        state.offset = {};
        state.angle = 22;
        state.scale = 1;
        state.name = "Knot 01";
        state.material = 0;
        state.ghost = false;
        sync();
        return;
    }
    if (id == "apply")
    {
        const auto offset = position.read();
        const auto size = scale.read(), degrees = angle.read();
        if (!properties.validate() || !offset || !size || !degrees)
        {
            ui.text("message", state.zh ? "数值无效或超出范围" : "Invalid or out of range");
            return;
        }
        state.name = ui.input("name").GetValue();
        state.offset = *offset;
        state.scale = *size;
        state.angle = *degrees;
        state.material = assets.selected();
        ui.text("message", state.zh ? "已应用" : "Applied");
        return;
    }
    if (id == "size")
        bind(state.rows == 1000 ? 10000 : state.rows == 10000 ? 100000 : 1000);
    if (id == "theme")
    {
        state.light = !state.light;
        ui.theme(state.light);
    }
    if (id == "lang")
        state.zh = !state.zh;
    if (id == "dock")
        state.dock.edge = state.dock.edge == Edge::Right ? Edge::Left : Edge::Right;
    if (id == "defaults")
    {
        state.dock = {};
        state.lower = 158;
    }
    if (id == "play")
        state.playing = !state.playing;
    if (id == "ghost")
        state.ghost = !state.ghost;
    if (id == "reload")
        ui.reload();
    if (id == "rebuild")
        restart = true;
    localize();
}
void Showcase::selectRow(int index)
{
    if (SDL_GetModState() & SDL_KMOD_CTRL)
    {
        extraRows.insert(state.selected);
        extraRows.erase(index);
    }
    else
        extraRows.clear();
    state.selected = index;
}
void Showcase::press(Canvas &c, Point screen)
{
    if (state.gallery)
        catalog->press(c, screen);
    Point start = c.relative(screen);
    if (c.GetId() == "tree")
    {
        int index = tree.press(screen - c.GetAbsoluteOffset());
        if (index >= 0)
            selectRow(index);
    }
    if (c.GetId() == "time" || c.GetId() == "tryTime")
    {
        state.playing = false;
        ui.text("play", state.zh ? "播放" : "Play");
        router.scrub(c, screen, state.phase);
    }
    if (c.GetId() == "curve" || c.GetId() == "tryCurve")
        router.edit(c, screen, curve);
    if (c.GetId() == "grip")
        host.capture(
            c,
            [this](Point p) {
                if (state.dock.snap(p.x))
                    localize();
            },
            &ui.get("workspace"),
            [this, before = state.dock](bool ok) {
                if (!ok)
                {
                    state.dock = before;
                    localize();
                }
            });
    if (c.GetId() == "horizontal")
        host.capture(
            c,
            [this](Point p) {
                float h =
                    ui.get("center").GetClientHeight() / host.context().GetDensityIndependentPixelRatio();
                state.lower = std::clamp((1 - p.y) * h, 112.f, std::max(112.f, h - 220));
                ui.invalidate();
            },
            &ui.get("center"),
            [this, before = state.lower](bool ok) {
                if (!ok)
                {
                    state.lower = before;
                    ui.invalidate();
                }
            });
    if (c.GetId() == "preview" || c.GetId() == "tryViewport")
        host.capture(
            c,
            [this, start, origin = state.angle](Point p) {
                state.angle = std::clamp(origin + (p.x - start.x) * 270, -180.f, 180.f);
                angle.set(state.angle);
            },
            nullptr,
            [this, before = state.angle](bool ok) {
                if (!ok)
                {
                    state.angle = before;
                    angle.set(before);
                }
            });
    if (c.GetId() == "split")
        router.split(c, ui.get("workspace"), state.dock, ui);
}
void Showcase::events()
{
    SDL_Event e;
    while (SDL_PollEvent(&e))
    {
        if (e.type == SDL_EVENT_RENDER_DEVICE_RESET || e.type == SDL_EVENT_RENDER_DEVICE_LOST)
            restart = true;
        route(e);
    }
}
void Showcase::route(const SDL_Event &e)
{
    if (drawerHome && e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE &&
        !host.composing() && !router.modal() && !host.captured())
    {
        auto *focus = host.context().GetFocusElement();
        if (!focus || focus == &ui.get("itemSearch") ||
            (focus->GetTagName() != "input" && focus->GetTagName() != "textarea"))
            return action("drawer");
    }
    if (lanes->route(e))
        return;
    if (ui.get("formsLayer").IsVisible(true) || ui.get("laneLayer").IsVisible(true))
        router.dispatchForm(e);
    else
        router.dispatch(e);
}
bool Showcase::frame(const char *snapshot)
{
    auto now = SDL_GetTicksNS();
    if (state.playing)
        state.phase = std::fmod(state.phase + float(now - last) / 5000000000.f, 1.f);
    last = now;
    ui.text("title", state.name);
    ui.text("object", rows[state.selected].label);
    ui.text("assetName", std::array{"Lagoon", "Amber", "Orchid"}[assets.selected()]);
#ifdef KIT_PATTERN_PREVIEW
    ui.text("stats", "Canvas   /   9 sprites");
#else
    ui.text("stats", std::format("{} triangles    /    2 joints", scene.count / 3 * grid * grid));
#endif
    ui.text("phase", std::format("{:.2f} s", state.phase * 5));
    ui.text("fps", std::format("{} × {}    /    {:.0f}%", scene.target.side, scene.target.side,
                               host.context().GetDensityIndependentPixelRatio() * 100));
    ui.update([this] { layout(); });
    forms->update();
    if (state.gallery || drawerHome)
        catalog->update();
    if (!state.gallery)
        ui.updateTree(tree, state.selected);
    if (!host.begin(snapshot))
        return false;
    if (state.gallery && catalog->categories.index() != 2)
    {
        host.end();
        return true;
    }
#ifndef KIT_PATTERN_PREVIEW
    float t = curve.sample(state.phase) * 6.2831853f;
    float bend = .43f * std::sin(t), yaw = state.angle * .017453293f + .25f * std::cos(t);
    mesh::Pose pose;
    pose.bones[3] = {std::cos(bend), -std::sin(bend), 0, 0};
    pose.bones[4] = {std::sin(bend), std::cos(bend), 0, 0};
    pose.camera = {state.scale, std::sin(yaw), std::cos(yaw), float(grid)};
    pose.offset = {state.offset[0], state.offset[1], state.offset[2], 1};
    scene.draw(host, pose, state.material, state.ghost);
#endif
    host.end();
    return true;
}
