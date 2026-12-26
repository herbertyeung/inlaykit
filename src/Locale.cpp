#include <kit/Locale.hpp>
#include <format>

namespace kit
{
std::string Locale::text(std::string_view key, bool chinese, std::string_view first, std::string_view second) const
{
    if (lookup)
    {
        auto value = lookup(key, first, second);
        if (!value.empty())
            return value;
    }
    if (key == "items.summary")
        return chinese ? std::format("{} 项    ·    已选 {}", first, second)
                       : std::format("{} items    ·    {} selected", first, second);
    if (key == "items.hover")
        return std::format("{}   ·   {} {}", first, second, chinese ? "已选" : "selected");
    struct Message { std::string_view id, en, zh; };
    static constexpr Message messages[]{
        {"edit.cut", "Cut", "剪切"}, {"edit.copy", "Copy", "复制"}, {"edit.paste", "Paste", "粘贴"},
        {"edit.all", "Select all", "全选"}, {"edit.reset", "Reset", "重置"},
        {"items.empty", "No matches", "无匹配项"}, {"items.grid", "Grid", "网格"},
        {"items.large", "Large icons", "大图标"}, {"items.small", "Small icons", "小图标"},
        {"items.list", "List", "列表"}, {"items.details", "Details", "详细信息"},
        {"items.sort", "Sort by name", "按名称排序"}, {"items.asc", "Ascending", "升序"},
        {"items.desc", "Descending", "降序"}, {"items.use", "Use current item", "使用当前项"}
    };
    for (const auto &msg : messages)
        if (msg.id == key)
            return std::string(chinese ? msg.zh : msg.en);
    return std::string(key);
}
}
