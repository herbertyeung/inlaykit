#include <kit/Models.hpp>
#include <algorithm>
#include <stdexcept>
#include <unordered_set>

namespace kit
{
namespace
{
std::string lower(std::string text)
{
    for (char &c : text)
        if (c >= 'A' && c <= 'Z')
            c += 32;
    return text;
}
} // namespace
void ItemModel::filter(std::string query, bool descending)
{
    query = lower(query);
    order.clear();
    for (int i = 0; i < int(rows.size()); ++i)
        if (query.empty() || lower(rows[i].name).find(query) != std::string::npos)
            order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return descending ? rows[a].name > rows[b].name : rows[a].name < rows[b].name;
    });
}
void SelectionModel::choose(const ItemModel &model, int index, bool toggle, bool range)
{
    if (index < 0 || index >= int(model.order.size()))
        throw std::out_of_range("Selection outside filtered rows");
    auto id = [&](int i) { return model.rows[model.order[i]].id; };
    current = id(index);
    if (!toggle)
        ids.clear();
    if (range)
    {
        auto it = std::ranges::find_if(model.order, [&](int i) { return model.rows[i].id == anchor; });
        if (it != model.order.end())
        {
            int from = int(it - model.order.begin());
            for (int i = std::min(index, from); i <= std::max(index, from); ++i)
                ids.insert(id(i));
            return;
        }
    }
    anchor = current;
    if (!toggle || !ids.erase(current))
        ids.insert(current);
}
void SelectionModel::retain(const ItemModel &model)
{
    std::unordered_set<int> seen;
    for (const auto &row : model.rows)
        if (row.id < 0 || !seen.insert(row.id).second)
            throw std::invalid_argument("Expected unique item IDs");
    std::erase_if(ids, [&](int id) { return !seen.contains(id); });
    if (!seen.contains(current))
        current = -1;
    if (!seen.contains(anchor))
        anchor = -1;
}
} // namespace kit
