#include "Eligibility.hpp"
#include <RmlUi/Core/ElementInstancer.h>
#include <algorithm>
#include <format>
#include <kit/Menu.hpp>

namespace kit
{
namespace
{
// Options live on the owned overlay, leaving MenuBar and Action layouts unchanged.
struct MenuLayer final : Rml::Element
{
    using Element::Element;
    MenuBar::Decorator decorate;
};
float menuWidth(Rml::Element *layer)
{
    auto *ctx = layer->GetContext();
    return std::min(static_cast<MenuLayer *>(layer)->decorate ? 332.f : 252.f,
                    ctx->GetDimensions().x / ctx->GetDensityIndependentPixelRatio());
}
float height(const Action &a)
{
    return a.title.empty() ? 9.f : 29.f;
}
float top(const Menu &rows, int end, int first)
{
    float y = 5;
    for (int i = first; i < end; ++i)
        y += height(rows[i]);
    return y;
}
bool selectable(const Action &a)
{
    return !a.title.empty() && a.enabled && a.mark != Action::Heading;
}
std::string rowId(size_t level, int index)
{
    return std::format("kitMenu{}_{}", level, index);
}
std::string match(const Menu &items, SDL_Keycode key, bool ctrl, bool shift, const MenuBar::Decorator &style)
{
    for (auto &a : items)
        if (selectable(a))
        {
            if (a.key && a.key == key && ctrl == a.ctrl && shift == (style && style(a).shift))
                return a.id;
            if (auto id = match(a.children, key, ctrl, shift, style); !id.empty())
                return id;
        }
    return {};
}
} // namespace
std::string Action::shortcut() const
{
    if (!children.empty())
        return "›";
    if (!key)
        return {};
    return std::string(ctrl ? "Ctrl+" : "") + SDL_GetKeyName(key);
}
MenuBar::MenuBar(Rml::ElementDocument &root) : doc(root)
{
    static Rml::ElementInstancerGeneric<MenuLayer> factory;
    auto overlay = factory.InstanceElement(&doc, "div", {});
    overlay->SetInstancer(&factory);
    layer = doc.AppendChild(std::move(overlay))->GetObserverPtr();
    layer->SetClassNames("overlay kitMenus hidden");
}
void MenuBar::decorate(Decorator fn)
{
    dismiss();
    static_cast<MenuLayer *>(layer.get())->decorate = std::move(fn);
}
MenuBar::~MenuBar()
{
    if (!layer)
        return;
    if (!trigger.empty())
        if (auto *button = doc.GetElementById(trigger))
            button->SetClass("chosen", false);
    if (auto *parent = layer->GetParentNode())
        parent->RemoveChild(layer.get());
}
void MenuBar::dismiss()
{
    if (!active())
        return;
    if (auto *button = doc.GetElementById(trigger); !trigger.empty() && button)
        button->SetClass("chosen", false);
    trigger.clear();
    stack.clear();
    run = {};
    layer->SetClass("hidden", true);
    layer->SetInnerRML("");
    doc.GetContext()->Update();
}
void MenuBar::context(Point screen, Menu rows, std::function<void(const std::string &)> fn)
{
    dismiss();
    if (rows.empty())
        return;
    run = std::move(fn);
    stack.push_back({std::move(rows), screen / doc.GetContext()->GetDensityIndependentPixelRatio()});
    layer->SetClass("hidden", false);
    render();
}
void MenuBar::open(const std::string &id)
{
    auto *button = doc.GetElementById(id);
    if (!build || !detail::enabled(button))
        return;
    button->Focus(true);
    context(button->GetAbsoluteOffset(Rml::BoxArea::Border) + Point{0, button->GetOffsetHeight()}, build(id),
            execute);
    if (!active())
        return;
    trigger = id;
    button->SetClass("chosen", true);
    step(1);
}
void MenuBar::highlight(int index)
{
    if (active() && index >= 0 && index < int(stack.front().rows.size()))
        select(0, index, false);
}
void MenuBar::render()
{
    auto &ctx = *doc.GetContext();
    auto size = Point(ctx.GetDimensions()) / ctx.GetDensityIndependentPixelRatio();
    const float width = menuWidth(layer.get());
    auto &style = static_cast<MenuLayer *>(layer.get())->decorate;
    const int hintWidth = style ? 122 : 74;
    std::string html;
    for (size_t d = 0; d < stack.size(); ++d)
    {
        auto &[rows, pos, index, first, end] = stack[d];
        // Virtualize by complete rows. Use the same slice for pointing and child placement.
        if (index >= 0)
        {
            first = std::min(first, index);
            float used = 10;
            for (int j = index; j >= first; --j)
                if ((used += height(rows[j])) > size.y)
                {
                    first = std::min(index, j + 1);
                    break;
                }
        }
        float h = 10;
        end = first;
        while (end < int(rows.size()) && (end == first || h + height(rows[end]) <= size.y))
            h += height(rows[end++]);
        if (d && pos.x + width > size.x)
            pos.x = stack[d - 1].pos.x - width;
        pos.x = std::clamp(pos.x, 0.f, std::max(0.f, size.x - width));
        pos.y = std::clamp(pos.y, 0.f, std::max(0.f, size.y - h));
        html +=
            std::format("<div class=\"pop kitMenu\" style=\"left:{}dp;top:{}dp;width:{}dp;height:{}dp;\">",
                        pos.x, pos.y, width, h);
        float y = 5;
        for (int i = first; i < end; y += height(rows[i++]))
        {
            auto &a = rows[i];
            if (a.title.empty())
            {
                html += std::format("<div class=\"kitSeparator\" style=\"top:{}dp;\"/>", y + 4);
                continue;
            }
            auto info = style ? style(a) : MenuAppearance{};
            bool heading = a.mark == Action::Heading;
            auto hint = a.shortcut();
            if (info.shift && a.key && a.children.empty())
                hint.insert(a.ctrl ? 5 : 0, "Shift+");
            if (!a.enabled && !info.disabledReason.empty())
                hint = info.disabledReason;
            auto encode = [](auto &text) { return Rml::StringUtilities::EncodeRml(text); };
            html += std::format(R"(<div id="{}" class="kitEntry{}{}" style="top:{}dp;">)",
                                rowId(d, i), heading ? " kitHeading" : !a.enabled ? " disabled"
                                    : i == index ? " selected" : "", info.danger ? " kitDanger" : "", y);
            if (!heading)
            {
                html += std::format(R"(<div class="kitMark{}">{}</div>)", a.mark == Action::Check ? " icon" : "",
                                    !a.checked ? "" : a.mark == Action::Radio ? "●" : "\uE73E");
                if (!info.icon.empty())
                    html += std::format(R"(<div class="kitGlyph icon">{}</div>)", encode(info.icon));
            }
            html += std::format(R"(<div class="kitCaption" style="left:{}dp;right:{}dp;">{}</div>)",
                                heading ? 9 : style ? 48 : 26, heading || hint.empty() ? 8 : hintWidth + 12,
                                encode(a.title));
            if (!heading)
                html += std::format(R"(<div class="kitHint" style="max-width:{}dp;">{}</div>)",
                                    hintWidth, encode(hint));
            html += "</div>";
        }
        html += "</div>";
    }
    layer->SetInnerRML(html);
    ctx.Update();
}
void MenuBar::select(size_t d, int i, bool expand)
{
    auto &a = stack[d].rows[i];
    if (!selectable(a))
        return;
    bool child = expand && !a.children.empty();
    if (stack[d].index == i && stack.size() == d + 1 + size_t(child))
        return;
    stack.resize(d + 1);
    auto &level = stack[d];
    level.index = i;
    if (child)
        stack.push_back({a.children, level.pos + Point{menuWidth(layer.get()), top(level.rows, i, level.first) - 5}});
    render();
}
void MenuBar::step(int delta)
{
    auto &level = stack.back();
    int n = int(level.rows.size()), i = level.index;
    if (i < 0)
        i = delta < 0 ? level.end : level.first - 1;
    for (int k = 0; k < n; ++k)
    {
        i = (i + delta + n) % n;
        if (selectable(level.rows[i]))
            return select(stack.size() - 1, i, false);
    }
    render();
}
void MenuBar::accept()
{
    auto &level = stack.back();
    if (level.index < 0)
        return step(1);
    auto &a = level.rows[level.index];
    if (!selectable(a))
        return;
    if (!a.children.empty())
    {
        select(stack.size() - 1, level.index, true);
        return step(1);
    }
    auto id = a.id;
    auto fn = std::move(run);
    dismiss();
    if (fn)
        fn(id);
}
void MenuBar::adjacent(int dir)
{
    auto it = std::ranges::find(buttons, trigger);
    if (it == buttons.end())
        return;
    int i = int(it - buttons.begin()), n = int(buttons.size());
    for (int k = 0; k < n; ++k)
    {
        i = (i + dir + n) % n;
        if (auto *b = doc.GetElementById(buttons[i]); detail::enabled(b))
            return open(buttons[i]);
    }
}
bool MenuBar::shortcut(SDL_Keycode key, SDL_Keymod mods)
{
    if (!build || buttons.empty())
        return false;
    if (key == SDLK_F10 && !(mods & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)))
    {
        for (auto &id : buttons)
            if (auto *b = doc.GetElementById(id); detail::enabled(b))
            {
                open(id);
                return true;
            }
    }
    if ((mods & SDL_KMOD_GUI) || ((mods & SDL_KMOD_ALT) && (mods & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT))))
        return false;
    for (auto &id : buttons)
    {
        auto *b = doc.GetElementById(id);
        if (!detail::enabled(b))
            continue;
        if (mods & SDL_KMOD_ALT)
        {
            if (b->GetAttribute<std::string>("access", "") == SDL_GetKeyName(key))
            {
                open(id);
                return true;
            }
        }
        else if (auto action = match(build(id), key, mods & SDL_KMOD_CTRL, mods & SDL_KMOD_SHIFT,
                                     static_cast<MenuLayer *>(layer.get())->decorate); !action.empty())
        {
            execute(action);
            return true;
        }
    }
    return false;
}
bool MenuBar::route(const SDL_Event &e, float density)
{
    if (!active())
        return false;
    if (!trigger.empty() && !detail::enabled(doc.GetElementById(trigger)))
    {
        dismiss();
        return e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
               e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_MOUSE_WHEEL ||
               e.type == SDL_EVENT_KEY_UP || e.type == SDL_EVENT_TEXT_INPUT;
    }
    if (e.type == SDL_EVENT_KEY_DOWN)
    {
        auto key = e.key.key;
        if (key == SDLK_ESCAPE || key == SDLK_LEFT)
        {
            if (stack.size() > 1)
            {
                stack.pop_back();
                render();
            }
            else if (key == SDLK_LEFT)
                adjacent(-1);
            else
                dismiss();
        }
        else if (key == SDLK_RIGHT)
        {
            auto &l = stack.back();
            if (l.index >= 0 && !l.rows[l.index].children.empty())
                accept();
            else
                adjacent(1);
        }
        else if (key == SDLK_UP || key == SDLK_DOWN)
            step(key == SDLK_UP ? -1 : 1);
        else if (key == SDLK_HOME || key == SDLK_END)
        {
            stack.back().index = -1;
            stack.back().first = 0;
            stack.back().end = int(stack.back().rows.size());
            step(key == SDLK_HOME ? 1 : -1);
        }
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE)
            accept();
        else if (key == SDLK_TAB || key == SDLK_F10 || key == SDLK_LALT || key == SDLK_RALT)
            dismiss();
        return true;
    }
    if (e.type == SDL_EVENT_MOUSE_WHEEL)
    {
        const auto mouse = Point{e.wheel.mouse_x, e.wheel.mouse_y} *
                           (density / doc.GetContext()->GetDensityIndependentPixelRatio());
        size_t depth = stack.size();
        for (size_t d = stack.size(); d-- > 0;)
        {
            const auto &candidate = stack[d];
            auto local = mouse - candidate.pos;
            if (local.x >= 0 && local.x < menuWidth(layer.get()) && local.y >= 0 &&
                local.y < top(candidate.rows, candidate.end, candidate.first) + 5)
            {
                depth = d;
                break;
            }
        }
        if (depth == stack.size())
            return true;
        auto &l = stack[depth];
        int delta = e.wheel.y > 0 ? -1 : e.wheel.y < 0 ? 1 : 0;
        if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED)
            delta = -delta;
        if ((delta < 0 && l.first > 0) || (delta > 0 && l.end < int(l.rows.size())))
        {
            stack.resize(depth + 1);
            l.first += delta;
            l.index = -1;
            render();
        }
        return true;
    }
    const float width = menuWidth(layer.get());
    bool motion = e.type == SDL_EVENT_MOUSE_MOTION, down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    if (!motion && !down && e.type != SDL_EVENT_MOUSE_BUTTON_UP)
        return e.type == SDL_EVENT_TEXT_INPUT || e.type == SDL_EVENT_MOUSE_WHEEL ||
               e.type == SDL_EVENT_KEY_UP;
    Point screen = (motion ? Point{e.motion.x, e.motion.y} : Point{e.button.x, e.button.y}) * density;
    auto p = screen / doc.GetContext()->GetDensityIndependentPixelRatio();
    for (size_t depth = stack.size(); depth-- > 0;)
    {
        auto &l = stack[depth];
        auto local = p - l.pos;
        if (local.x < 0 || local.x >= width || local.y < 0 || local.y >= top(l.rows, l.end, l.first) + 5)
            continue;
        float y = 5;
        for (int i = l.first; i < l.end; y += height(l.rows[i++]))
        {
            auto &a = l.rows[i];
            if (local.y < y || local.y >= y + height(a) || !selectable(a))
                continue;
            bool leaf = a.children.empty();
            select(depth, i, true);
            if (leaf && !motion && !down && e.button.button == SDL_BUTTON_LEFT)
                accept();
            return true;
        }
        return true;
    }
    if (std::ranges::find(buttons, trigger) != buttons.end())
        for (auto &id : buttons)
        {
            auto *b = doc.GetElementById(id);
            if (!detail::enabled(b))
                continue;
            auto q = screen - b->GetAbsoluteOffset(Rml::BoxArea::Border);
            if (q.x >= 0 && q.y >= 0 && q.x < b->GetOffsetWidth() && q.y < b->GetOffsetHeight())
            {
                if (id != trigger)
                    open(id);
                else if (down)
                    dismiss();
                return true;
            }
        }
    if (down)
        dismiss();
    return true;
}
} // namespace kit
