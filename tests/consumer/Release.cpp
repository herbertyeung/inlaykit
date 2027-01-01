#include <kit/Workspace.hpp>
#include <kit/TimelineView.hpp>
#include <kit/ItemView.hpp>
#include <filesystem>
#include <iostream>

int main(int argc, char **argv)
try
{
    using namespace kit;
    std::cout << sizeof(Action) << ' ' << sizeof(MenuBar) << ' ' << sizeof(Popup) << ' '
              << sizeof(Tree) << ' ' << sizeof(Router) << ' ' << sizeof(ItemView) << ' '
              << sizeof(NumericInput) << ' ' << sizeof(Dialog) << ' ' << sizeof(TimeWindow) << '\n';
    if (argc < 2)
        return 0;
    for (auto *file : {"Tokens.rcss", "Widgets.rcss", "Workspace.rcss"})
        if (!std::filesystem::exists(std::filesystem::absolute(argv[0]).parent_path() / file))
            return 2;
    Host host("Installed SDK", argv[1], false);
    auto &ctx = host.context();
    auto *doc = ctx.LoadDocumentFromMemory(R"(<rml><head><style>.hidden{display:none;}</style></head>
        <body><button id="top">View</button><div id="dialog" class="hidden">
        <input id="value" type="text"/><button id="ok">OK</button></div></body></rml>)");
    if (!doc)
        return 3;
    doc->Show();
    ctx.Update();
    View view(*doc);
    Dialog form(view.get("top"), view.get("dialog"), {&view.input("value"), &view.get("ok")});
    Router router(host, *doc);
    router.menus.buttons = {"top"};
    router.menus.build = [](auto &) -> Menu { return {{"ok", "OK"}}; };
    router.menus.open("top");
    if (!router.menus.active())
        return 4;
    router.dismiss();
    router.open(form);
    const double times[]{0., .125, .125, 1.};
    TimeWindow window;
    window.fit(1.);
    if (groupTimes(window, times, 500, Markers::All).empty() || !form.open())
        return 5;
#ifndef LEGACY
    DecimalDraft draft(view.input("value"), 0., 1., "s");
    draft.begin(.1234567890123456);
    if (draft.read() != .1234567890123456 || !form.locate("ok") ||
        keysInRange(times, .125, .125).count() != 2)
        return 6;
    SDL_Event lost{};
    lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    router.dispatchForm(lost);
    if (!form.open())
        return 7;
#endif
    router.dismiss();
    if (!host.begin())
        return 8;
    host.end();
    std::cout << "PASS " << host.driver() << '\n';
    return 0;
}
catch (const std::exception &error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
