#include <kit/ItemView.hpp>
#include <kit/Router.hpp>
#include <RmlUi/Core/ComputedValues.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_opengl_glext.h>
#include <iostream>

namespace
{
int failures = 0;
void expect(bool ok, const char *message)
{
    if (!ok)
    {
        ++failures;
        std::cerr << "FAIL " << message << '\n';
    }
}

struct PaintError {};

void checkFramebuffer(kit::Host &host)
{
    using Query = void(APIENTRY *)(GLenum, GLint *);
    const auto query = reinterpret_cast<Query>(SDL_GL_GetProcAddress("glGetIntegerv"));
    if (!query)
        throw std::runtime_error("GL queries unavailable");
    auto bindings = [&] {
        std::array<GLint, 2> result{};
        query(GL_READ_FRAMEBUFFER_BINDING, &result[0]);
        query(GL_DRAW_FRAMEBUFFER_BINDING, &result[1]);
        return result;
    };
    const auto original = bindings();
    expect(original[1] != 0, "expected RmlUi draw framebuffer");
    auto image = host.target(8, [&] { expect(bindings()[1] != original[1], "target not bound"); });
    expect(bindings() == original, "target lost framebuffer");
    try { host.target(8, [] { throw PaintError{}; }); }
    catch (const PaintError &) {}
    expect(bindings() == original, "throwing target lost framebuffer");
}

void checkFrames(kit::Host &host, kit::Canvas &area)
{
    auto start = [&](const char *snapshot = nullptr) {
        if (!host.begin(snapshot))
            throw std::runtime_error("Window minimized during lifetime probe");
    };
    auto stream = host.stream(8);
    const auto handle = stream.native;
    std::array<unsigned char, 8 * 8 * 4> pixels{};
    for (int i = 0; i < 3; ++i)
    {
        Rml::ReleaseTextures();
        expect(Rml::Texture(stream.texture).GetDimensions() == Rml::Vector2i(8, 8), "lost stream dimensions");
        start();
        if (host.gl())
            checkFramebuffer(host);
        expect(stream.native == handle, "stream allocation changed after cache eviction");
        host.upload(stream, pixels);
        area.paint = [&](kit::Canvas &c) { c.image(stream.texture, {}, {8, 8}); };
        host.end();
    }
    area.paint = [](kit::Canvas &c) {
        c.rect(0, 0, 4, 4, {255, 0, 0});
        throw PaintError{};
    };
    start(host.gl() ? nullptr : "discarded-frame.png");
    try { host.end(); expect(false, "paint exception swallowed"); }
    catch (const PaintError &) {}
    expect(!host.commands(), "failed paint retained commands");
    expect(!host.context().GetRenderManager().GetScissorRegion().Valid(), "failed paint retained clip");
    area.paint = {};
    start(host.gl() ? nullptr : "");
    bool failed = false;
    try { host.end(host.gl() ? "" : nullptr); }
    catch (const std::runtime_error &) { failed = true; }
    expect(failed && !host.commands(), "invalid snapshot did not clean up");
    start();
    host.end();
}

void exercise(kit::Host &host)
{
    auto &ctx = host.context();
    auto *doc = ctx.LoadDocumentFromMemory(R"(
        <rml><head><style>
        body { width:100%; height:100%; margin:0; --accent:#112233; }
        #items, #tree { display:block; position:absolute; width:360dp; height:180dp; top:40dp; }
        #items { left:10dp; background-color:var(--accent); }
        #tree { left:390dp; }
        .hidden { display:none; }
        </style></head><body>
        <input id="number" type="text"/><canvas id="items"/><canvas id="tree"/>
        </body></rml>)");
    if (!doc)
        throw std::runtime_error("Test document unavailable");
    doc->Show();
    kit::View view(*doc);
    auto &field = view.input("number");
    auto &area = view.canvas("items");
    auto &branch = view.canvas("tree");
    view.update();
    const int children = doc->GetNumChildren();
    checkFrames(host, area);
    auto background = [&] { return area.GetComputedValues().background_color(); };
    kit::Theme custom(true);
    custom.colors.accent = {12, 124, 87};
    view.theme(custom);
    view.update();
    expect(background() == Rml::Colourb(12, 124, 87) && view.colors.accent == custom.colors.accent,
           "custom RCSS and Canvas palette disagree");
    view.theme(false);
    view.update();
    expect(background() == Rml::Colourb(17, 34, 51), "preset failed to release overrides");
    kit::PropertyView fields;
    std::array<kit::PropertyView::Spec, 1> good{{{"number", -1, 1, .1f}}};
    fields.reset(view, good);
    auto *original = fields.find(&field);
    original->set(.5f);
    std::array bad{good.front(), good.front()};
    try { fields.reset(view, bad); expect(false, "accepted duplicate binding"); }
    catch (const std::invalid_argument &) {}
    expect(fields.find(&field) == original && original->read() == .5f, "failed reset lost binding");
    field.SetValue("nan");
    expect(!fields.validate() && ctx.GetFocusElement() == &field, "invalid focus");
    field.SetDisabled(true);
    expect(fields.validate() && !original->read(), "disabled field must not block validation");
    field.SetDisabled(false);
    field.SetClass("hidden", true);
    view.update();
    expect(fields.validate() && !original->read(), "hidden field must not block validation");
    field.SetClass("hidden", false);
    view.update();
    fields.reset(view, {});
    expect(!field.IsClassSet("numeric") && !field.IsClassSet("invalid"), "unbound numeric state");
    field.SetClass("numeric", true);
    fields.reset(view, good);
    fields.reset(view, {});
    expect(field.IsClassSet("numeric"), "removed application-owned class");

    {
        kit::Router router(host, *doc);
        auto *overlay = doc->AppendChild(doc->CreateElement("div"));
        auto *option = overlay->AppendChild(doc->CreateElement("button"));
        option->SetId("choice");
        kit::Popup popup(field, *overlay, {option});
        try { router.open(popup, 1); expect(false, "invalid popup index accepted"); }
        catch (const std::out_of_range &) {}
        expect(!router.modal() && !popup.open(), "failed popup changed modal state");
        router.open(popup);
        try { router.open(popup, -1); expect(false, "negative popup index accepted"); }
        catch (const std::out_of_range &) {}
        expect(router.modal() && popup.open(), "failed open dismissed previous popup");
        router.dismiss();

        std::array<unsigned char, 4> pixel{255, 255, 255, 255};
        auto image = host.rgba(1, pixel);
        bool originalPaint = false;
        branch.paint = [&](kit::Canvas &) { originalPaint = true; };
        try
        {
            kit::AssetPicker picker(field, area, *overlay,
                                    {{option, &branch, image}, {option, &area, {}}}, false);
            expect(false, "incomplete asset accepted");
        }
        catch (const std::invalid_argument &) {}
        branch.paint(branch);
        expect(originalPaint && !area.paint, "partial asset callbacks installed");
        branch.paint = {};
        doc->RemoveChild(overlay);
    }
    const std::array<kit::Row, 2> rows{{{"Group", 0}, {"Child", 1}}};
    for (int i = 0; i < 16; ++i)
    {
        kit::Router router(host, *doc);
        kit::Tree tree(branch);
        tree.bind(rows);
        view.updateTree(tree, 0);
        {
            kit::ItemView items(area);
            router.items = &items;
            items.bind({{7, "Cloud", "A"}, {3, "River", "B"}});
            items.update(view.colors, "", false);
            const auto gridLabels = area.GetNumChildren();
            items.mode = kit::ItemView::Details;
            items.update(view.colors, "", false);
            expect(gridLabels == 2 && area.GetNumChildren() == 4, "mode change did not rebuild labels");
            if (i % 2)
                items.menu(router, area);
            else
            {
                SDL_Event e{};
                e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                e.button.button = SDL_BUTTON_LEFT;
                const auto p = (area.GetAbsoluteOffset() + kit::Point{12, 12}) / SDL_GetWindowPixelDensity(host.window());
                e.button.x = p.x;
                e.button.y = p.y;
                router.dispatch(e);
                expect(host.captured(), "capture not started");
            }
        }
        expect(!router.items && !area.paint, "dangling view binding");
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.key = SDLK_RETURN;
        router.dispatch(e);
        e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
        router.dispatch(e);
        expect(!host.captured() && !router.modal(), "focus loss retained capture or modal");
        if (host.begin())
        {
            auto texture = host.stream(4);
            std::array<unsigned char, 64> pixels{};
            host.upload(texture, pixels);
            host.end();
            expect(!host.commands(), "command buffer outlived frame");
        }
    }
    expect(!area.GetNumChildren() && !area.IsClassSet("kitBrowser"), "retained item markup");
    expect(!branch.GetNumChildren(), "retained tree labels");
    expect(doc->GetNumChildren() == children, "retained menu overlay or drag badge");
    doc->Close();
    ctx.Update();
}
}

int main(int argc, char **argv)
try
{
    for (int generation = 0; generation < 2; ++generation)
    {
        kit::Host host("InlayKit lifetime probe", argc > 1 ? argv[1] : "auto", false);
        exercise(host);
    }
    return failures ? 1 : 0;
}
catch (const std::exception &e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
