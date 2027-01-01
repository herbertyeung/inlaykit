#include <kit/Router.hpp>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
void check(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}

void gestures(kit::Host &host, kit::Router &router, kit::View &view)
{
    auto &field = view.input("value");
    auto &area = view.canvas("track");
    kit::NumericInput number{field, 0, 100, 1};
    int commits = 0;
    router.commit = [&](auto &) { ++commits; };
    field.SetValue("bad");
    number.baseline = "42";
    field.SetClass("invalid", true);
    auto unchanged = [&] {
        check(field.GetValue() == "bad" && number.baseline == "42" && !number.resetValue &&
                  field.IsClassSet("invalid") && commits == 0, "incomplete gesture rollback");
    };
    auto slide = [&] { router.slide(area, {40, 10}, {number}); };
    auto release = [&](float x = 80) {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = x;
        host.route(event);
    };
    host.capture(area, [](auto) {});
    router.dragNumber(area, {0, 0}, number);
    check(host.captured(), "invalid drag canceled another capture");
    host.cancel();
    unchanged();
    slide();
    check(host.captured() && number.read() && !field.IsClassSet("invalid"), "no preview");
    router.dragNumber(area, {0, 0}, number);
    check(!host.captured(), "drag reused a rolled-back preview");
    unchanged();
    slide();
    host.cancel();
    unchanged();
    slide();
    slide();
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = SDLK_ESCAPE;
    router.dispatch(event);
    check(!host.captured(), "escape retained capture");
    unchanged();
    slide();
    field.SetDisabled(true);
    release();
    unchanged();
    slide();
    check(!host.captured(), "disabled slider captured");
    unchanged();
    field.SetDisabled(false);
    field.SetValue("13");
    router.dragNumber(area, {0, 0}, number);
    release(0);
    check(number.read() == 13 && number.baseline == "42" && field.IsClassSet("invalid") &&
              !number.resetValue && !commits, "zero delta modified the draft");
    number.set(13);
    router.dial(area, {80, 10}, {0, 100, number});
    event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    router.dispatch(event);
    check(number.read() == 13 && number.baseline == "13" && number.resetValue == 13 &&
              !field.IsClassSet("invalid") && !commits, "dial rollback");
    slide();
    release();
    check(commits == 1 && number.read() != 13 && number.baseline == field.GetValue(), "single submit");
    router.commit = {};
}
void decimals(kit::View &view)
{
    auto &field = view.input("value");
    kit::DecimalDraft draft(field, -1., 1., "s");
    int commits = 0;
    double observed = 0.;
    auto apply = [&](double value) {
        ++commits;
        observed = value;
        return true;
    };
    draft.begin({});
    check(draft.unit() == "s" && draft.mixed() && draft.commit(apply) && !commits, "mixed write");
    field.SetValue("1e-12");
    check(!draft.mixed() && draft.commit(apply) && observed == 1.e-12 && commits == 1, "scientific");
    field.SetValue("1.00e-12");
    check(draft.commit(apply) && commits == 1, "spurious numeric change");
    for (auto bad : {"", "nan", "-inf", "2", "-2", "1s", "1e309", "1e-999", "1e"})
    {
        field.SetValue(bad);
        check(!draft.commit(apply) && field.IsClassSet("invalid") && commits == 1, "invalid submission");
    }
    draft.cancel();
    check(field.GetValue() == "1.00e-12" && !field.IsClassSet("invalid"), "cancel text");
    draft.begin(-0.);
    check(std::signbit(draft.read().value()), "negative zero lost");
    field.SetValue("0");
    check(draft.commit(apply) && commits == 2 && !std::signbit(observed), "zero sign change");
    const double original = 13. / 30.;
    draft.begin(original);
    check(draft.read() == original && draft.commit(apply) && commits == 2, "subframe round-trip");
    field.SetValue("0.4333333333333334");
    check(!draft.commit([](double) { return false; }) && field.IsClassSet("invalid"), "veto");
    field.SetDisabled(true);
    check(!draft.commit(apply) && commits == 2, "disabled write");
    field.SetDisabled(false);
    field.SetProperty("display", "none");
    view.update();
    check(!draft.commit(apply) && commits == 2, "hidden write");
    field.RemoveProperty("display");
    view.update();
    check(draft.commit(apply) && draft.commit(apply) && commits == 3 && observed != original &&
              float(observed) == float(original), "subframe edits quantized or duplicated");
}
} // namespace

int main()
try
{
    kit::Host host("InlayKit precision probe", "auto", false);
    auto *doc = host.context().LoadDocumentFromMemory(R"(
        <rml><head><style>
        body { width:100%; height:100%; margin:0; }
        #track { display:block; width:160px; height:24px; }
        </style></head><body>
        <canvas id="track"/><input id="value" type="text"/>
        </body></rml>)");
    check(doc != nullptr, "load failed");
    doc->Show();
    kit::View view(*doc);
    view.update();
    kit::Router router(host, *doc);
    gestures(host, router, view);
    decimals(view);
    std::cout << "PASS numeric rollback, mixed decimal, subframe precision and commit\n";
}
catch (const std::exception &e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
