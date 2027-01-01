#include <Forms.hpp>
#include <iostream>
#include <memory>

namespace
{
void check(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}
}
int main()
try
{
    {
        const auto initial = SDL_WasInit(SDL_INIT_VIDEO);
        std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> image(
            SDL_CreateSurface(16, 9, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
        check(image != nullptr, "splash image");
        kit::SplashWindow splash;
        check(!splash.show("Invalid size", *image, 0) && !splash.windowId() &&
              SDL_WasInit(SDL_INIT_VIDEO) == initial, "failed splash retained video");
        check(splash.show("Preview", *image, 160) && splash.windowId(), "retry splash");
        auto id = splash.windowId();
        check(!splash.show("Invalid size", *image, 0) && !splash.windowId() &&
              !SDL_GetWindowFromID(id) && SDL_WasInit(SDL_INIT_VIDEO) == initial, "replace splash");
    }
    kit::Host host("Workspace forms");
    auto &ctx = host.context();
    ctx.SetDefaultScrollBehavior(Rml::ScrollBehavior::Instant, 1.f);
    auto *doc = ctx.LoadDocumentFromMemory(R"(
        <rml><head>
        <link type="text/rcss" href="Tokens.rcss"/>
        <link type="text/rcss" href="Widgets.rcss"/>
        <link type="text/rcss" href="Workspace.rcss"/>
        </head><body><button id="menu">View</button><input id="name" type="text" maxlength="36"/>
        <div class="toolbar" id="toolbar"><canvas class="barGrip" id="grip"/>
        <button id="tool"><div class="caption" id="caption">Example</div></button></div>
        </body></rml>)");
    check(doc != nullptr, "forms document");
    doc->Show();
    kit::View view(*doc);
    kit::Router router(host, *doc);
    std::string name = "Take 01";
    Forms forms(host, router, view, name);
    router.command = [&](const auto &id) { forms.action(id); };
    auto tick = [&] { ctx.Update(); forms.update(); ctx.Update(); };
    auto escape = [&] {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.key = SDLK_ESCAPE;
        router.dispatchForm(e);
        tick();
        check(!router.modal() && ctx.GetFocusElement() == &view.get("menu"), "restore trigger");
    };
    for (float scale : {1.f, 1.25f, 1.5f, 1.75f, 2.f})
    {
        ctx.SetDensityIndependentPixelRatio(scale);
        router.chinese = scale >= 1.5f;
        view.theme(router.chinese);
        view.update();
        kit::Toolbar bar;
        bar.labels = true;
        kit::ToolbarGroup group{view.get("toolbar"), view.canvas("grip"), bar};
        std::vector<kit::ToolRect> occupied;
        Rml::Element *buttons[] = {&view.get("tool")};
        check(group.layout({500, 200}, 100, buttons, occupied), "toolbar layout");
        tick();
        check(view.get("caption").GetClientWidth() >= 100 * scale, "toolbar caption truncated");
        for (int kind = 0; kind < 4; ++kind)
        {
            forms.open(kind);
            tick();
            auto &apply = view.get("formApply");
            auto &body = view.get("formBody");
            auto y = apply.GetAbsoluteOffset().y;
            check(body.GetClientWidth() > 0.8f * body.GetParentNode()->GetClientWidth() &&
                  view.input("formValue0").GetOffsetWidth() > 0.35f * body.GetClientWidth(),
                  "form columns use the available width");
            check(y > body.GetAbsoluteOffset().y + body.GetClientHeight() &&
                  y + apply.GetOffsetHeight() <= ctx.GetDimensions().y, "footer visible");
            check(ctx.GetFocusElement() == &view.input("formValue0"), "initial focus");
            if (kind == 3)
            {
                auto p = (body.GetAbsoluteOffset() + kit::Point{16, 16}) / SDL_GetWindowPixelDensity(host.window());
                SDL_Event event{};
                event.type = SDL_EVENT_MOUSE_MOTION;
                event.motion.x = p.x;
                event.motion.y = p.y;
                router.dispatchForm(event);
                event = {};
                event.type = SDL_EVENT_MOUSE_WHEEL;
                event.wheel.mouse_x = p.x;
                event.wheel.mouse_y = p.y;
                event.wheel.y = -1;
                router.dispatchForm(event);
                tick();
                check(body.GetScrollTop() > 0 && y == apply.GetAbsoluteOffset().y, "wheel within modal body");
                body.SetScrollTop(0);
                auto &last = view.input("formValue95");
                last.SetValue("bad");
                forms.action("formApply");
                tick();
                check(ctx.GetFocusElement() == &last && body.GetScrollTop() > 0 &&
                      y == apply.GetAbsoluteOffset().y, "first error and fixed footer");
                last.SetValue("1e-6");
                event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
                check(kit::Dialog::routeWindowEvent(host, router, event), "consume focus loss");
                event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
                check(kit::Dialog::routeWindowEvent(host, router, event) &&
                      ctx.GetFocusElement() == &last && last.GetValue() == "1e-6", "restore focused draft");
                tick();
                forms.action("formApply");
                tick();
                check(apply.HasAttribute("disabled"), "running task");
                escape();
                forms.open(3);
                tick();
                check(view.input("formValue95").GetValue() == "0.5", "cancel restores draft");
                forms.action("formApply");
                for (int n = 0; n < 96; ++n)
                    forms.update();
                tick();
                check(!view.get("formApply").HasAttribute("disabled"), "finished task");
                forms.action("formApply");
                tick();
                check(!router.modal(), "confirmed task");
            }
            else
                escape();
        }
    }
    std::cout << "Workspace forms passed\n";
    return 0;
}
catch (const std::exception &e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
