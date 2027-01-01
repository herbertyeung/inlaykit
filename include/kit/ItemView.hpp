#pragma once
#include "Menu.hpp"
#include "Properties.hpp"

namespace kit
{
class ItemView : public Rml::EnableObserverPtr<ItemView>
{
  public:
    enum Mode
    {
        Grid,
        Large,
        Small,
        List,
        Details
    };
    explicit ItemView(Canvas &);
    ~ItemView();
    ItemView(const ItemView &) = delete;
    void bind(std::vector<Item>);
    void setLocale(Locale value) { locale = std::move(value); dirty = true; }
    void update(const Palette &, const std::string &query, bool chinese);
    // Between updates: scroll to a visible model ID, leaving selection and filter intact.
    bool revealId(int id);
    // Right click and Shift+F10 emit kititemcontext on the canvas before default selection.
    // StopPropagation() to handle item_id (-1 for blank), mouse_x and mouse_y in pixels.
    bool route(class Router &, Host &, const SDL_Event &, float density);
    void menu(class Router &, Rml::Element &button);
    std::function<void(Canvas &, int, Point, Point)> thumbnail;
    std::function<void(int)> activate;
    std::function<void(const std::set<int> &, Rml::Element *)> drop;
    SelectionModel selection;
    Mode mode = Grid;
    size_t count() const
    {
        return model.order.size();
    }
    std::string summary() const;

  private:
    Canvas &area;
    ItemModel model;
    Locale locale;
    Palette colors{};
    Mode layoutMode = Grid;
    bool zh = false, reverse = false, dirty = true, dragging = false, box = false;
    Point cell{}, start{}, pointer{}, size{};
    int columns = 1, offset = 0, lines = 1, hover = -1;
    std::string search;
    float scale = 1;
    Rml::ObserverPtr<Rml::Element> badge, bound;
    bool originalClass = false, populated = false;
    const Item &item(int index) const;
    int indexOf(int id) const;
    int hit(Point local) const;
    Point position(int index) const;
    void scroll(int rows);
    void reveal(int index);
    void paint(Canvas &);
    void context(class Router &, Point);
    void requestContext(class Router &, Point, int index, bool keyboard);
    void all();
};
} // namespace kit
