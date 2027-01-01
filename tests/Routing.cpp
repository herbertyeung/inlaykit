#include <kit/Router.hpp>
#include <iostream>
#include <stdexcept>

void check(bool pass, const char *message)
{
    if (!pass)
        throw std::runtime_error(message);
}
int main()
try
{
    kit::Host host("Routing", "auto", false);
    auto &ctx = host.context();
    auto *doc = ctx.LoadDocumentFromMemory(R"(
        <rml><head><style>
        .hidden { display:none; } .skip { focus:none; }
        body { margin:0; width:100%; height:100%; }
        .overlay, .kitMenu { position:absolute; }
        .overlay { left:0; top:0; right:0; bottom:0; }
        </style></head>
        <body><button id="open" access="O">Open</button><button id="more">More</button>
        <div id="panel" class="hidden">
        <div class="hidden"><button id="first">Hidden</button></div>
        <button id="a">A</button><button id="blocked" disabled="">Disabled</button>
        <button id="b">B</button><button class="skip" id="last">Last</button>
        </div></body></rml>)");
    check(doc != nullptr, "load");
    doc->Show();
    ctx.Update();
    auto el = [&](auto name) { return doc->GetElementById(name); };
    kit::Popup form(*el("open"), *el("panel"), {el("first"), el("a"), el("blocked"), el("b"), el("last")});
    kit::Router router(host, *doc);
    std::string command;
    router.command = [&](auto id) { command = id; };
    auto key = [&](SDL_Keycode k, SDL_Keymod mods = SDL_KMOD_NONE) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = k;
        event.key.mod = mods;
        router.dispatch(event);
    };
    router.open(form);
    check(form.highlighted() == "a" && ctx.GetFocusElement() == el("a"), "first eligible");
    key(SDLK_END);
    check(form.highlighted() == "b", "end");
    key(SDLK_TAB);
    check(form.highlighted() == "a", "wrap");
    el("b")->Focus(true);
    key(SDLK_TAB);
    check(ctx.GetFocusElement() == el("a"), "step from actual focus");
    el("a")->SetClass("disabled", true);
    key(SDLK_RETURN);
    check(command.empty() && form.open(), "stale activation");
    el("b")->SetClass("hidden", true);
    key(SDLK_HOME);
    key(SDLK_SPACE);
    check(form.highlighted().empty() && command.empty() && form.open(), "no eligible target");
    el("b")->SetClass("hidden", false);
    key(SDLK_TAB, SDL_KMOD_SHIFT);
    key(SDLK_RETURN);
    check(command == "b" && !form.open() && ctx.GetFocusElement() == el("open"), "restore trigger");
    router.menus.buttons = {"open", "more"};
    router.menus.build = [](const std::string &id) {
        return kit::Menu{{id + "Command", "Command", id == "open" ? SDLK_O : SDLK_M, true}};
    };
    el("open")->SetAttribute("disabled", true);
    SDL_Event click{};
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    click.button.button = SDL_BUTTON_LEFT;
    const auto pos = (el("open")->GetAbsoluteOffset() + kit::Point{2, 2}) / SDL_GetWindowPixelDensity(host.window());
    click.button.x = pos.x;
    click.button.y = pos.y;
    router.dispatch(click);
    check(!router.modal(), "disabled pointer");
    click.type = SDL_EVENT_MOUSE_BUTTON_UP;
    router.dispatch(click);
    router.menus.open("open");
    check(!router.modal(), "disabled menu opened");
    check(!router.menus.shortcut(SDLK_O, SDL_KMOD_ALT) &&
          !router.menus.shortcut(SDLK_O, SDL_KMOD_CTRL), "disabled access or command");
    key(SDLK_F10);
    check(el("more")->IsClassSet("chosen"), "skip disabled top");
    key(SDLK_LEFT);
    check(el("more")->IsClassSet("chosen"), "adjacent skip");
    el("more")->SetClass("disabled", true);
    key(SDLK_RETURN);
    check(!router.modal() && command == "b", "disabled while open");
    key(SDLK_F10);
    check(!router.modal(), "all disabled");
    el("more")->SetClass("disabled", false);
    key(SDLK_M, SDL_KMOD_CTRL);
    check(command == "moreCommand", "enabled shortcut");
    el("open")->RemoveAttribute("disabled");
    router.open(form);
    router.menus.context({}, {{"test", "Test"}}, [](auto) {});
    int canceled = 0;
    host.capture(*el("b"), [](auto) {}, nullptr, [&](bool ok) { if (!ok) ++canceled; });
    SDL_Event resize{};
    resize.type = SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED;
    resize.window.data1 = 960;
    resize.window.data2 = 640;
    router.dispatchForm(resize);
    check(canceled == 1 && !host.captured(), "independent resize cancellation");
    host.capture(*el("b"), [](auto) {}, nullptr, [&](bool ok) { if (!ok) ++canceled; });
    for (auto type : {SDL_EVENT_WINDOW_FOCUS_LOST, SDL_EVENT_WINDOW_MINIMIZED, SDL_EVENT_WINDOW_DISPLAY_CHANGED,
                      SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED, SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED,
                      SDL_EVENT_WINDOW_RESTORED, SDL_EVENT_WINDOW_FOCUS_GAINED})
    {
        SDL_Event e = resize;
        e.type = type;
        router.dispatchForm(e);
        check(form.open() && !router.menus.active() && !host.captured(), "window policy");
    }
    check(canceled == 2 && ctx.GetFocusElement() == el("b"), "one cancellation and restore");
    key(SDLK_ESCAPE);
    check(!router.modal(), "escape after restore");
    router.menus.decorate([](const kit::Action &a) {
        return kit::MenuAppearance{"X", "Unavailable", true, a.id == "lastAction"};
    });
    router.menus.buttons = {"more"};
    router.menus.build = [](const std::string &) {
        kit::Menu rows{{"title", "Group", SDLK_H, false, true, kit::Action::Heading}};
        for (int i = 1; i < 1000; ++i)
            rows.push_back({std::to_string(i), "Choice"});
        rows.push_back({"lastAction", "Last", SDLK_S, true});
        return rows;
    };
    key(SDLK_F10);
    check(el("kitMenu0_1")->IsClassSet("selected") && !el("kitMenu0_1000"), "skip heading / bound rows");
    key(SDLK_END);
    check(!el("kitMenu0_0") && el("kitMenu0_1000")->IsClassSet("kitDanger"), "end long menu");
    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.y = 1;
    auto &menu = *el("kitMenu0_1000")->GetParentNode();
    const auto inside = (menu.GetAbsoluteOffset() + kit::Point{menu.GetClientWidth(), menu.GetClientHeight()} * .5f) /
                        SDL_GetWindowPixelDensity(host.window());
    wheel.wheel.mouse_x = inside.x;
    wheel.wheel.mouse_y = inside.y;
    router.dispatch(wheel);
    check(!el("kitMenu0_1000"), "wheel changes slice");
    key(SDLK_HOME);
    key(SDLK_RETURN);
    check(command == "1" && !router.menus.shortcut(SDLK_H, SDL_KMOD_NONE), "heading not executable");
    key(SDLK_S, SDL_KMOD_CTRL);
    check(command == "1", "require exact modifiers");
    key(SDLK_S, SDL_Keymod(SDL_KMOD_CTRL | SDL_KMOD_SHIFT));
    check(command == "lastAction", "modified shortcut");
    kit::Menu disabled(500, kit::Action{"noop", "Disabled", 0, false, false});
    router.menus.context({}, std::move(disabled), {});
    key(SDLK_END);
    wheel.wheel.y = -1;
    wheel.wheel.mouse_x = float(ctx.GetDimensions().x - 1) / SDL_GetWindowPixelDensity(host.window());
    router.dispatch(wheel);
    check(el("kitMenu0_0") && router.menus.active(), "outside wheel moved menu");
    wheel.wheel.mouse_x = 8;
    wheel.wheel.mouse_y = 8;
    router.dispatch(wheel);
    check(!el("kitMenu0_0") && el("kitMenu0_1"), "all disabled can still scroll");
    router.dismiss();
    std::cout << "routing OK\n";
}
catch (const std::exception &e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
