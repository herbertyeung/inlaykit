#include <RmlUi/Core/ComputedValues.h>
#include <algorithm>
#include <cmath>
#include <kit/Components.hpp>
#include <stdexcept>


namespace kit
{
Tree::Tree(Canvas &target) : area(target) {}
Tree::~Tree()
{
    for (auto &label : labels)
        if (label && label->GetParentNode() == &area)
            area.RemoveChild(label.get());
}
void Tree::scroll(int delta)
{
    const int limit = std::max(0, total - std::max(1, count));
    offset += std::clamp(delta, -offset, limit - offset);
}
bool Tree::branch(int i) const
{
    return i + 1 < int(rows.size()) && rows[i + 1].depth > rows[i].depth;
}
void Tree::bind(std::span<const Row> input)
{
    rows = input;
    count = offset = 0;
    active = -1;
    folded.assign(rows.size(), false);
    rebuild();
}
void Tree::rebuild()
{
    order.clear();
    for (int i = 0; i < int(rows.size());)
    {
        order.push_back(i);
        int node = i++;
        if (folded[node])
            while (i < int(rows.size()) && rows[i].depth > rows[node].depth)
                ++i;
    }
    total = int(order.size());
    scroll(0);
}
int Tree::press(Point local)
{
    if (!count || local.y < 0)
        return -1;
    int i = int(local.y / height);
    if (i < 0 || i >= count || i + offset >= total)
        return -1;
    int index = order.at(i + offset);
    if (branch(index) && local.x <= (24 + rows[index].depth * indent) * height / rowHeight)
    {
        folded[index] = !folded[index];
        rebuild();
    }
    return index;
}
int Tree::navigate(Navigation key)
{
    if (order.empty())
        return -1;
    // Until layout is available, page one row without fabricating a hittable row.
    const int page = std::max(1, count);
    auto it = std::ranges::lower_bound(order, active);
    int pos = it != order.end() && *it == active ? int(it - order.begin())
                                                 : std::max(0, int(it - order.begin()) - 1);
    int i = order[pos];
    switch (key)
    {
    case Navigation::Up:
        --pos;
        break;
    case Navigation::Down:
        ++pos;
        break;
    case Navigation::PageUp:
        pos -= page;
        break;
    case Navigation::PageDown:
        pos += page;
        break;
    case Navigation::Home:
        pos = 0;
        break;
    case Navigation::End:
        pos = total - 1;
        break;
    case Navigation::Left:
        if (branch(i) && !folded[i])
        {
            folded[i] = true;
            rebuild();
        }
        else if (rows[i].depth > 0)
            while (pos > 0 && rows[order[pos]].depth >= rows[i].depth)
                --pos;
        break;
    case Navigation::Right:
        if (branch(i))
        {
            if (folded[i])
            {
                folded[i] = false;
                rebuild();
            }
            else
                ++pos;
        }
        break;
    }
    pos = std::clamp(pos, 0, total - 1);
    revealPosition(pos);
    return active = order[pos];
}
void Tree::revealPosition(int pos)
{
    const int page = std::max(1, count);
    offset = std::clamp(offset, std::max(0, pos - page + 1), pos);
}
bool Tree::reveal(int rowIndex)
{
    if (rowIndex < 0 || rowIndex >= int(rows.size()))
        return false;
    auto it = std::ranges::lower_bound(order, rowIndex);
    if (it == order.end() || *it != rowIndex)
    {
        // Walk the depth-first path backwards; siblings retain their own fold state.
        int depth = rows[rowIndex].depth;
        for (int i = rowIndex - 1; i >= 0 && depth > 0; --i)
            if (rows[i].depth < depth)
            {
                folded[i] = false;
                depth = rows[i].depth;
            }
        rebuild();
        it = std::ranges::lower_bound(order, rowIndex);
    }
    revealPosition(int(it - order.begin()));
    return true;
}
bool Tree::update(int selected, float scale)
{
    bool changed = false;
    active = selected;
    height = rowHeight * scale;
    const float available = area.size().y;
    count = available > 0 && height > 0 ? std::max(1, int(available / height)) : 0;
    scroll(0);
    int needed = std::min(count, total - offset);
    while (int(labels.size()) < needed)
    {
        auto item = area.GetOwnerDocument()->CreateElement("div");
        item->SetClass("tree-row", true);
        labels.push_back(area.AppendChild(std::move(item))->GetObserverPtr());
    }
    for (int i = 0; i < int(labels.size()); ++i)
    {
        auto *label = labels[i].get();
        bool show = i < needed;
        if (label->IsClassSet("hidden") == show)
        {
            label->SetClass("hidden", !show);
            changed = true;
        }
        if (!show)
            continue;
        const auto &row = rows[order[offset + i]];
        if (label->GetAttribute<int>("row", -1) != i + offset ||
            label->GetAttribute<std::string>("label", "") != row.label ||
            label->GetAttribute<int>("depth", -1) != row.depth)
        {
            label->SetAttribute("row", offset + i);
            label->SetAttribute("label", row.label);
            label->SetAttribute("depth", row.depth);
            label->SetInnerRML(Rml::StringUtilities::EncodeRml(row.label));
            changed = true;
        }
        // Pool entries can outlive a density change, including while hidden.
        if (label->GetAttribute<float>("row-height", -1) != rowHeight)
        {
            label->SetAttribute("row-height", rowHeight);
            label->SetProperty("top", std::to_string(i * rowHeight) + "dp");
            label->SetProperty("height", std::to_string(rowHeight) + "dp");
            label->SetProperty("line-height", std::to_string(rowHeight) + "dp");
            changed = true;
        }
        const float left = 26 + row.depth * indent;
        if (label->GetAttribute<float>("row-left", -1) != left)
        {
            label->SetAttribute("row-left", left);
            label->SetProperty("left", std::to_string(left) + "dp");
            changed = true;
        }
    }
    return changed;
}
void Tree::paint(const Palette &p)
{
    if (!count)
        return;
    auto [w, h] = area.size();
    float scale = height / rowHeight;
    for (int i = 0; i < std::min(count, total - offset); ++i)
    {
        int index = order[i + offset];
        float y = i * height, x = (14 + rows[index].depth * indent) * scale;
        bool on = active == index;
        if (on)
        {
            area.rect(0, y, w, height, p.selected);
            area.rect(0, y, 2 * scale, height, p.cursor);
        }
        if (decorate)
            decorate(area, index, y, height);
        area.rect(x - 8 * scale, y, 1, height, p.grid);
        Point center{x, y + height * .5f};
        auto color = on ? p.cursor : p.accent;
        if (branch(index))
        {
            Point axis = folded[index] ? Point{1, 0} : Point{0, 1};
            Point side{-axis.y, axis.x};
            for (float sign : {-1.f, 1.f})
                area.line(center + axis * (2 * scale), center + (side * (sign * 4) - axis * 2.f) * scale,
                          1.6f * scale, color);
        }
        else
            area.diamond(center, 4 * scale, color);
    }
    if (total > count)
    {
        float thumb = std::max(14.f, h * count / total);
        area.rect(w - 4, (h - thumb) * offset / (total - count), 3, thumb, p.muted);
    }
}
} // namespace kit
