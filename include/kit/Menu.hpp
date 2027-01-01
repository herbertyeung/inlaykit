#pragma once
#include "Host.hpp"

namespace kit
{
// Empty title is a separator. Actions are snapshots of application state.
struct Action
{
    std::string id, title;
    SDL_Keycode key = 0;
    bool ctrl = false, enabled = true;
    enum Mark
    {
        Plain,
        Check,
        Radio,
        Heading
    } mark = Plain;
    bool checked = false;
    std::vector<Action> children;
    std::string shortcut() const;
};
using Menu = std::vector<Action>;
struct MenuAppearance
{
    std::string icon, disabledReason;
    bool danger = false, shift = false;
};
class MenuBar
{
  public:
    explicit MenuBar(Rml::ElementDocument &);
    ~MenuBar();
    MenuBar(const MenuBar &) = delete;
    std::vector<std::string> buttons;
    std::function<Menu(const std::string &)> build;
    std::function<void(const std::string &)> execute;
    // Called for visible rows and shortcut matching. No side effects.
    using Decorator = std::function<MenuAppearance(const Action &)>;
    void decorate(Decorator);
    void open(const std::string &button);
    void context(Point screen, Menu, std::function<void(const std::string &)>);
    void highlight(int index);
    bool route(const SDL_Event &, float density);
    bool shortcut(SDL_Keycode, SDL_Keymod);
    bool active() const
    {
        return !stack.empty();
    }
    void dismiss();

  private:
    struct Level
    {
        Menu rows;
        Point pos;
        int index = -1, first = 0, end = 0;
    };
    Rml::ElementDocument &doc;
    Rml::ObserverPtr<Rml::Element> layer;
    std::string trigger;
    std::vector<Level> stack;
    std::function<void(const std::string &)> run;
    void render();
    void select(size_t depth, int index, bool expand);
    void step(int delta);
    void accept();
    void adjacent(int dir);
};
} // namespace kit
