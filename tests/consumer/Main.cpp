#include <kit/Controls.hpp>
#include <kit/Models.hpp>
#ifdef WITH_HOST
#include <kit/Router.hpp>
#endif
#include <filesystem>

int main(int argc, char **argv)
{
    const auto dir = std::filesystem::absolute(argv[0]).parent_path();
    if (!std::filesystem::exists(dir / "Widgets.rcss") || !std::filesystem::exists(dir / "Tokens.rcss"))
        return 1;
#ifdef WITH_HOST
    if (argc > 1)
    {
        kit::Host host("Consumer", argv[1], false);
        if (host.driver().empty())
            return 2;
    }
#endif
    kit::ItemModel items{{{12, "One", "First"}}, {}};
    items.filter("ONE", false);
    return items.order.size() != 1;
}
