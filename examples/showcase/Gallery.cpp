#include "Gallery.hpp"
#include "Showcase.hpp"
#include <algorithm>
#include <cmath>
#include <format>

using namespace kit;
namespace
{
enum class Kind
{
    Button,
    Primary,
    Text,
    Toggle,
    Range,
    Dial,
    Tab,
    Numeric,
    XYZ,
    Asset,
    Property,
    TreeRow,
    Time,
    Curve,
    Viewport,
    Menu,
    Dialog,
    Panel,
    Split
};
struct Example
{
    Kind kind;
    const char *cn, *en;
};
constexpr Example groups[][5] = {{{Kind::Button, "按钮", "Button"},
                                  {Kind::Primary, "主按钮", "Primary"},
                                  {Kind::Text, "文本框", "Text input"},
                                  {Kind::Toggle, "开关", "Toggle"},
                                  {Kind::Tab, "标签页", "Tab"}},
                                 {{Kind::Numeric, "数值框", "Numeric"},
                                  {Kind::XYZ, "三维向量", "Vector"},
                                  {Kind::Asset, "资源选择", "Asset"},
                                  {Kind::Property, "属性行", "Property"},
                                  {Kind::Range, "滑杆", "Slider"}},
                                 {{Kind::TreeRow, "虚拟树", "Tree"},
                                  {Kind::Time, "时间轴", "Timeline"},
                                  {Kind::Curve, "曲线", "Curve"},
                                  {Kind::Viewport, "3D 视口", "Viewport"},
                                  {Kind::Dial, "角度盘", "Angle dial"}},
                                 {{Kind::Panel, "停靠面板", "Dock"},
                                  {Kind::Split, "分隔条", "Splitter"},
                                  {Kind::Tab, "标签页", "Tab"},
                                  {Kind::Menu, "菜单弹层", "Menu"},
                                  {Kind::Dialog, "对话框", "Dialog"}}};
constexpr const char *en[]{"Normal", "Hover", "Pressed", "Focused", "Disabled", "Selected", "Invalid"};
constexpr const char *cn[]{"默认", "悬停", "按下", "聚焦", "禁用", "选中", "无效"};
constexpr const char *sections[]{"basicTab", "fieldTab", "canvasTab", "panelTab", "desktopTab"};
} // namespace
Gallery::Gallery(Showcase &a)
    : categories({{&a.ui.get("basicTab"), &a.ui.get("basicPage")},
                  {&a.ui.get("fieldTab"), &a.ui.get("fieldPage")},
                  {&a.ui.get("canvasTab"), &a.ui.get("canvasPage")},
                  {&a.ui.get("panelTab"), &a.ui.get("panelPage")},
                  {&a.ui.get("desktopTab"), &a.ui.get("desktopPage")}}),
      exampleTabs({{&a.ui.get("tryA"), &a.ui.get("tryAPage")}, {&a.ui.get("tryB"), &a.ui.get("tryBPage")}}),
      browser(a.ui.canvas("itemArea")), app(a), ui(a.ui), tree(ui.canvas("tryTree")),
      number{ui.input("tn"), 0, 100, 1},
      vector{{NumericInput{ui.input("tx"), -10, 10, .1f}, NumericInput{ui.input("ty"), -10, 10, .1f},
              NumericInput{ui.input("tz"), -10, 10, .1f}}}
{
    categories.select(sections[a.state.category]);
    dock.limits = {135, 236, 7};
    dock.width = 192;
    vector.set({1, 0, 2});
    number.set(48);
    ui.canvas("tryRange").paint = [this](Canvas &c) { RangeSlider{number}.paint(c, ui.colors); };
    ui.canvas("tryDial").paint = [this](Canvas &c) { AngleDial{0, 100, number}.paint(c, ui.colors); };
    ui.canvas("trySwitch").paint = [this](Canvas &c) { drawSwitch(c, ui.colors, on); };
    properties.bind(vector);
    properties.bind(number);
    for (int i = 0; i < 10000; ++i)
        items.push_back({std::format("{} {:04}", i % 5 ? "Mesh" : "Layer", i + 1), i % 5 ? 1 : 0});
    tree.bind(items);
    std::vector<Item> assets;
    for (int i = 0; i < 10000; ++i)
        assets.push_back({i, std::format("{:04} {}", i, std::array{"Lagoon", "Amber", "Orchid"}[i % 3]),
                          std::format("{} px", 64 << (i % 6))});
    browser.bind(std::move(assets));
    browser.thumbnail = [this](Canvas &c, int id, Point pos, Point size) {
        auto extent = Point(std::min(size.x, size.y));
        c.image(app.scene.swatches[id % 3], pos + (size - extent) * .5f, extent);
    };
    browser.activate = [this](int i) {
        app.assets.select(i % 3);
        ui.text("dropZone", std::format("{}   {}", app.state.zh ? "已使用" : "Applied", i));
    };
    browser.drop = [this](auto &ids, Rml::Element *target) {
        if (target == &ui.get("dropZone"))
            ui.text("dropZone", std::format("{}  {}", app.state.zh ? "已接收" : "Received", ids.size()));
    };
    ui.canvas("tryTree").paint = [this](Canvas &) { tree.paint(ui.colors); };
    ui.canvas("tryViewport").paint = [this](Canvas &c) { app.paintPreview(c); };
    ui.canvas("tryChip").paint = [this](Canvas &c) {
        c.image(app.scene.swatches[app.assets.selected()], {}, c.size());
    };
    ui.canvas("tryCurve").paint = [this](Canvas &c) { app.curve.paint(c, ui.colors, app.state.phase); };
    ui.canvas("tryTime").paint = [this](Canvas &c) {
        constexpr float keys[]{.15f, .45f, .76f};
        Timeline{app.state.phase}.paint(c, ui.colors, keys);
    };
    ui.canvas("palette").paint = [this](Canvas &c) {
        auto p = ui.colors;
        int i = 0;
        float dx = c.size().x / 5;
        for (auto color : {p.grid, p.muted, p.selected, p.accent, p.cursor})
            c.rect(dx * i++, 0, dx - 4, c.size().y, color);
    };
    ui.get("itemArea").AddEventListener("kititemcontext", this);
}
Gallery::~Gallery()
{
    ui.get("itemArea").RemoveEventListener("kititemcontext", this);
}
void Gallery::ProcessEvent(Rml::Event &event)
{
    if (!freeze)
        return;
    event.StopPropagation();
    const int item = event.GetParameter<int>("item_id", -1);
    const bool zh = app.state.zh;
    Point p{event.GetParameter<float>("mouse_x", 0.f), event.GetParameter<float>("mouse_y", 0.f)};
    app.router.menus.context(p, {{"use", item < 0 ? (zh ? "未命中资源" : "No asset here") :
        std::format("{} #{:04}", zh ? "使用" : "Use", item), 0, false, item >= 0},
        {"cancel", zh ? "取消" : "Cancel"}}, [this, item](const auto &id) {
            if (id == "use" && item >= 0)
                browser.activate(item);
        });
}
void Gallery::connect()
{
    auto &router = app.router;
    router.items = &browser;
    router.tree(ui.canvas("tryTree"), tree, [this](int i) {
        selected = i;
        message(items.at(i).label);
    });
    router.slider(ui.canvas("tryRange"), number);
    router.slider(ui.canvas("tryDial"), number);
    router.controlKey = [this](auto &id, SDL_Keycode key) {
        if (id == "trySwitch" && (key == SDLK_SPACE || key == SDLK_RETURN))
            return action("tryToggle");
        if (id == "tryInput" && key == SDLK_RETURN)
            return action("tryButton");
        if ((id == "tryAsset" || id == "asset" || id == "tryCombo") && (key == SDLK_DOWN || key == SDLK_F4))
        {
            app.action(id);
            return true;
        }
        return false;
    };
}
void Gallery::matrix()
{
    if (categories.index() == 4)
        return;
    auto &s = app.state;
    auto &group = groups[categories.index()];
    std::string html;
    for (int col = 0; col < 7; ++col)
        html += std::format("<div class=\"column\" style=\"left:{}%;width:11%;\">{}</div>", 14 + 12 * col,
                            s.zh ? cn[col] : en[col]);
    for (int row = 0; row < 5; ++row)
    {
        auto &sample = group[row];
        html +=
            std::format("<div class=\"matrix-line\" style=\"top:{}dp;\"><div class=\"row-title\">{}</div>",
                        32 + (compact ? 42 : 51) * row, s.zh ? sample.cn : sample.en);
        for (int col = 0; col < 7; ++col)
        {
            std::string tag = "button", extra, label;
            switch (sample.kind)
            {
            case Kind::Primary:
                extra = " primary";
                label = s.zh ? "应用" : "Apply";
                break;
            case Kind::Button:
                label = s.zh ? "保存" : "Save";
                break;
            case Kind::Toggle:
                tag = "canvas";
                break;
            case Kind::Tab:
                extra = " tab";
                label = s.zh ? "图层" : "Layers";
                break;
            case Kind::Text:
                tag = "input";
                label = col == 6 ? "!" : "Atlas";
                break;
            case Kind::Numeric:
                tag = "input";
                label = col == 6 ? "120 !" : "48.0";
                break;
            case Kind::XYZ:
                tag = "div";
                label = col == 6 ? "1 / ? / 2" : "1 / 0 / 2";
                break;
            case Kind::Property:
                tag = "div";
                label = col == 6 ? "X    ?" : "X    1.0";
                break;
            case Kind::Menu:
                label = s.zh ? "视图 ▼" : "View ▼";
                break;
            case Kind::Dialog:
                label = s.zh ? "重置…" : "Reset…";
                break;
            default:
                tag = "canvas";
                break;
            }
            html += std::format("<{} id=\"cell{}{}\" class=\"sample{}\" style=\"left:{}%;width:11%;\" ", tag,
                                row, col, extra, 14 + 12 * col);
            if (tag == "input")
                html += std::format("type=\"text\" value=\"{}\"/>", label);
            else
                html += std::format(">{}</{}>", label, tag);
        }
        html += "</div>";
    }
    ui.get("matrix").SetInnerRML(html);
    for (int row = 0; row < 5; ++row)
        for (int col = 0; col < 7; ++col)
        {
            auto &node = ui.get(std::format("cell{}{}", row, col));
            previewState(node, VisualState(col));
            if (auto *c = dynamic_cast<Canvas *>(&node))
                c->paint = [this, kind = group[row].kind, col](Canvas &box) {
                    auto [w, h] = box.size();
                    auto p = ui.colors;
                    if (col == 6)
                        p.accent = p.danger;
                    float r = h / 6;
                    switch (kind)
                    {
                    case Kind::Toggle:
                        drawSwitch(box, p, col == 5);
                        break;
                    case Kind::Range:
                        RangeSlider{number}.paint(box, p);
                        break;
                    case Kind::Dial:
                        AngleDial{0, 100, number}.paint(box, p);
                        break;
                    case Kind::Asset:
                        box.image(app.scene.swatches[col == 5 ? 1 : 0], {r, r}, {4 * r, 4 * r});
                        box.line({w - 4 * r, 2 * r}, {w - 3 * r, 3 * r}, 2, p.muted);
                        box.line({w - 3 * r, 3 * r}, {w - 2 * r, 2 * r}, 2, p.muted);
                        break;
                    case Kind::Time:
                        Timeline{.36f}.paint(box, p, {});
                        break;
                    case Kind::Curve:
                        app.curve.paint(box, p, .5f);
                        break;
                    case Kind::Viewport:
                        box.image(app.scene.target.texture, {(w - h) * .5f, 0}, {h, h});
                        break;
                    case Kind::TreeRow:
                        box.diamond({2 * r, 3 * r}, r, p.accent);
                        box.rect(4 * r, 2.75f * r, w - 6 * r, .5f * r, p.muted);
                        break;
                    default:
                        box.rect(w * .4f, r, w * .54f, h - 2 * r, p.grid);
                        box.rect(w * .07f, r, w * .25f, h - 2 * r, kind == Kind::Panel ? p.accent : p.muted);
                        box.rect(w * .35f, 0, 2, h, p.accent);
                        break;
                    }
                };
        }
}
void Gallery::message(const std::string &s)
{
    ui.text("feedback", s);
}
void Gallery::localize()
{
    bool zh = app.state.zh;
    auto label = [&](const char *id, const char *a, const char *b) { ui.text(id, zh ? a : b); };
    label("catalogTitle", "组件分类", "Components");
    label("styleTitle", "当前色板", "Palette");
    label("refreshStyle", "重载样式   F5", "Reload RCSS   F5");
    constexpr const char *zhLabels[]{"基础控件", "属性与资源", "编辑器画布", "布局与弹层", "菜单与资源浏览"};
    constexpr const char *enLabels[]{"Controls", "Properties", "Editor canvases", "Layout & overlays",
                                     "Menus & assets"};
    for (int i = 0; i < 5; ++i)
        label(sections[i], zhLabels[i], enLabels[i]);
    label("groupTitle", zhLabels[categories.index()], enLabels[categories.index()]);
    ui.fold("matrix", categories.index() == 4);
    ui.fold("lab", categories.index() == 4);
    if (categories.index() == 4)
    {
        if (freeze)
            label("subtitle", "右键或 Shift+F10 使用目标资源，保留现有选择。",
                  "Right-click or press Shift+F10 to use an asset without changing the selection.");
        else
            label("subtitle", "右键切换视图。按 Ctrl 或 Shift 多选，拖到下方区域。",
                  "Right-click for views. Ctrl or Shift selects multiple items. Drag to the target below.");
        label("demoFile", "文件", "File");
        label("demoEdit", "编辑", "Edit");
        label("demoView", "视图", "View");
        label("viewMode", "显示方式 ▼", "View mode ▼");
        label("dropZone", "拖放资源到这里", "Drop assets here");
        ui.input("itemSearch").SetAttribute("placeholder", zh ? "搜索资源" : "Search assets");
        ui.invalidate();
        return;
    }
    label("subtitle", "上方固定展示七种状态，在下方操作实际控件。",
          "Seven state previews. Try the live controls below.");
    label("tryTitle", "交互预览", "Live preview");
    label("tryButton", "提交", "Submit");
    label("tryToggle", on ? "已开启" : "已关闭", on ? "On" : "Off");
    label("tryOff", "禁用", "Disabled");
    label("comboHint", "下拉框   ·   方向键选择，回车确认，Esc 取消",
          "Combo box   ·   Arrows to choose, Enter to apply, Esc to cancel");
    ui.text("tryCombo", std::array<std::string, 3>{"Lagoon", "Amber", "Orchid"}[choice] + "    ▼");
    label("tryNumber", "数值  ↔", "Value  ↔");
    label("rangeNote", "拖动数值标签、滑杆或角度盘", "Drag label, slider or dial");
    label("tryApply", "应用", "Apply");
    label("tryA", "操作", "Actions");
    label("tryB", "工作区", "Workspace");
    label("tryDialog", "对话框", "Dialog");
    label("tryMenu", "菜单", "Menu");
    label("tryDock", dock.edge == Edge::Left ? "靠右" : "靠左",
          dock.edge == Edge::Left ? "Dock right" : "Dock left");
    label("tryWorkspace", "打开布局实验室", "Open playground");
    constexpr const char *tipsZh[]{"输入文字或切换开关", "XYZ：-10 到 10     数值：0 到 100",
                                   "滚动树、拖动时间轴和曲线", "拖动分隔条，或切换标签"};
    constexpr const char *tipsEn[]{"Type a name or toggle the switch", "XYZ: -10 to 10     Value: 0 to 100",
                                   "Scroll the tree or drag a curve", "Drag the divider or switch tabs"};
    message(zh ? tipsZh[categories.index()] : tipsEn[categories.index()]);
    matrix();
    ui.invalidate();
}
bool Gallery::action(const std::string &id)
{
    if (categories.select(id))
    {
        app.state.category = categories.index();
        localize();
        return true;
    }
    if (exampleTabs.select(id))
        return true;
    if (id == "tryToggle")
    {
        on = !on;
        ui.get(id).SetClass("chosen", on);
        ui.text(id, app.state.zh ? (on ? "已开启" : "已关闭") : (on ? "On" : "Off"));
    }
    else if (id == "tryButton")
        message((app.state.zh ? "已提交：" : "Submitted: ") + ui.input("tryInput").GetValue());
    else if (id == "tryCombo")
        app.router.combo(ui.get(id), {"Lagoon", "Amber", "Orchid"}, choice, [this](int index) {
            choice = index;
            localize();
        });
    else if (id == "tryApply")
    {
        const auto xyz = vector.read();
        const auto value = number.read();
        if (properties.validate() && xyz && value)
        {
            message(std::format("XYZ  {} / {} / {}    ·    {}", (*xyz)[0], (*xyz)[1], (*xyz)[2], *value));
        }
        else
            message(app.state.zh ? "请修正标红的数值" : "Check the highlighted values");
    }
    else if (id == "tryAsset")
        app.router.open(app.assets.popup, app.assets.selected(), &ui.get(id));
    else if (id == "tryMenu")
        app.router.menus.open(id);
    else if (id == "viewMode")
        browser.menu(app.router, ui.get(id));
    else if (id == "tryDialog")
        app.router.open(app.dialog, 0, &ui.get(id));
    else if (id == "tryWorkspace")
        app.action("layoutTab");
    else if (id == "refreshStyle")
        app.action("reload");
    else if (id == "tryDock")
    {
        dock.edge = dock.edge == Edge::Left ? Edge::Right : Edge::Left;
        localize();
    }
    else
        return false;
    return true;
}
void Gallery::layout()
{
    auto &ctx = app.host.context();
    float ratio = ctx.GetDensityIndependentPixelRatio();
    bool small = ctx.GetDimensions().y / ratio <= 720;
    if (compact != small)
    {
        compact = small;
        matrix();
    }
    dock.layout(ui.get("sampleDock"), ui.get("trySplit"), ui.get("sampleCenter"),
                ctx.GetDimensions().x / ratio - 274);
}
void Gallery::update()
{
    if (categories.index() == 4)
    {
        browser.update(ui.colors, ui.input("itemSearch").GetValue(), app.state.zh);
        ui.text("itemSummary", browser.summary());
    }
    if (categories.index() == 2)
        ui.updateTree(tree, selected);
    ui.text("tryFinish", std::array{"Lagoon", "Amber", "Orchid"}[app.assets.selected()]);
}
void Gallery::scroll(float amount)
{
    tree.scroll(-int(std::round(amount * 3)));
}
void Gallery::press(Canvas &c, Point point)
{
    if (c.GetId() == "tryDrag")
        app.router.dragNumber(c, point, number);
    if (c.GetId() == "tryRange")
        app.router.slide(c, point, {number});
    if (c.GetId() == "tryDial")
        app.router.dial(c, point, {0, 100, number});
    if (c.GetId() == "trySwitch")
        action("tryToggle");
    if (c.GetId() == "tryTree")
    {
        auto i = tree.press(point - c.GetAbsoluteOffset());
        if (i >= 0)
        {
            selected = i;
            message(items[i].label);
        }
    }
    if (c.GetId() == "trySplit")
        app.router.split(c, ui.get("panelPage"), dock, ui);
}
