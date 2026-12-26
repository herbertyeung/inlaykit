#pragma once
#include <kit/ItemView.hpp>
#include <kit/Router.hpp>
struct Showcase;
class Gallery
{
  public:
    explicit Gallery(Showcase &);
    bool action(const std::string &id);
    void localize();
    void layout();
    void update();
    void press(kit::Canvas &, kit::Point);
    void scroll(float amount);
    kit::Tabs categories, exampleTabs;
    kit::PropertyView properties;
    kit::ItemView browser;
    void connect();

  private:
    void matrix();
    void message(const std::string &s);
    Showcase &app;
    kit::View &ui;
    kit::Tree tree;
    kit::Dock dock;
    kit::NumericInput number;
    kit::VectorEditor vector;
    int selected = 0;
    int choice = 0;
    bool on = false, compact = false;
    std::vector<kit::Row> items;
};
