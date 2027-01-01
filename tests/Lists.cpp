#include <kit/ItemView.hpp>
#include <kit/Router.hpp>
#include <cmath>
#include <iostream>

namespace
{
void check(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void selectAll(kit::Host &host, kit::Canvas &canvas)
{
    kit::Router router(host, *canvas.GetOwnerDocument());
    kit::ItemView items(canvas);
    router.items = &items;
    items.bind({{17, "Alpha", ""}, {29, "Beta", ""}, {31, "Betamax", ""}});
    items.selection = {{17, 29}, 17, 29};
    int leaked = 0;
    router.chord = [&](SDL_Keycode, SDL_Keymod) { ++leaked; return true; };
    canvas.Focus(true);
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = SDLK_A;
    event.key.mod = SDL_KMOD_CTRL;
    items.update({}, "missing", false);
    check(items.count() == 0 && host.context().GetFocusElement() == &canvas, "empty filter focus");
    router.dispatch(event);
    items.update({}, "", false);
    auto &s = items.selection;
    check(!leaked && s.ids == std::set{17, 29} && s.current == 29 && s.anchor == 17,
          "Ctrl+A on empty results must consume without changing selection");
    items.update({}, "Beta", false);
    router.dispatch(event);
    check(s.ids == std::set{29, 31} && s.current == 29 && s.anchor == 29, "hidden range anchor");
}

struct HitListener : Rml::EventListener
{
    int hit = -2;
    void ProcessEvent(Rml::Event &event) override
    {
        hit = event.GetParameter<int>("item_id", -2);
        event.StopPropagation();
    }
};

void drawer(kit::Host &host, kit::Canvas &canvas)
{
    kit::Router router(host, *canvas.GetOwnerDocument());
    kit::ItemView items(canvas);
    router.items = &items;
    std::vector<kit::Item> rows;
    for (int i = 0; i < 10000; ++i)
        rows.push_back({i + 10, "Duplicate", ""});
    items.bind(rows);
    items.selection = {{10, 11}, 10, 11};
    items.mode = kit::ItemView::Details;
    items.update({}, "", false);
    check(!items.revealId(-1) && items.revealId(10009), "reveal long list");
    items.update({}, "", false);
    HitListener listener;
    canvas.AddEventListener("kititemcontext", &listener);
    auto click = [&](kit::Point local) {
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.button.button = SDL_BUTTON_RIGHT;
        auto p = (canvas.GetAbsoluteOffset() + local * host.context().GetDensityIndependentPixelRatio()) /
                 SDL_GetWindowPixelDensity(host.window());
        e.button.x = p.x;
        e.button.y = p.y;
        router.dispatch(e);
    };
    click({30, 125});
    const int hit = listener.hit;
    click({1, 1});
    const int blank = listener.hit;
    items.revealId(11);
    items.update({}, "", false);
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = SDLK_F10;
    e.key.mod = SDL_KMOD_SHIFT;
    router.dispatch(e);
    canvas.RemoveEventListener("kititemcontext", &listener);
    check(hit == 10009 && blank == -1 && listener.hit == 11, "context pointer, blank and keyboard IDs");
    check(!router.modal() && items.selection.ids == std::set{10, 11} && items.selection.current == 11 &&
          items.selection.anchor == 10, "host context must precede default selection");
    std::reverse(rows.begin(), rows.end());
    items.bind(std::move(rows));
    items.update({}, "missing", false);
    check(!items.revealId(10009), "filtered ID stays hidden");
    items.update({}, "", false);
    click({30, 12});
    check(router.modal() && items.selection.ids == std::set{10009}, "default context after reorder");
    router.dismiss();
}

void navigation(kit::Canvas &canvas)
{
    using Key = kit::Tree::Navigation;
    const std::array<kit::Row, 3> rows{{{"Root", 0}, {"Child", 1}, {"Other", 0}}};
    kit::Tree tree(canvas);
    check(tree.navigate(Key::End) == -1, "empty tree");
    tree.bind(rows);
    check(tree.navigate(Key::Home) == 0 && tree.navigate(Key::PageDown) == 1 &&
          tree.first() == 1 && tree.navigate(Key::End) == 2 && tree.first() == 2, "before layout");
    tree.bind(rows);
    check(tree.navigate(Key::Left) == 0 && tree.navigate(Key::Down) == 2, "collapsed after rebind");
    auto &ctx = *canvas.GetContext();
    canvas.SetProperty("height", "0dp");
    ctx.Update();
    tree.update(2, ctx.GetDensityIndependentPixelRatio());
    check(tree.visible() == 0 && tree.press({40, 0}) == -1 && tree.navigate(Key::PageUp) == 0,
          "zero height");
    canvas.RemoveProperty("height");
    ctx.Update();
    tree.update(0, ctx.GetDensityIndependentPixelRatio());
    check(tree.visible() >= 2 && tree.press({40, 0}) == 0, "restored height");
    tree.bind(rows);
    check(!tree.visible() && tree.press({40, 0}) == -1 && tree.navigate(Key::PageDown) == 1,
          "rebind invalidates previous layout");
    const std::array<kit::Row, 5> nested{{{"A", 0}, {"B", 1}, {"C", 2}, {"D", 0}, {"C", 1}}};
    tree.bind(nested);
    tree.update(0, ctx.GetDensityIndependentPixelRatio());
    check(tree.navigate(Key::Down) == 1 && tree.navigate(Key::Left) == 1 &&
          tree.navigate(Key::Up) == 0 && tree.navigate(Key::Left) == 0, "fold ancestor path");
    check(!tree.reveal(5) && tree.reveal(2) && tree.navigate(Key::Down) == 1 &&
          tree.navigate(Key::Down) == 2, "reveal opens nested parents without moving focus");
}

void geometry(kit::Canvas &canvas)
{
    const std::array<kit::Row, 3> rows{{{"Root", 0}, {"Child", 1}, {"Other", 0}}};
    kit::Tree tree(canvas);
    auto &ctx = *canvas.GetContext();
    for (float scale : {1.f, 1.25f, 1.5f, 1.75f, 2.f})
    {
        ctx.SetDensityIndependentPixelRatio(scale);
        ctx.Update();
        tree.bind(rows);
        tree.rowHeight = 26;
        tree.indent = 10;
        check(tree.update(1, scale), "reset pooled rows");
        ctx.Update();
        auto *child = canvas.GetChild(1);
        tree.rowHeight = 36;
        check(tree.update(1, scale), "height change must invalidate geometry");
        ctx.Update();
        tree.indent = 16;
        check(tree.update(1, scale), "indent change must invalidate geometry");
        ctx.Update();
        check(child == canvas.GetChild(1) && !tree.update(1, scale), "pool reuse, clean layout");
        check(std::abs(child->GetOffsetLeft() - 42 * scale) <= 1 &&
              std::abs(child->GetOffsetTop() - 36 * scale) <= 1 &&
              std::abs(child->GetOffsetHeight() - 36 * scale) <= 1, "pooled label bounds");
        check(tree.press({60, 36 * scale - 1}) == 0 && tree.press({60, 36 * scale}) == 1,
              "row boundary after resize");
        canvas.SetProperty("height", "37dp");
        ctx.Update();
        tree.update(1, scale);
        tree.indent = 22;
        tree.scroll(1);
        check(tree.update(1, scale) && tree.press({60, 0}) == 1, "scrolled row");
        canvas.RemoveProperty("height");
        ctx.Update();
        tree.update(1, scale);
        ctx.Update();
        check(!child->IsClassSet("hidden") && std::abs(child->GetOffsetLeft() - 48 * scale) <= 1,
              "previously hidden pool entry");
    }
}
}

int main()
try
{
    kit::Host host("InlayKit lists");
    auto &ctx = host.context();
    auto *doc = ctx.LoadDocumentFromMemory(R"(
        <rml><head><style>
        body { width:100%; height:100%; margin:0; font-family:studio; }
        canvas, .tree-row { display:block; position:absolute; }
        canvas { width:300dp; height:144dp; tab-index:auto; }
        .kitItem { pointer-events:none; }
        .hidden { display:none; }
        </style></head><body><canvas id="list"/></body></rml>)");
    check(doc != nullptr, "load list document");
    doc->Show();
    kit::View view(*doc);
    auto &canvas = view.canvas("list");
    view.update();
    geometry(canvas);
    navigation(canvas);
    selectAll(host, canvas);
    drawer(host, canvas);
    std::cout << "InlayKit lists passed\n";
    return 0;
}
catch (const std::exception &e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
