#include "Eligibility.hpp"
#include <algorithm>
#include <kit/ItemView.hpp>
#include <kit/Router.hpp>
#include <utility>
namespace kit
{
Router::ItemBinding &Router::ItemBinding::operator=(ItemView *view)
{
    observed = view ? view->GetObserverPtr() : Rml::ObserverPtr<ItemView>{};
    return *this;
}
Router::Router(Host &h, Rml::ElementDocument &root) : menus(root), host(h), doc(root)
{
    menus.execute = [this](auto &id) { activate(id); };
    doc.AddEventListener("click", this);
}
Router::~Router()
{
    host.cancel();
    doc.RemoveEventListener("click", this);
}
void Router::open(Popup &layer, int index, Rml::Element *button)
{
    layer.validateIndex(index);
    dismiss();
    host.cancel();
    popup = &layer;
    if (button)
        invoker = button->GetObserverPtr();
    popup->show(true, index);
}
void Router::dismiss()
{
    if (menus.active())
        menus.dismiss();
    if (popup)
    {
        popup->show(false);
        host.context().Update();
    }
    if (invoker)
        detail::restore(invoker.get());
    invoker.reset();
    popup = nullptr;
}
void Router::ProcessEvent(Rml::Event &e)
{
    for (auto *node = e.GetTargetElement(); node && node != &doc; node = node->GetParentNode())
        if (node->GetTagName() == "button" || (popup && node == &popup->layer()))
        {
            if (!popup || node != &popup->layer() || e.GetTargetElement() == node)
                pending = node->GetId();
            return;
        }
}
void Router::activate(std::string id)
{
    if (popup)
    {
        if (id == popup->layer().GetId())
            return dismiss();
        if (!popup->contains(id) || !popup->eligible(doc.GetElementById(id)))
            return;
        if (std::ranges::find(popup->keepOpen, id) == popup->keepOpen.end())
            dismiss();
        else
            popup->focus(id);
    }
    if (auto *b = doc.GetElementById(id); b && (b->HasAttribute("disabled") || b->IsClassSet("disabled")))
        return;
    if (std::ranges::find(menus.buttons, id) != menus.buttons.end())
        return menus.open(id);
    if (command)
        command(id);
}
void Router::submit(NumericInput &n)
{
    if (n.field.IsDisabled())
        return;
    n.field.SetClass("invalid", !n.read());
    if (!n.read())
        return;
    if (commit)
        commit(n);
    if (!n.field.IsClassSet("invalid"))
        n.baseline = n.field.GetValue();
}
void Router::label(Rml::Element &node, NumericInput &n)
{
    node.SetProperty("cursor", "ew-resize");
    labels[&node] = &n;
}
void Router::combo(Rml::Element &button, std::vector<std::string> options, int selected,
                   std::function<void(int)> choose)
{
    if (button.HasAttribute("disabled") || options.empty())
        return;
    Menu rows;
    for (int i = 0; i < int(options.size()); ++i)
        rows.push_back({std::to_string(i), options[i], 0, false, true, Action::Radio, i == selected});
    auto pos = button.GetAbsoluteOffset(Rml::BoxArea::Border);
    float ratio = host.context().GetDensityIndependentPixelRatio();
    auto height = (rows.size() * 29 + 10) * ratio;
    pos.y += pos.y + button.GetOffsetHeight() + height <= host.context().GetDimensions().y
                 ? button.GetOffsetHeight()
                 : -height;
    button.Focus(true);
    menus.context(pos, std::move(rows), [choose](auto &id) { choose(std::stoi(id)); });
    menus.highlight(selected);
}
void Router::slider(Canvas &c, NumericInput &n)
{
    keys[&c] = [this, &n](SDL_Keycode key) {
        if (n.field.IsDisabled())
            return false;
        if (key == SDLK_HOME)
            n.set(n.minimum);
        else if (key == SDLK_END)
            n.set(n.maximum);
        else if (key == SDLK_UP || key == SDLK_RIGHT)
            n.increment(1);
        else if (key == SDLK_DOWN || key == SDLK_LEFT)
            n.increment(-1);
        else if (key == SDLK_PAGEUP || key == SDLK_PAGEDOWN)
            n.increment(key == SDLK_PAGEUP ? 10 : -10);
        else
            return false;
        submit(n);
        return true;
    };
}
void Router::tree(Canvas &c, Tree &t, std::function<void(int)> fn)
{
    keys[&c] = [&t, fn](SDL_Keycode key) {
        constexpr SDL_Keycode map[]{SDLK_UP,   SDLK_DOWN,  SDLK_HOME,   SDLK_END,
                                    SDLK_LEFT, SDLK_RIGHT, SDLK_PAGEUP, SDLK_PAGEDOWN};
        auto it = std::ranges::find(map, key);
        if (it == std::end(map))
            return false;
        int i = t.navigate(Tree::Navigation(it - map));
        if (i >= 0)
            fn(i);
        return true;
    };
}
void Router::textMenu(Rml::ElementFormControlInput &field, Point p)
{
    if (field.IsDisabled() || host.composing())
        return;
    field.Focus(true);
    std::string selection;
    field.GetSelection(nullptr, nullptr, &selection);
    bool copy = !selection.empty() && field.GetAttribute<std::string>("type", "text") != "password";
    auto *n = properties ? properties->find(&field) : nullptr;
    std::string clipboard;
    Rml::GetSystemInterface()->GetClipboardText(clipboard);
    Menu rows{{"cut", locale.text("edit.cut", chinese), SDLK_X, true, copy},
              {"copy", locale.text("edit.copy", chinese), SDLK_C, true, copy},
              {"paste", locale.text("edit.paste", chinese), SDLK_V, true, !clipboard.empty()},
              {},
              {"all", locale.text("edit.all", chinese), SDLK_A, true, !field.GetValue().empty()}};
    if (n && n->resetValue)
        rows.push_back({"resetValue", locale.text("edit.reset", chinese)});
    menus.context(p, std::move(rows), [this, ref = field.GetObserverPtr()](auto &id) {
        if (!ref)
            return;
        auto &input = static_cast<Rml::ElementFormControlInput &>(*ref.get());
        input.Focus(true);
        if (id == "all")
            return input.Select();
        if (id == "resetValue")
        {
            if (auto *number = properties ? properties->find(&input) : nullptr; number && number->resetValue)
            {
                number->set(*number->resetValue);
                submit(*number);
            }
            return;
        }
        auto key = id == "cut" ? Rml::Input::KI_X : id == "copy" ? Rml::Input::KI_C : Rml::Input::KI_V;
        host.context().ProcessKeyDown(key, Rml::Input::KM_CTRL);
        host.context().ProcessKeyUp(key, Rml::Input::KM_CTRL);
    });
}
void Router::dispatchForm(SDL_Event e)
{
    if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST || e.type == SDL_EVENT_WINDOW_MINIMIZED ||
        e.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED || e.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
        e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
    {
        downField.reset();
        pending.clear();
        menus.dismiss();
        if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
            host.cancel();
        if (popup)
        {
            auto &choices = popup->choices;
            auto it = std::ranges::find(choices, host.context().GetFocusElement());
            if (it != choices.end())
                popup->highlight = int(it - choices.begin());
        }
        host.route(e);
        return;
    }
    dispatch(e);
    if (popup && (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED || e.type == SDL_EVENT_WINDOW_RESTORED))
    {
        doc.UpdateDocument();
        if (auto id = popup->highlighted(); !id.empty())
            popup->focus(id);
        else
            popup->edge(false);
    }
}
void Router::dispatch(SDL_Event e)
{
    auto &ctx = host.context();
    const float density = SDL_GetWindowPixelDensity(host.window());
    if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
    {
        if (close)
            close();
        return;
    }
    if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST || e.type == SDL_EVENT_WINDOW_MINIMIZED ||
        e.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
        e.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED)
    {
        downField.reset();
        dismiss();
    }
    if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED && menus.active())
        menus.dismiss();
    if (menus.route(e, density))
        return;
    if (!popup && items)
    {
        auto *old = properties ? properties->find(ctx.GetFocusElement()) : nullptr;
        if (items->route(*this, host, e, density))
        {
            if (old && ctx.GetFocusElement() != &old->field && old->baseline != old->field.GetValue())
                submit(*old);
            return;
        }
    }
    if (e.type == SDL_EVENT_MOUSE_MOTION && downField && !selectAll && !host.captured())
    {
        Point p = Point{e.motion.x, e.motion.y} * density;
        if (std::abs(p.x - origin.x) >= 3 * ctx.GetDensityIndependentPixelRatio())
        {
            if (auto *n = properties ? properties->find(downField.get()) : nullptr)
            {
                dragNumber(n->field, origin, *n);
                downField.reset();
            }
        }
    }
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && !popup && !host.captured())
    {
        origin = Point{e.button.x, e.button.y} * density;
        auto *node = ctx.GetElementAtPoint(origin);
        if (node && e.button.button == SDL_BUTTON_LEFT &&
            std::ranges::find(menus.buttons, node->GetId()) != menus.buttons.end())
        {
            if (!detail::enabled(node))
                return;
            if (auto *n = properties ? properties->find(ctx.GetFocusElement()) : nullptr;
                n && n->baseline != n->field.GetValue())
                submit(*n);
            menus.open(node->GetId());
            return;
        }
        auto *input = dynamic_cast<Rml::ElementFormControlInput *>(node);
        if (input && !input->IsDisabled() && !host.composing())
        {
            if (e.button.button == SDL_BUTTON_RIGHT)
            {
                if (properties && ctx.GetFocusElement() != node)
                    if (auto *n = properties->find(ctx.GetFocusElement());
                        n && n->field.GetValue() != n->baseline)
                        submit(*n);
                return textMenu(*input, origin);
            }
            if (e.button.button == SDL_BUTTON_LEFT)
            {
                selectAll = e.button.clicks >= 2;
                if (selectAll || !(SDL_GetModState() & SDL_KMOD_ALT))
                    downField = node->GetObserverPtr();
            }
        }
    }
    if (e.type == SDL_EVENT_KEY_DOWN && !host.composing())
    {
        auto code = e.key.key;
        auto *focus = ctx.GetFocusElement();
        if (popup)
        {
            doc.UpdateDocument();
            if (code == SDLK_ESCAPE)
                dismiss();
            else if (focus && (focus->GetTagName() == "input" || focus->GetTagName() == "textarea") &&
                     code != SDLK_TAB && code != SDLK_RETURN && code != SDLK_KP_ENTER)
            {
                if (popup->eligible(focus))
                    host.route(e);
            }
            else if (code == SDLK_RETURN || code == SDLK_KP_ENTER || code == SDLK_SPACE)
            {
                if (!e.key.repeat && popup->eligible(focus) && popup->contains(focus->GetId()))
                    activate(focus->GetId());
                else if (!e.key.repeat)
                    popup->edge(false);
            }
            else if (code == SDLK_UP || code == SDLK_DOWN || code == SDLK_TAB || code == SDLK_LEFT ||
                     code == SDLK_RIGHT)
                popup->step(code == SDLK_UP || code == SDLK_LEFT ||
                                    (code == SDLK_TAB && (e.key.mod & SDL_KMOD_SHIFT))
                                ? -1
                                : 1);
            else if (code == SDLK_HOME || code == SDLK_END)
                popup->edge(code == SDLK_END);
            return;
        }
        if (code == SDLK_ESCAPE)
        {
            downField.reset();
            if (!host.captured())
            {
                if (auto *number = properties ? properties->find(focus) : nullptr)
                    number->revert();
                else if (auto *field = dynamic_cast<Rml::ElementFormControlInput *>(focus);
                         field && editing.get() == focus)
                    field->SetValue(initialText);
            }
            host.cancel();
            return;
        }
        if (host.captured())
            return;
        if (focus && code == SDLK_DOWN &&
            std::ranges::find(menus.buttons, focus->GetId()) != menus.buttons.end())
            return menus.open(focus->GetId());
        if (focus && (code == SDLK_APPLICATION || (code == SDLK_F10 && (e.key.mod & SDL_KMOD_SHIFT))))
            if (auto *input = dynamic_cast<Rml::ElementFormControlInput *>(focus))
                return textMenu(*input, focus->GetAbsoluteOffset() + Point{0, focus->GetOffsetHeight()});
        if (auto it = keys.find(focus); it != keys.end() && it->second(code))
            return;
        if (auto *input = dynamic_cast<Rml::ElementFormControlInput *>(focus))
        {
            if (code == SDLK_RETURN || code == SDLK_KP_ENTER)
                initialText = input->GetValue();
            if (!e.key.repeat && code == SDLK_S && (e.key.mod & SDL_KMOD_CTRL))
            {
                if (auto *n = properties ? properties->find(focus) : nullptr;
                    n && n->field.GetValue() != n->baseline)
                {
                    submit(*n);
                    if (n->field.IsClassSet("invalid"))
                        return;
                }
                if (menus.shortcut(code, e.key.mod))
                    return;
            }
        }
        if (focus && controlKey && controlKey(focus->GetId(), code))
            return;
        if (code == SDLK_LEFT || code == SDLK_RIGHT || code == SDLK_UP || code == SDLK_DOWN)
            for (auto *row : tabs)
                if (auto *next = row->adjacent(focus, (code == SDLK_LEFT || code == SDLK_UP) ? -1 : 1))
                {
                    next->Focus(true);
                    activate(next->GetId());
                    return;
                }
        if (properties)
            if (auto *number = properties->find(focus))
            {
                if (code == SDLK_UP || code == SDLK_DOWN)
                {
                    number->increment((code == SDLK_UP ? 1 : -1) * (e.key.mod & SDL_KMOD_CTRL ? 10 : 1));
                    submit(*number);
                    return;
                }
                if (code == SDLK_RETURN || code == SDLK_KP_ENTER)
                {
                    submit(*number);
                    return;
                }
            }
        if (!e.key.repeat && focus && focus->GetTagName() == "button" &&
            (code == SDLK_RETURN || code == SDLK_SPACE || code == SDLK_KP_ENTER))
        {
            activate(focus->GetId());
            return;
        }
        bool input = focus && (focus->GetTagName() == "input" || focus->GetTagName() == "textarea");
        if (!e.key.repeat && (!input || code == SDLK_F10 || (e.key.mod & SDL_KMOD_ALT)) &&
            menus.shortcut(code, e.key.mod))
            return;
        if (!input && !e.key.repeat && chord && chord(code, e.key.mod))
            return;
        if (!input && !e.key.repeat && shortcut && (code == SDLK_SPACE || code == SDLK_F5 || code == SDLK_F8))
        {
            shortcut(code);
            return;
        }
    }
    if (e.type == SDL_EVENT_MOUSE_WHEEL)
    {
        if (host.captured())
            return;
        if (popup)
        {
            auto *target = ctx.GetElementAtPoint(Point{e.wheel.mouse_x, e.wheel.mouse_y} * density);
            for (; target; target = target->GetParentNode())
                if (target == &popup->layer())
                    return host.route(e);
            return;
        }
        auto *over = ctx.GetElementAtPoint(Point{e.wheel.mouse_x, e.wheel.mouse_y} * density);
        if (auto *area = dynamic_cast<Canvas *>(over); area && scroll)
        {
            scroll(*area, e.wheel.y);
            return;
        }
    }
    auto *leaving = properties &&
                            (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                             (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_TAB)) &&
                            !host.composing()
                        ? properties->find(ctx.GetFocusElement())
                        : nullptr;
    host.route(e);
    auto *focus = ctx.GetFocusElement();
    if (leaving && focus != &leaving->field && leaving->field.GetValue() != leaving->baseline)
        submit(*leaving);
    if (editing.get() != focus)
    {
        editing.reset();
        if (auto *f = dynamic_cast<Rml::ElementFormControlInput *>(focus))
        {
            editing = f->GetObserverPtr();
            initialText = f->GetValue();
        }
    }
    if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT)
    {
        if (selectAll && downField && focus == downField.get())
            static_cast<Rml::ElementFormControlInput *>(focus)->Select();
        downField.reset();
    }
    if (!popup && press && e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT)
    {
        auto screen = Point{e.button.x, e.button.y} * density;
        auto *node = ctx.GetElementAtPoint(screen);
        if (auto it = labels.find(node); it != labels.end())
            dragNumber(*node, screen, *it->second);
        else if (auto *area = dynamic_cast<Canvas *>(node))
        {
            if (keys.contains(area))
                area->Focus(true);
            press(*area, screen);
        }
    }
    if (!pending.empty())
        activate(std::exchange(pending, {}));
}
} // namespace kit
