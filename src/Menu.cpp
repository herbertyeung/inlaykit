#include <algorithm>
#include <format>
#include <kit/Menu.hpp>

namespace kit
{
namespace
{
constexpr float width = 252;
float height(const Action &a)
{
    return a.title.empty() ? 9.f : 29.f;
}
float top(const Menu &rows, int end)
{
    float y = 5;
    for (int i = 0; i < end; ++i)
        y += height(rows[i]);
    return y;
}
bool selectable(const Action &a)
{
    return !a.title.empty() && a.enabled;
}
std::string rowId(size_t level, int index)
{
    return std::format("kitMenu{}_{}", level, index);
}
std::string match(const Menu &items, SDL_Keycode key, bool ctrl)
{
    for (auto &a : items)
        if (selectable(a))
        {
            if (a.key && a.key == key && ctrl == a.ctrl)
                return a.id;
            if (auto id = match(a.children, key, ctrl); !id.empty())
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
    layer = doc.AppendChild(doc.CreateElement("div"))->GetObserverPtr();
    layer->SetClassNames("overlay kitMenus hidden");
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
    if (!button || !build || !button->IsVisible(true))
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
    std::string html;
    for (size_t d = 0; d < stack.size(); ++d)
    {
        auto &[rows, pos, index] = stack[d];
        float h = top(rows, int(rows.size())) + 5;
        if (d && pos.x + width > size.x)
            pos.x = stack[d - 1].pos.x - width;
        pos.x = std::clamp(pos.x, 0.f, std::max(0.f, size.x - width));
        pos.y = std::clamp(pos.y, 0.f, std::max(0.f, size.y - h));
        html +=
            std::format("<div class=\"pop kitMenu\" style=\"left:{}dp;top:{}dp;width:{}dp;height:{}dp;\">",
                        pos.x, pos.y, width, h);
        for (int i = 0; i < int(rows.size()); ++i)
        {
            auto &a = rows[i];
            float y = top(rows, i);
            if (a.title.empty())
            {
                html += std::format("<div class=\"kitSeparator\" style=\"top:{}dp;\"/>", y + 4);
                continue;
            }
            html += std::format("<div id=\"{}\" class=\"kitEntry{}\" style=\"top:{}dp;\"><div "
                                 "class=\"kitMark{}\">{}</div>{}<div class=\"kitHint\">{}</div></div>",
                                rowId(d, i),
                                !a.enabled   ? " disabled"
                                : i == index ? " selected"
                                             : "",
                                 y, a.mark == Action::Check ? " icon" : "",
                                !a.checked                ? ""
                                : a.mark == Action::Radio ? "●"
                                                          : "\uE73E",
                                Rml::StringUtilities::EncodeRml(a.title),
                                Rml::StringUtilities::EncodeRml(a.shortcut()));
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
        stack.push_back({a.children, level.pos + Point{width, top(level.rows, i) - 5}});
    render();
}
void MenuBar::step(int delta)
{
    auto &level = stack.back();
    int n = int(level.rows.size()), i = level.index;
    if (i < 0 && delta < 0)
        i = 0;
    for (int k = 0; k < n; ++k)
    {
        i = (i + delta + n) % n;
        if (selectable(level.rows[i]))
            return select(stack.size() - 1, i, false);
    }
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
        if (auto *b = doc.GetElementById(buttons[i]); b && b->IsVisible(true))
            return open(buttons[i]);
    }
}
bool MenuBar::shortcut(SDL_Keycode key, SDL_Keymod mods)
{
    if (!build || buttons.empty())
        return false;
    if (key == SDLK_F10 && !(mods & SDL_KMOD_SHIFT))
    {
        for (auto &id : buttons)
            if (auto *b = doc.GetElementById(id); b && b->IsVisible(true))
            {
                open(id);
                return true;
            }
    }
    if (mods & (SDL_KMOD_GUI | SDL_KMOD_SHIFT))
        return false;
    for (auto &id : buttons)
    {
        auto *b = doc.GetElementById(id);
        if (!b || !b->IsVisible(true))
            continue;
        if (mods & SDL_KMOD_ALT)
        {
            if (b->GetAttribute<std::string>("access", "") == SDL_GetKeyName(key))
            {
                open(id);
                return true;
            }
        }
        else if (auto action = match(build(id), key, mods & SDL_KMOD_CTRL); !action.empty())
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
            step(key == SDLK_HOME ? 1 : -1);
        }
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE)
            accept();
        else if (key == SDLK_TAB || key == SDLK_F10 || key == SDLK_LALT || key == SDLK_RALT)
            dismiss();
        return true;
    }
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
        if (local.x < 0 || local.x >= width || local.y < 0 || local.y >= top(l.rows, int(l.rows.size())) + 5)
            continue;
        for (int i = 0; i < int(l.rows.size()); ++i)
        {
            auto &a = l.rows[i];
            auto y = top(l.rows, i);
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
            if (!b || !b->IsVisible(true))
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
