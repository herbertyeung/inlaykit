#pragma once
#include "Controls.hpp"
#include "Host.hpp"
#include "Menu.hpp"
#include "Properties.hpp"
#include <unordered_map>
namespace kit
{
class Router final : private Rml::EventListener
{
  public:
    Router(Host &, Rml::ElementDocument &);
    ~Router() override;
    Router(const Router &) = delete;
    Router &operator=(const Router &) = delete;
    void dispatch(SDL_Event event);
    // Use instead of dispatch for routers whose popups are persistent forms.
    void dispatchForm(SDL_Event event);
    void open(Popup &, int focusIndex = 0, Rml::Element *invoker = nullptr);
    void scrub(Canvas &, Point screen, float &phase);
    void edit(Canvas &, Point screen, Curve &);
    void split(Canvas &, Rml::Element &parent, Dock &, View &);
    void dragNumber(Rml::Element &, Point screen, NumericInput &);
    void slide(Canvas &, Point screen, RangeSlider value);
    void dial(Canvas &, Point screen, AngleDial value);
    void moveKnot(Canvas &, Point screen, Series &);
    std::function<void(NumericInput &)> commit;
    void dismiss();
    bool modal() const
    {
        return popup != nullptr || menus.active();
    }
    PropertyView *properties = nullptr;
    std::vector<Tabs *> tabs;
    std::function<void(const std::string &)> command;
    std::function<void(Canvas &, Point)> press;
    std::function<void(Canvas &, float)> scroll;
    std::function<void(SDL_Keycode)> shortcut;
    std::function<bool(SDL_Keycode, SDL_Keymod)> chord;
    std::function<void()> close;
    MenuBar menus;
    bool chinese = false;
    Locale locale;
    class ItemBinding
    {
      public:
        ItemBinding &operator=(class ItemView *view);
        operator ItemView *() const { return observed.get(); }
        ItemView *operator->() const { return observed.get(); }
      private:
        Rml::ObserverPtr<ItemView> observed;
    } items;
    void tree(Canvas &, Tree &, std::function<void(int)>);
    void slider(Canvas &, NumericInput &);
    void label(Rml::Element &, NumericInput &);
    void combo(Rml::Element &, std::vector<std::string> options, int selected,
               std::function<void(int)> choose);
    std::function<bool(const std::string &, SDL_Keycode)> controlKey;

  private:
    void ProcessEvent(Rml::Event &) override;
    void activate(std::string id);
    void numberGesture(Rml::Element &, NumericInput &, std::function<void(Point)>, Rml::Element *space);
    void textMenu(Rml::ElementFormControlInput &, Point);
    void submit(NumericInput &);
    std::unordered_map<Rml::Element *, std::function<bool(SDL_Keycode)>> keys;
    std::unordered_map<Rml::Element *, NumericInput *> labels;
    Rml::ObserverPtr<Rml::Element> downField, editing;
    std::string initialText;
    Point origin{};
    bool selectAll = false;
    Host &host;
    Rml::ElementDocument &doc;
    Popup *popup = nullptr;
    Rml::ObserverPtr<Rml::Element> invoker;
    std::string pending;
};
} // namespace kit
