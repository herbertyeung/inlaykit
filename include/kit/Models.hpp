#pragma once
#include <set>
#include <string>
#include <vector>

namespace kit
{
struct Row
{
    std::string label;
    int depth;
};
struct Item
{
    int id;
    std::string name, detail;
};
struct ItemModel
{
    std::vector<Item> rows;
    std::vector<int> order;
    void filter(std::string query, bool descending);
};
struct SelectionModel
{
    std::set<int> ids;
    int anchor = -1, current = -1;
    void choose(const ItemModel &, int index, bool toggle, bool range);
    void retain(const ItemModel &);
};
} // namespace kit
