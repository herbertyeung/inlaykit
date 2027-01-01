#include "RmlUi_Platform_SDL.h"
#include "backends/Backend.hpp"
#include <algorithm>
#include <kit/Host.hpp>
#include <stdexcept>

namespace kit
{
namespace
{
using detail::check;
struct System final : SystemInterface_SDL
{
    SDL_Window *window;
    explicit System(SDL_Window *w) : SystemInterface_SDL(w), window(w) {}
    SDL_Cursor *horizontal = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
    SDL_Cursor *vertical = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
    ~System() override
    {
        SDL_DestroyCursor(horizontal);
        SDL_DestroyCursor(vertical);
    }
    void SetMouseCursor(const Rml::String &name) override
    {
        if (name == "ew-resize")
            SDL_SetCursor(horizontal);
        else if (name == "ns-resize")
            SDL_SetCursor(vertical);
        else
            SystemInterface_SDL::SetMouseCursor(name);
    }
    void ActivateKeyboard(Point caret, float height) override
    {
        const float density = SDL_GetWindowPixelDensity(window);
        SystemInterface_SDL::ActivateKeyboard(caret / density, height / density);
    }
};
} // namespace

struct Host::Impl
{
    SDL_Window *window = nullptr;
    float previewScale = 0;
    Rml::Vector2i preferred, minimum;
    std::vector<FontFace> fonts;
    bool fontsLoaded = false;
    std::function<void(bool)> finish;
    std::unique_ptr<detail::Backend> backend;
    std::unique_ptr<System> system;
    TextInputMethodEditor_SDL ime;
    struct CanvasFactory final : Rml::ElementInstancerGeneric<Canvas>
    {
        std::exception_ptr error;
        Rml::ElementPtr InstanceElement(Rml::Element *parent, const Rml::String &tag,
                                        const Rml::XMLAttributes &attributes) override
        {
            auto element = Rml::ElementInstancerGeneric<Canvas>::InstanceElement(parent, tag, attributes);
            static_cast<Canvas *>(element.get())->frameError = &error;
            return element;
        }
    } factory;
    bool inFrame = false;
    Rml::Context *ui = nullptr;
    bool initialized = false, editing = false, pressed = false;
    Rml::ObserverPtr<Rml::Element> owner;
    Rml::ObserverPtr<Rml::Element> space;
    void drag(Point screen)
    {
        auto p = screen - space->GetAbsoluteOffset();
        auto width = std::max(1.f, space->GetClientWidth()), height = std::max(1.f, space->GetClientHeight());
        move({std::clamp(p.x / width, 0.f, 1.f), std::clamp(p.y / height, 0.f, 1.f)});
    }
    std::function<void(Point)> move;
    ~Impl()
    {
        owner.reset();
        space.reset();
        if (backend)
            backend->finishPending();
        if (initialized)
            Rml::Shutdown();
        system.reset();
        backend.reset();
        if (window)
            SDL_DestroyWindow(window);
        SDL_Quit();
    }
};
Host::Host(const char *title, const std::string &backend, bool benchmark, Rml::Vector2i preferred)
    : Host(title, HostOptions{backend, benchmark, preferred})
{}
Host::Host(const char *title, HostOptions options)
    : impl(std::make_unique<Impl>())
{
    auto &s = *impl;
    const auto &backend = options.backend;
    const auto preferred = options.preferred;
    const bool benchmark = options.benchmark;
    if (options.dpi != 0 && !(options.dpi >= .75f && options.dpi <= 2.f))
        throw std::invalid_argument("DPI preview range");
    if (options.minimum.x <= 0 || options.minimum.y <= 0 || preferred.x <= 0 || preferred.y <= 0)
        throw std::invalid_argument("Invalid window dimensions");
    s.minimum = options.minimum;
    s.fonts = std::move(options.fonts);
    s.previewScale = options.dpi;
    SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");
    check(SDL_Init(SDL_INIT_VIDEO));
    bool useGL = backend == "gl";
    if (useGL)
    {
#ifdef KIT_GL3
        detail::configureGl();
#else
        throw std::invalid_argument("InlayKit was built without GL3");
#endif
    }
    float scale = s.previewScale > 0 ? s.previewScale : SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    s.preferred = preferred;
    SDL_Rect bounds{};
    check(SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &bounds));
    s.window = SDL_CreateWindow(title, std::min(bounds.w, int(preferred.x * scale)),
                                std::min(bounds.h - 48, int(preferred.y * scale)),
                                SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
                                    (useGL ? SDL_WINDOW_OPENGL : 0));
    check(s.window != nullptr);
    SDL_SetWindowMinimumSize(s.window, std::min(bounds.w, int(s.minimum.x * scale)),
                            std::min(bounds.h - 48, int(s.minimum.y * scale)));
    s.system = std::make_unique<System>(s.window);
#ifdef KIT_GL3
    if (useGL)
        s.backend = detail::makeGl(s.window, benchmark);
    else
#endif
        s.backend = detail::makeGpu(s.window, backend, benchmark);
    Rml::SetSystemInterface(s.system.get());
    Rml::SetTextInputHandler(&s.ime);
    Rml::SetRenderInterface(s.backend->renderer());
    s.initialized = Rml::Initialise();
    if (!s.initialized)
        throw std::runtime_error("RmlUi initialization failed");
    Rml::Factory::RegisterElementInstancer("canvas", &s.factory);
    s.ui = Rml::CreateContext("studio", {1, 1});
    if (!s.ui)
        throw std::runtime_error("RmlUi context creation failed");
    resize();
}
Host::~Host() = default;
Rml::Context &Host::context() const
{
    return *impl->ui;
}
static void loadFonts(const std::vector<FontFace> &faces)
{
    if (!faces.empty())
    {
        for (const auto &face : faces)
            if (!Rml::LoadFontFace(face.path, face.family, Rml::Style::FontStyle::Normal, face.weight, face.fallback))
                throw std::runtime_error("Cannot load font " + face.path);
        return;
    }
#ifdef _WIN32
    const char *root = std::getenv("WINDIR");
    if (!root)
        throw std::runtime_error("WINDIR unavailable");
    auto fonts = std::string(root) + "/Fonts/";
    Rml::LoadFontFace(fonts + "segmdl2.ttf", "icons", Rml::Style::FontStyle::Normal,
                      Rml::Style::FontWeight::Normal);
    using namespace Rml::Style;
    if (!Rml::LoadFontFace(fonts + "segoeui.ttf", "studio", FontStyle::Normal, FontWeight::Normal) ||
        !Rml::LoadFontFace(fonts + "segoeuib.ttf", "studio", FontStyle::Normal, FontWeight::Bold) ||
        !Rml::LoadFontFace(fonts + "msyh.ttc", true))
        throw std::runtime_error("Install Segoe UI and Microsoft YaHei system fonts");
#endif
}
Rml::ElementDocument &Host::loadDocument(const std::string &rml)
{
    if (!impl->fontsLoaded)
    {
        loadFonts(impl->fonts);
        impl->fontsLoaded = true;
    }
    auto *doc = context().LoadDocument(std::string(SDL_GetBasePath()) + rml);
    if (!doc)
        throw std::runtime_error("Cannot open " + rml);
    doc->Show();
    return *doc;
}
SDL_Window *Host::window() const
{
    return impl->window;
}
bool Host::gl() const
{
    return !device();
}
SDL_GPUDevice *Host::device() const
{
    return impl->backend->gpu();
}
SDL_GPUCommandBuffer *Host::commands() const
{
    return impl->backend->frame();
}
std::string Host::driver() const
{
    return impl->backend->driver();
}
void Host::resize()
{
    int w, h;
    check(SDL_GetWindowSizeInPixels(window(), &w, &h));
    if (w > 0 && h > 0)
        context().SetDimensions({w, h});
    context().SetDensityIndependentPixelRatio(impl->previewScale > 0 ? impl->previewScale
                                                                     : SDL_GetWindowDisplayScale(window()));
}
void Host::previewDpi(float scale)
{
    if (scale != 0 && !(scale >= .75f && scale <= 2.f))
        throw std::invalid_argument("DPI preview range");
    cancel();
    impl->previewScale = scale;
    auto *w = window();
    float ratio = (scale > 0 ? scale : SDL_GetWindowDisplayScale(w)) / SDL_GetWindowPixelDensity(w);
    SDL_Rect bounds{};
    check(SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(w), &bounds));
    int width = std::min(bounds.w, int(impl->preferred.x * ratio)),
        height = std::min(bounds.h - 48, int(impl->preferred.y * ratio));
    check(SDL_SetWindowMinimumSize(w, std::min(width, int(impl->minimum.x * ratio)),
                                   std::min(height, int(impl->minimum.y * ratio))));
    check(SDL_SetWindowSize(w, width, height));
    SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_SyncWindow(w);
    resize();
}
bool Host::begin(const char *gpuSnapshot)
{
    if (impl->inFrame)
        throw std::logic_error("Frame already active");
    if (SDL_GetWindowFlags(window()) & SDL_WINDOW_MINIMIZED)
        return false;
    try
    {
        impl->inFrame = impl->backend->begin(context().GetDimensions(), gpuSnapshot);
        return impl->inFrame;
    }
    catch (...)
    {
        impl->backend->finishPending();
        throw;
    }
}
void Host::end(const char *glSnapshot)
{
    if (!impl->inFrame)
        throw std::logic_error("No active frame");
    try
    {
        context().Render();
        if (impl->factory.error)
            std::rethrow_exception(impl->factory.error);
        impl->backend->end(context().GetDimensions(), glSnapshot);
        impl->inFrame = false;
    }
    catch (...)
    {
        impl->factory.error = nullptr;
        impl->inFrame = false;
        impl->backend->finishPending();
        throw;
    }
}
void Host::capture(Rml::Element &owner, std::function<void(Point)> move, Rml::Element *coordinates,
                   std::function<void(bool)> finish)
{
    if (captured())
        cancel();
    impl->finish = std::move(finish);
    impl->owner = owner.GetObserverPtr();
    impl->space = (coordinates ? coordinates : &owner)->GetObserverPtr();
    impl->move = std::move(move);
    SDL_CaptureMouse(true);
    owner.Focus();
}
bool Host::captured() const
{
    return impl->owner && impl->space;
}
bool Host::composing() const
{
    return impl->editing;
}
void Host::cancel()
{
    auto &s = *impl;
    auto finish = std::exchange(s.finish, {});
    bool alive = captured();
    const bool release = s.pressed || alive || finish || s.move;
    s.owner.reset();
    s.space.reset();
    s.move = {};
    if (s.pressed)
    {
        s.pressed = false;
        context().ProcessMouseMove(-1, -1, 0);
        context().ProcessMouseButtonUp(0, 0);
    }
    if (release)
        SDL_CaptureMouse(false);
    if (alive && finish)
        finish(false);
}
void Host::route(SDL_Event e)
{
    auto &s = *impl;
    if (e.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED || e.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED)
    {
        cancel();
        resize();
        float ratio = context().GetDensityIndependentPixelRatio() / SDL_GetWindowPixelDensity(window());
        SDL_SetWindowMinimumSize(window(), int(s.minimum.x * ratio), int(s.minimum.y * ratio));
        return;
    }
    if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST || e.type == SDL_EVENT_WINDOW_MINIMIZED)
    {
        cancel();
        if (s.editing)
        {
            SDL_TextEditingEvent clear{};
            clear.text = "";
            s.ime.HandleEdit(clear);
        }
        s.editing = false;
        if (auto *focus = context().GetFocusElement())
            focus->Blur();
        context().ProcessMouseLeave();
        return;
    }
    if (e.type == SDL_EVENT_TEXT_EDITING)
    {
        if (SDL_TextInputActive(window()))
        {
            s.editing = e.edit.text && e.edit.text[0];
            s.ime.HandleEdit(e.edit);
        }
        return;
    }
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP)
    {
        if (e.button.button != SDL_BUTTON_LEFT)
            return;
        s.pressed = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        float density = SDL_GetWindowPixelDensity(window());
        context().ProcessMouseMove(int(e.button.x * density), int(e.button.y * density),
                                   RmlSDL::GetKeyModifierState());
        if (!s.pressed)
        {
            if (captured())
                s.drag(Point{e.button.x, e.button.y} * density);
            auto finish = std::exchange(s.finish, {});
            bool alive = captured();
            cancel();
            if (alive && finish)
                finish(true);
        }
    }
    if (e.type == SDL_EVENT_MOUSE_MOTION && captured())
    {
        Point screen = Point{e.motion.x, e.motion.y} * SDL_GetWindowPixelDensity(window());
        s.drag(screen);
        return;
    }
    RmlSDL::InputEventHandler(&context(), window(), e);
}
Rml::CallbackTexture Host::rgba(int side, std::span<const unsigned char> pixels)
{
    if (side < 1 || pixels.size() != size_t(side) * side * 4)
        throw std::invalid_argument("Invalid RGBA buffer");
    return context().GetRenderManager().MakeCallbackTexture(
        [side, bytes = std::vector<unsigned char>(pixels.begin(), pixels.end())](
            const Rml::CallbackTextureInterface &out) {
            return out.GenerateTexture({bytes.data(), bytes.size()}, {side, side});
        });
}
Host::Stream Host::stream(int side, bool renderTarget)
{
    if (side < 1 || side > 8192)
        throw std::invalid_argument("Invalid stream size");
    Stream result;
    result.side = side;
    auto lease = impl->backend->makeStream(side, renderTarget);
    result.native = lease->id;
    result.texture = context().GetRenderManager().MakeCallbackTexture(
        [lease = std::move(lease), side](const Rml::CallbackTextureInterface &out) {
            out.SetTextureHandle(lease->id, {side, side});
            return true;
        });
    (void)Rml::Texture(result.texture).GetDimensions();
    return result;
}
void Host::upload(const Stream &stream, std::span<const unsigned char> rgba)
{
    if (!stream.texture || rgba.size() != size_t(stream.side) * stream.side * 4)
        throw std::invalid_argument("Invalid stream upload");
    impl->backend->upload(stream, rgba);
}
Rml::CallbackTexture Host::target(int side, const std::function<void()> &drawGL)
{
    if (!gl() || side < 1)
        throw std::invalid_argument("Requires GL target");
    auto output = stream(side);
    impl->backend->draw(output.native, drawGL);
    return std::move(output.texture);
}
} // namespace kit
