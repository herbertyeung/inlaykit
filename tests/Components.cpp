#include <kit/Controls.hpp>
#include <kit/Locale.hpp>
#include <kit/Models.hpp>
#include "../src/interaction/NumberDrag.hpp"
#include <stdexcept>

int main()
{
    auto require = [](bool ok) {
        if (!ok)
            throw std::runtime_error("Component invariant failed");
    };
    kit::ItemModel model{{{17, "Zulu", ""}, {4, "Echo", ""}, {9, "Alpha", ""}}, {}};
    model.filter("", false);
    kit::SelectionModel selection;
    selection.choose(model, 0, false, false);
    selection.choose(model, 2, false, true);
    require(selection.ids == std::set<int>{4, 9, 17});
    model.filter("eCh", true);
    require(model.order == std::vector<int>{1});
    selection.retain(model);
    require(selection.ids.size() == 3);
    model.rows.pop_back();
    selection.retain(model);
    require(selection.anchor == -1 && selection.current == 17);
    kit::detail::NumberDrag drag;
    require(drag.advance(3, 1) == 1 && drag.advance(6, 10) == 11 && drag.advance(3, 10) == 1);
    require(kit::Axis{-1, 1}.unit(0) == .5f);
    require(kit::Splitter{}.limit(500, 700) == 320);
    require(kit::Locale{}.text("edit.copy") == "Copy");
    require(kit::Theme(true).colors.base == kit::Palette::theme(true).base);
}
