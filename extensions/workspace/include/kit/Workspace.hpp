#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <functional>
#include <kit/Router.hpp>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace kit
{
// UI-thread only. The image is borrowed only for show(). Keep the splash
// visible until the main window has presented its first complete frame.
class SplashWindow
{
    SDL_WindowID id = 0;
    bool video = false;

  public:
    SplashWindow() = default;
    SplashWindow(const SplashWindow &) = delete;
    SplashWindow &operator=(const SplashWindow &) = delete;
    ~SplashWindow() { close(); }
    SDL_WindowID windowId() const { return id; }
    static constexpr int fit(int width, int height, int preferredWidth)
    {
        return std::min({width / 16, height / 9, preferredWidth / 16});
    }
    bool show(const char *title, SDL_Surface &image, int preferredWidth)
    {
        close();
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
            return false;
        // Stage ownership locally so a failed show is immediately retryable.
        SplashWindow pending;
        pending.video = true;
        SDL_Rect display{};
        if (!SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &display))
            return false;
        const int unit = fit(display.w, display.h, preferredWidth);
        if (unit <= 0)
            return false;
        const int w = unit * 16, h = unit * 9;
        auto *window = SDL_CreateWindow(title, w, h, SDL_WINDOW_HIDDEN | SDL_WINDOW_BORDERLESS |
                                         SDL_WINDOW_UTILITY | SDL_WINDOW_NOT_FOCUSABLE);
        if (!window)
            return false;
        pending.id = SDL_GetWindowID(window);
        if (!pending.id)
        {
            SDL_DestroyWindow(window);
            return false;
        }
        // Some compositors place top-level windows themselves. Centering is only a request.
        (void)SDL_SetWindowPosition(window, display.x + (display.w - w) / 2, display.y + (display.h - h) / 2);
        auto *surface = SDL_GetWindowSurface(window);
        if (!surface || !SDL_BlitSurfaceScaled(&image, nullptr, surface, nullptr, SDL_SCALEMODE_LINEAR))
            return false;
        if (!SDL_UpdateWindowSurface(window) || !SDL_ShowWindow(window) || !SDL_UpdateWindowSurface(window))
            return false;
        id = std::exchange(pending.id, 0);
        video = std::exchange(pending.video, false);
        return true;
    }
    void close()
    {
        if (video && SDL_WasInit(SDL_INIT_VIDEO))
        {
            if (id)
                if (auto *window = SDL_GetWindowFromID(id))
                    SDL_DestroyWindow(window);
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
        id = 0;
        video = false;
    }
};

// Locations use fractions of the viewport. Sizes and docking tolerances use dp.
struct Toolbar
{
    enum Dock
    {
        Floating,
        Top,
        Bottom,
        Left,
        Right
    } dock = Top;
    float x = 0, y = 0;
    bool vertical = false, automatic = true, labels = false, locked = false;
    bool operator==(const Toolbar &) const = default;

    void align(Dock side)
    {
        dock = side;
        if (automatic && side != Floating)
            vertical = side == Left || side == Right;
    }
    void move(Point cursor, Point offset, Point size, float dp)
    {
        if (locked || size.x <= 0 || size.y <= 0)
            return;
        auto desired = (cursor - offset) / size;
        x = std::clamp(desired.x, 0.f, 1.f);
        y = std::clamp(desired.y, 0.f, 1.f);
        std::array distances{cursor.y, size.y - cursor.y, cursor.x, size.x - cursor.x};
        auto nearest = std::ranges::min_element(distances);
        align(*nearest <= 26 * dp ? Dock(1 + int(nearest - distances.begin())) : Floating);
    }
};

struct ToolRect
{
    float x, y, w, h;
    static constexpr float gap = 6, inset = 8;
    bool overlaps(ToolRect b) const
    {
        return x < b.x + b.w + gap && x + w + gap > b.x && y < b.y + b.h + gap && y + h + gap > b.y;
    }
    void place(Rml::Element &el) const
    {
        auto set = [&](const char *key, float v) { el.SetProperty(key, std::format("{:.1f}dp", v)); };
        set("left", x);
        set("top", y);
        set("width", w);
        set("height", h);
    }
    static std::optional<ToolRect> fit(Point size, Point extent, const Toolbar &bar,
                                       std::span<const ToolRect> occupied)
    {
        float right = size.x - extent.x - inset, bottom = size.y - extent.y - inset;
        if (right < inset || bottom < inset)
            return {};
        float x = std::clamp(bar.x * size.x, inset, right), y = std::clamp(bar.y * size.y, inset, bottom);
        if (bar.dock == Toolbar::Left)
            x = inset;
        if (bar.dock == Toolbar::Right)
            x = right;
        if (bar.dock == Toolbar::Top)
            y = inset;
        if (bar.dock == Toolbar::Bottom)
            y = bottom;
        std::vector<float> xs{x, inset, right}, ys{y, inset, bottom};
        for (auto b : occupied)
        {
            xs.insert(xs.end(), {b.x + b.w + gap, b.x - extent.x - gap});
            ys.insert(ys.end(), {b.y + b.h + gap, b.y - extent.y - gap});
        }
        float cost = 1e20f;
        std::optional<ToolRect> best;
        for (float u : xs)
            for (float v : ys)
            {
                if (u < inset || u > right || v < inset || v > bottom)
                    continue;
                ToolRect candidate{u, v, extent.x, extent.y};
                if (std::ranges::any_of(occupied, [&](auto b) { return candidate.overlaps(b); }))
                    continue;
                auto score = std::hypot(u - x, v - y);
                if (((bar.dock == Toolbar::Left || bar.dock == Toolbar::Right) && u != x) ||
                    ((bar.dock == Toolbar::Top || bar.dock == Toolbar::Bottom) && v != y))
                    score += size.x + size.y;
                if (score < cost)
                {
                    best = candidate;
                    cost = score;
                }
            }
        return best;
    }
};

struct ToolbarLayout
{
    ToolRect box;
    int columns;
    float width;
    bool captions;
    static std::optional<ToolbarLayout> fit(Point size, const Toolbar &bar, int count, float textWidth,
                                            std::span<const ToolRect> occupied)
    {
        for (bool labels : {true, false})
        {
            if (labels && !bar.labels)
                continue;
            // The caption sits inside the button's two 1dp borders.
            constexpr float iconWidth = 31.f;
            constexpr float buttonWidth = iconWidth + 2.f;
            // At fractional DPI the two borders can round up by one pixel in total.
            constexpr float captionInset = 2.f, borderRounding = 1.f;
            const float width = labels ? buttonWidth + captionInset + borderRounding + std::ceil(textWidth)
                                       : buttonWidth;
            for (int n = 1; n <= count; ++n)
            {
                int cols = bar.vertical ? n : count - n + 1;
                int rows = (count + cols - 1) / cols;
                Point extent{cols * (width + 3) + 7 + (bar.vertical ? 0.f : 17.f),
                             rows * 34.f + 7 + (bar.vertical ? 17.f : 0.f)};
                if (auto box = ToolRect::fit(size, extent, bar, occupied))
                    return ToolbarLayout{*box, cols, width, labels};
            }
        }
        return {};
    }
};

// Borrow the host's controls and state on the UI thread. They must outlive
// any capture or menu callback, as with Host::capture and MenuBar::context.
struct ToolbarGroup
{
    Rml::Element &group;
    Canvas &grip;
    Toolbar &bar;
    void bindGrip(View &ui) const
    {
        grip.paint = [&state = bar, &ui](Canvas &canvas) {
            auto center = canvas.size() * .5f;
            float dp = canvas.GetContext()->GetDensityIndependentPixelRatio();
            if (state.locked)
            {
                canvas.arc(center - Point(0, 2 * dp), 3 * dp, 180, 360, 1.5f * dp, ui.colors.muted);
                canvas.rect(center.x - 4 * dp, center.y - dp, 8 * dp, 6 * dp, ui.colors.muted);
                return;
            }
            auto color = canvas.IsPseudoClassSet("hover") ? ui.colors.accent : ui.colors.muted;
            for (float a : {-2.f, 2.f})
                for (float b : {-5.f, 0.f, 5.f})
                    canvas.circle(center + (state.vertical ? Point(b, a) : Point(a, b)) * dp, 1.25f * dp,
                                  color);
        };
    }
    bool layout(Point size, float textWidth, std::span<Rml::Element *const> buttons,
                std::vector<ToolRect> &occupied) const
    {
        if (group.IsClassSet("hidden"))
            return true;
        auto l = ToolbarLayout::fit(size, bar, int(buttons.size()), textWidth, occupied);
        if (!l)
            return false;
        group.SetClass("icons", !l->captions);
        group.SetClass("locked", bar.locked);
        l->box.place(group);
        occupied.push_back(l->box);
        bool vertical = bar.vertical;
        auto handle = vertical ? ToolRect{3, 2, l->box.w - 8, 17} : ToolRect{2, 3, 17, l->box.h - 8};
        handle.place(grip);
        for (int k = 0; k < int(buttons.size()); ++k)
            ToolRect{4 + (vertical ? 0.f : 17.f) + (k % l->columns) * (l->width + 3),
                     4 + (vertical ? 17.f : 0.f) + (k / l->columns) * 34.f, l->width, 31}
                .place(*buttons[k]);
        return true;
    }
    void drag(Host &host, View &ui, Canvas &viewport, Point start, std::function<void()> save) const
    {
        if (bar.locked)
            return;
        auto offset = start - group.GetAbsoluteOffset();
        auto original = bar;
        group.SetClass("dragging", true);
        host.capture(
            grip,
            [self = *this, &ui, &viewport, offset, start, original](Point q) {
                float dp = viewport.GetContext()->GetDensityIndependentPixelRatio();
                auto p = q * viewport.size();
                if ((p + viewport.GetAbsoluteOffset() - start).Magnitude() < 3 * dp)
                    self.bar = original;
                else
                    self.bar.move(p, offset, viewport.size(), dp);
                ui.invalidate();
            },
            &viewport,
            [self = *this, &ui, original, save = std::move(save)](bool ok) {
                self.group.SetClass("dragging", false);
                if (!ok)
                    self.bar = original;
                else if (self.bar != original && save)
                    save();
                ui.invalidate();
            });
    }
    void menu(MenuBar &menus, Point position, View &ui, Canvas &viewport, Toolbar defaults,
              const std::function<std::string(const char *)> &tr, std::function<void()> save) const
    {
        auto radio = [&](const char *key, bool selected) {
            return Action{key, tr(key), 0, false, true, Action::Radio, selected};
        };
        Menu choices{radio("barAuto", bar.automatic),
                     radio("barRow", !bar.automatic && !bar.vertical),
                     radio("barColumn", !bar.automatic && bar.vertical),
                     {},
                     radio("barIcons", !bar.labels),
                     radio("barLabels", bar.labels),
                     {},
                     {"barLock", tr("barLock"), 0, false, true, Action::Check, bar.locked},
                     {"barReset", tr("barReset")}};
        menus.context(
            position, std::move(choices),
            [self = *this, &ui, &viewport, defaults, save = std::move(save)](const std::string &key) {
                auto &state = self.bar;
                if (key == "barReset")
                    state = defaults;
                else if (key == "barLock")
                {
                    state.locked = !state.locked;
                    if (state.locked && viewport.size().x > 0 && viewport.size().y > 0)
                    {
                        auto at =
                            (self.group.GetAbsoluteOffset() - viewport.GetAbsoluteOffset()) / viewport.size();
                        state.x = std::clamp(at.x, 0.f, 1.f);
                        state.y = std::clamp(at.y, 0.f, 1.f);
                    }
                }
                else if (key == "barLabels" || key == "barIcons")
                    state.labels = key == "barLabels";
                else
                {
                    state.automatic = key == "barAuto";
                    if (!state.automatic)
                        state.vertical = key == "barColumn";
                    else
                        state.align(state.dock);
                }
                if (save)
                    save();
                ui.invalidate();
            });
    }
};

// One input per wrapper. Stepping changes only the draft text; the caller owns submission.
class NumberSteppers
{
    std::unordered_map<std::string, double> steps;
    static bool adjust(Rml::ElementFormControlInput &field, double delta)
    {
        if (field.IsDisabled() || !field.IsVisible(true))
            return true;
        field.Focus();
        const auto text = field.GetValue();
        const auto next = shifted(text, delta);
        if (next)
            field.SetValue(*next);
        return true;
    }

  public:
    static std::optional<std::string> shifted(std::string_view text, double delta)
    {
        if (text.empty())
            return {};
        double value = 0;
        const auto end = text.data() + text.size();
        const auto [ptr, error] = std::from_chars(text.data(), end, value);
        if (error != std::errc{} || ptr != end || !std::isfinite(value + delta))
            return {};
        return std::format("{}", value + delta);
    }

    void bind(View &ui, const std::string &id, double step)
    {
        auto &field = ui.input(id);
        auto *box = field.GetParentNode();
        if (!box || box->GetNumChildren() != 1 || !std::isfinite(step) || step <= 0 || steps.contains(id))
            throw std::invalid_argument("Invalid number stepper: " + id);
        box->SetClass("kitNumber", true);
        for (bool up : {true, false})
        {
            auto button = field.GetOwnerDocument()->CreateElement("button");
            button->SetId((up ? "kitUp_" : "kitDn_") + id);
            button->SetClassNames(up ? "icon kitStep kitUp" : "icon kitStep kitDown");
            button->SetInnerRML(up ? "&#xE70E;" : "&#xE70D;");
            box->AppendChild(std::move(button));
        }
        steps.emplace(id, step);
    }

    bool command(View &ui, const std::string &id) const
    {
        const bool up = id.starts_with("kitUp_");
        if (!up && !id.starts_with("kitDn_"))
            return false;
        auto it = steps.find(id.substr(6));
        return it != steps.end() && adjust(ui.input(it->first), up ? it->second : -it->second);
    }

    bool key(View &ui, Host &host, const SDL_Event &event) const
    {
        if (event.type != SDL_EVENT_KEY_DOWN || host.composing() ||
            (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI | SDL_KMOD_SHIFT)) ||
            (event.key.key != SDLK_UP && event.key.key != SDLK_DOWN))
            return false;
        auto *field = host.context().GetFocusElement();
        if (!field)
            return false;
        auto it = steps.find(field->GetId());
        return it != steps.end() && adjust(ui.input(it->first), event.key.key == SDLK_UP ? it->second : -it->second);
    }
};

// A modal form keeps Popup's focus order, Escape and explicit command handling.
// Stop non-command clicks at the overlay before the document router sees them.
class Dialog : public Popup, private Rml::EventListener
{
    void ProcessEvent(Rml::Event &event) override
    {
        for (auto *node = event.GetTargetElement(); node && node != &layer(); node = node->GetParentNode())
        {
            if (node->GetTagName() != "button")
                continue;
            if (contains(node->GetId()) && !node->HasAttribute("disabled") && !node->IsClassSet("disabled"))
                return;
            break;
        }
        event.StopPropagation();
    }

  public:
    Dialog(Rml::Element &trigger, Rml::Element &overlay, std::vector<Rml::Element *> options)
        : Popup(trigger, overlay, std::move(options))
    {
        overlay.AddEventListener("click", this);
    }
    ~Dialog() override { layer().RemoveEventListener("click", this); }
    Dialog(const Dialog &) = delete;
    Dialog &operator=(const Dialog &) = delete;

    // Reveal a registered error target after layout, without moving the fixed footer.
    bool locate(const std::string &id)
    {
        if (!open() || !contains(id))
            return false;
        layer().GetOwnerDocument()->UpdateDocument();
        focus(id);
        auto *field = layer().GetElementById(id);
        if (!field || highlighted() != id || field != layer().GetContext()->GetFocusElement())
            return false;
        field->ScrollIntoView();
        return true;
    }

    static constexpr bool preservesForm(SDL_EventType type)
    {
        return type == SDL_EVENT_WINDOW_FOCUS_LOST || type == SDL_EVENT_WINDOW_MINIMIZED ||
               type == SDL_EVENT_WINDOW_DISPLAY_CHANGED || type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
               type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED;
    }

    // For a router whose forms are Dialogs. Menus remain transient.
    static bool routeWindowEvent(Host &, Router &router, const SDL_Event &event)
    {
        if (!router.modal() || (!preservesForm(static_cast<SDL_EventType>(event.type)) &&
                                event.type != SDL_EVENT_WINDOW_RESTORED && event.type != SDL_EVENT_WINDOW_FOCUS_GAINED))
            return false;
        router.dispatchForm(event);
        return true;
    }
};

// Prevent an input click from bubbling to the scrim as an outside click.
// Install on a form field inside Popup, and destroy before the document.
class PopupField final : private Rml::EventListener
{
    Rml::ElementFormControlInput &field;
    Popup &popup;
    void ProcessEvent(Rml::Event &e) override
    {
        popup.focus(field.GetId());
        e.StopPropagation();
    }

  public:
    PopupField(Rml::ElementFormControlInput &input, Popup &dialog) : field(input), popup(dialog)
    {
        field.AddEventListener("click", this);
    }
    ~PopupField() override
    {
        field.RemoveEventListener("click", this);
    }
    PopupField(const PopupField &) = delete;
    PopupField &operator=(const PopupField &) = delete;
    bool route(Host &host, const SDL_Event &e)
    {
        if (!popup.open() || host.context().GetFocusElement() != &field || e.type != SDL_EVENT_KEY_DOWN)
            return false;
        if (!host.composing() && (e.key.key == SDLK_ESCAPE || e.key.key == SDLK_TAB ||
                                  e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER))
            return false;
        host.route(e);
        return true;
    }
    void skipHidden(View &ui, const SDL_Event &e)
    {
        if (!popup.open() || e.type != SDL_EVENT_KEY_DOWN)
            return;
        auto key = e.key.key;
        if (key != SDLK_TAB && key != SDLK_UP && key != SDLK_DOWN && key != SDLK_LEFT && key != SDLK_RIGHT)
            return;
        bool reverse =
            key == SDLK_UP || key == SDLK_LEFT || (key == SDLK_TAB && (e.key.mod & SDL_KMOD_SHIFT));
        auto first = popup.highlighted();
        while (!popup.highlighted().empty() && !ui.get(popup.highlighted()).IsVisible(true))
        {
            popup.step(reverse ? -1 : 1);
            if (popup.highlighted() == first)
                break;
        }
    }
};
} // namespace kit
