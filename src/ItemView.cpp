#include <algorithm>
#include <cmath>
#include <format>
#include <kit/ItemView.hpp>
#include <kit/Router.hpp>

namespace kit
{
ItemView::ItemView(Canvas &c) : area(c)
{
    originalClass = c.IsClassSet("kitBrowser");
    c.SetClass("kitBrowser", true);
    auto *doc = c.GetOwnerDocument();
    bound = c.GetObserverPtr();
    badge = doc->AppendChild(doc->CreateElement("div"))->GetObserverPtr();
    badge->SetClassNames("kitDrag hidden");
    area.paint = [this](Canvas &canvas) { paint(canvas); };
}
ItemView::~ItemView()
{
    if (bound)
    {
        area.paint = {};
        if (populated)
            area.SetInnerRML("");
        area.SetClass("kitBrowser", originalClass);
    }
    if (badge && badge->GetParentNode())
        badge->GetParentNode()->RemoveChild(badge.get());
}
void ItemView::bind(std::vector<Item> rows)
{
    ItemModel next{std::move(rows), {}};
    next.filter(search, reverse);
    selection.retain(next);
    model = std::move(next);
    hover = -1;
    offset = 0;
    dirty = true;
}
const Item &ItemView::item(int index) const
{
    return model.rows.at(model.order.at(index));
}
int ItemView::indexOf(int id) const
{
    for (int i = 0; i < int(count()); ++i)
        if (item(i).id == id)
            return i;
    return -1;
}
Point ItemView::position(int i) const
{
    return {cell.x * (i % columns), cell.y * (i / columns - offset)};
}
int ItemView::hit(Point p) const
{
    if (p.x < 0 || p.y < 0 || p.x >= size.x - 6 * scale || p.y >= size.y || cell.x <= 0 || cell.y <= 0)
        return -1;
    int i = (offset + int(p.y / cell.y)) * columns + int(p.x / cell.x);
    auto q = p - position(i);
    return i < int(count()) && q.x > 2 * scale && q.x < cell.x - 2 * scale && q.y > 2 * scale &&
                   q.y < cell.y - 2 * scale
               ? i
               : -1;
}
void ItemView::scroll(int rows)
{
    int limit = std::max(0, (int(count()) + columns - 1) / columns - lines);
    int next = std::clamp(offset + rows, 0, limit);
    if (next != offset)
    {
        offset = next;
        dirty = true;
        hover = -1;
    }
}
void ItemView::reveal(int index)
{
    if (index < 0)
        return;
    int row = index / columns;
    scroll(row - std::clamp(row, offset, offset + lines - 1));
}
bool ItemView::revealId(int id)
{
    int index = indexOf(id);
    if (index < 0)
        return false;
    reveal(index);
    return true;
}
void ItemView::update(const Palette &p, const std::string &query, bool chinese)
{
    if (!area.IsVisible(true))
        return;
    colors = p;
    if (layoutMode != mode)
    {
        layoutMode = mode;
        hover = -1;
        offset = 0;
        dirty = true;
    }
    if (zh != chinese)
    {
        zh = chinese;
        dirty = true;
    }
    if (query != search)
    {
        search = query;
        model.filter(search, reverse);
        offset = 0;
        hover = -1;
        dirty = true;
    }
    auto *ctx = area.GetContext();
    float ratio = ctx->GetDensityIndependentPixelRatio();
    if (size != area.size() || ratio != scale)
    {
        size = area.size();
        scale = ratio;
        dirty = true;
    }
    if (!dirty || size.x <= 10 * scale || size.y <= 0)
        return;
    dirty = false;
    float w = size.x - 6 * scale;
    constexpr float widths[]{86, 136, 64, 190, 0};
    constexpr float heights[]{94, 126, 68, 35, 36};
    columns = mode == Details ? 1 : std::max(1, int(w / (widths[mode] * scale)));
    lines = std::max(1, int(std::round(size.y / (heights[mode] * scale))));
    cell = {w / columns, size.y / lines};
    scroll(0);
    std::string html;
    if (!count())
        html = Rml::StringUtilities::EncodeRml(locale.text("items.empty", zh));
    for (int i = offset * columns; i < std::min(int(count()), (offset + lines) * columns); ++i)
    {
        auto pos = position(i) / scale;
        auto &entry = item(i);
        bool row = mode >= List;
        auto name = entry.name;
        float x = row ? 38.f : 4.f;
        float width = cell.x / scale;
        float textWidth = std::max(1.f, width - x - 4 - (mode == Details ? 84 : 0));
        if (Rml::ElementUtilities::GetStringWidth(&area, name) > textWidth * scale)
        {
            int left = 0, right = int(Rml::StringUtilities::LengthUTF8(name));
            while (left < right)
            {
                int mid = (left + right + 1) / 2;
                auto prefix =
                    name.substr(0, Rml::StringUtilities::ConvertCharacterOffsetToByteOffset(name, mid)) + "…";
                if (Rml::ElementUtilities::GetStringWidth(&area, prefix) > textWidth * scale)
                    right = mid - 1;
                else
                    left = mid;
            }
            name = name.substr(0, Rml::StringUtilities::ConvertCharacterOffsetToByteOffset(name, left)) + "…";
        }
        html += std::format(
            "<div class=\"kitItem\" style=\"left:{}dp;top:{}dp;width:{}dp;text-align:{};\">{}</div>",
            pos.x + x, pos.y + (row ? 7 : cell.y / scale - 23), textWidth, row ? "left" : "center",
            Rml::StringUtilities::EncodeRml(name));
        if (mode == Details)
            html += std::format("<div class=\"kitItem muted\" style=\"right:14dp;top:{}dp;\">{}</div>",
                                pos.y + 7, Rml::StringUtilities::EncodeRml(entry.detail));
    }
    area.SetInnerRML(html);
    populated = true;
    ctx->Update();
}
void ItemView::paint(Canvas &c)
{
    float s = scale;
    for (int i = offset * columns; i < std::min(int(count()), (offset + lines) * columns); ++i)
    {
        auto pos = position(i);
        int id = item(i).id;
        bool selected = selection.ids.contains(id);
        c.rect(pos.x + 2 * s, pos.y + 2 * s, cell.x - 4 * s, cell.y - 4 * s,
               selected     ? colors.selected
               : hover == i ? colors.hover
                            : colors.section);
        if (selected || (selection.current == id && c.IsPseudoClassSet("focus")))
            c.rect(pos.x + 2 * s, pos.y + 2 * s, 2 * s, cell.y - 4 * s, colors.accent);
        auto extent = mode >= List ? Point(23 * s) : cell - Point{12 * s, 29 * s};
        if (thumbnail)
            thumbnail(c, id, pos + Point{6 * s, 5 * s}, extent);
    }
    int rows = (int(count()) + columns - 1) / columns;
    if (rows > lines)
    {
        float thumb = std::max(12 * s, size.y * lines / rows);
        c.rect(size.x - 4 * s, (size.y - thumb) * offset / (rows - lines), 3 * s, thumb, colors.dim);
    }
    if (box)
    {
        Point a = start - c.GetAbsoluteOffset(), b = pointer - c.GetAbsoluteOffset();
        Point x{a.x, b.y}, y{b.x, a.y};
        c.line(a, x, s, colors.accent);
        c.line(a, y, s, colors.accent);
        c.line(b, x, s, colors.accent);
        c.line(b, y, s, colors.accent);
    }
}
void ItemView::all()
{
    if (!count())
        return;
    selection.ids.clear();
    for (auto i : model.order)
        selection.ids.insert(model.rows[i].id);
    if (!selection.ids.contains(selection.current))
        selection.current = selection.anchor = item(0).id;
    else if (!selection.ids.contains(selection.anchor))
        selection.anchor = selection.current;
}
std::string ItemView::summary() const
{
    if (hover >= 0 && hover < int(count()) && !dragging && !box)
        return locale.text("items.hover", zh, item(hover).name, std::to_string(selection.ids.size()));
    return locale.text("items.summary", zh, std::to_string(count()), std::to_string(selection.ids.size()));
}
void ItemView::menu(Router &router, Rml::Element &b)
{
    context(router, b.GetAbsoluteOffset() + Point{0, b.GetOffsetHeight()});
}
void ItemView::requestContext(Router &router, Point p, int index, bool keyboard)
{
    const int id = index < 0 ? -1 : item(index).id;
    auto alive = GetObserverPtr();
    if (!keyboard)
        area.Focus(true);
    Rml::Dictionary params;
    params["item_id"] = id;
    params["mouse_x"] = p.x;
    params["mouse_y"] = p.y;
    if (!alive || !bound || !area.DispatchEvent("kititemcontext", params, true))
        return;
    // A listener can rebind the model or close the drawer during dispatch.
    if (!alive || !bound || (id >= 0 && (index >= int(count()) || item(index).id != id)))
        return;
    if (!keyboard && id >= 0)
    {
        if (!selection.ids.contains(id))
            selection.choose(model, index, false, false);
        selection.current = id;
    }
    context(router, p);
}
void ItemView::context(Router &router, Point p)
{
    constexpr const char *keys[]{"items.grid", "items.large", "items.small", "items.list", "items.details"};
    Menu rows;
    for (int i = 0; i < 5; ++i)
        rows.push_back({std::to_string(i), locale.text(keys[i], zh), 0, false, true, Action::Radio, mode == i});
    rows.push_back({});
    rows.push_back({"sort",
                    locale.text("items.sort", zh),
                    0,
                    false,
                    true,
                    Action::Plain,
                    false,
                    {{"asc", locale.text("items.asc", zh), 0, false, true, Action::Radio, !reverse},
                     {"desc", locale.text("items.desc", zh), 0, false, true, Action::Radio, reverse}}});
    rows.push_back({"all", locale.text("edit.all", zh), SDLK_A, true, count() > 0});
    rows.push_back({"use", locale.text("items.use", zh), SDLK_RETURN, false,
                    indexOf(selection.current) >= 0 && selection.ids.contains(selection.current)});
    router.menus.context(p, std::move(rows), [this, alive = GetObserverPtr(), target = selection.current](auto &id) {
        if (!alive || !bound)
            return;
        if (id == "use")
        {
            if (activate && target == selection.current && selection.ids.contains(target) && indexOf(target) >= 0)
                activate(target);
            return;
        }
        if (id == "all")
            return all();
        if (id == "asc" || id == "desc")
        {
            reverse = id == "desc";
            model.filter(search, reverse);
        }
        else
            mode = Mode(id[0] - '0');
        dirty = true;
        offset = 0;
        hover = -1;
        update(colors, search, zh);
        reveal(indexOf(selection.current));
    });
}
bool ItemView::route(Router &router, Host &host, const SDL_Event &e, float density)
{
    if (!bound || !area.IsVisible(true) || host.captured())
        return false;
    auto &ctx = host.context();
    if (e.type == SDL_EVENT_KEY_DOWN && ctx.GetFocusElement() == &area)
    {
        auto key = e.key.key;
        int i = indexOf(selection.current);
        if (key == SDLK_APPLICATION || (key == SDLK_F10 && (e.key.mod & SDL_KMOD_SHIFT)))
        {
            requestContext(router, area.GetAbsoluteOffset() + (i < 0 ? Point{} : position(i)), i, true);
            return true;
        }
        if (key == SDLK_A && (e.key.mod & SDL_KMOD_CTRL))
        {
            all();
            return true;
        }
        if (key == SDLK_ESCAPE)
        {
            selection = {};
            return true;
        }
        if (!count())
            return false;
        if (key == SDLK_RETURN && i >= 0)
        {
            if (activate && selection.ids.contains(item(i).id))
                activate(item(i).id);
            return true;
        }
        if (key == SDLK_LEFT)
            --i;
        else if (key == SDLK_RIGHT)
            ++i;
        else if (key == SDLK_DOWN)
            i = i < 0 ? 0 : i + columns;
        else if (key == SDLK_UP)
            i -= columns;
        else if (key == SDLK_PAGEUP || key == SDLK_PAGEDOWN)
            i += (key == SDLK_PAGEUP ? -1 : 1) * columns * lines;
        else if (key == SDLK_HOME)
            i = 0;
        else if (key == SDLK_END)
            i = int(count()) - 1;
        else if (key != SDLK_SPACE)
            return false;
        i = std::clamp(i, 0, int(count()) - 1);
        if ((e.key.mod & SDL_KMOD_CTRL) && key != SDLK_SPACE)
            selection.current = item(i).id;
        else
            selection.choose(model, i, key == SDLK_SPACE, e.key.mod & SDL_KMOD_SHIFT);
        reveal(i);
        return true;
    }
    bool wheel = e.type == SDL_EVENT_MOUSE_WHEEL, motion = e.type == SDL_EVENT_MOUSE_MOTION;
    if (!wheel && !motion && e.type != SDL_EVENT_MOUSE_BUTTON_DOWN)
        return false;
    auto screen = (wheel    ? Point{e.wheel.mouse_x, e.wheel.mouse_y}
                   : motion ? Point{e.motion.x, e.motion.y}
                            : Point{e.button.x, e.button.y}) *
                  density;
    if (ctx.GetElementAtPoint(screen) != &area)
    {
        hover = -1;
        return false;
    }
    auto local = screen - area.GetAbsoluteOffset();
    int index = hit(local);
    if (motion)
    {
        hover = index;
        return false;
    }
    if (wheel)
    {
        scroll(-int(std::round(e.wheel.y * 3)));
        return true;
    }
    if (e.button.button == SDL_BUTTON_RIGHT)
    {
        requestContext(router, screen, index, false);
        return true;
    }
    if (e.button.button != SDL_BUTTON_LEFT)
        return false;
    host.route(e);
    auto *doc = area.GetOwnerDocument();
    int maxOffset = (int(count()) + columns - 1) / columns - lines;
    if (local.x >= size.x - 6 * scale && maxOffset > 0)
    {
        auto move = [this, alive = GetObserverPtr(), maxOffset](Point p) {
            if (alive && bound)
                scroll(int(std::round(p.y * maxOffset)) - offset);
        };
        move(area.relative(screen));
        host.capture(area, move);
        return true;
    }
    start = pointer = screen;
    bool toggle = SDL_GetModState() & SDL_KMOD_CTRL, range = SDL_GetModState() & SDL_KMOD_SHIFT;
    auto initial = selection;
    bool keep = index >= 0 && !toggle && !range && selection.ids.contains(item(index).id);
    if (keep)
        selection.current = item(index).id;
    else if (index >= 0)
        selection.choose(model, index, toggle, range);
    else if (!toggle)
        selection = {};
    bool twice = e.button.clicks >= 2;
    host.capture(
        area,
        [this, alive = GetObserverPtr(), doc, index, toggle, initial](Point p) {
            if (!alive || !bound || !badge)
                return;
            pointer = p * Point(doc->GetContext()->GetDimensions());
            if (!dragging && !box && (pointer - start).Magnitude() < 4 * scale)
                return;
            if (index >= 0)
            {
                if (!drop || selection.ids.empty())
                    return;
                if (!dragging)
                    badge->SetInnerRML(Rml::StringUtilities::EncodeRml(summary()));
                dragging = true;
                badge->SetClass("hidden", false);
                badge->SetProperty("left", std::format("{}px", pointer.x + 10 * scale));
                badge->SetProperty("top", std::format("{}px", pointer.y + 10 * scale));
            }
            else
            {
                box = true;
                selection = toggle ? initial : SelectionModel{};
                for (int i = offset * columns; i < std::min(int(count()), (offset + lines) * columns); ++i)
                {
                    auto a = area.GetAbsoluteOffset() + position(i) + Point(2 * scale),
                         b = a + cell - Point(4 * scale);
                    if (a.x <= std::max(start.x, pointer.x) && b.x >= std::min(start.x, pointer.x) &&
                        a.y <= std::max(start.y, pointer.y) && b.y >= std::min(start.y, pointer.y))
                    {
                        selection.current = selection.anchor = item(i).id;
                        selection.ids.insert(item(i).id);
                    }
                }
            }
        },
        doc,
        [this, alive = GetObserverPtr(), index, initial, keep, twice](bool ok) {
            if (!alive || !bound || !badge)
                return;
            bool moved = dragging;
            dragging = box = false;
            badge->SetClass("hidden", true);
            if (!ok)
            {
                selection = initial;
                return;
            }
            if (moved)
            {
                drop(selection.ids, area.GetContext()->GetElementAtPoint(pointer));
                return;
            }
            if (keep)
                selection.choose(model, index, false, false);
            if (twice && index >= 0 && activate)
                activate(item(index).id);
        });
    return true;
}
} // namespace kit
