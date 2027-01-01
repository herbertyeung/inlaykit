#pragma once
#ifdef KIT_PATTERN_PREVIEW
#include "Pattern.hpp"
#else
#include "Sculpture.hpp"
#endif
#include <kit/Router.hpp>
#include <set>

struct Settings
{
    bool gallery = false, studio = false;
    int dpi = 0, category = 0;
    float previewScale() const {return dpi==0?0.f:.75f+dpi*.25f;}
    float lower = 158;
    bool light = false, zh = true, playing = true, ghost = false;
    std::string name = "Knot 01";
    std::array<float, 3> offset{};
    float scale = 1, angle = 22, phase = .16f;
    kit::Dock dock;
    int material = 0, rows = 1000, selected = 1;
};
class Gallery;
class Forms;
class LaneDemo;
struct Showcase
{
    Showcase(kit::Host &, Settings &);
    ~Showcase();
    kit::Host &host;
    Settings &state;
    kit::View ui;
#ifdef KIT_PATTERN_PREVIEW
    Pattern scene;
#else
    Sculpture scene;
#endif
    kit::Tree tree;
    kit::Popup dialog;
    kit::AssetPicker assets;
    kit::NumericInput scale, angle;
    kit::VectorEditor position;
    kit::PropertyView properties;
    kit::Tabs pages, tracks;
    kit::Curve curve;
    std::unique_ptr<Gallery> catalog;
    kit::Router router;
    std::unique_ptr<Forms> forms;
    std::unique_ptr<LaneDemo> lanes;
    bool quit = false, restart = false;
    int grid = 1;
    std::vector<kit::Row> rows;
    void action(const std::string &id);
    void bind(int count);
    void events();
    void route(const SDL_Event &);
    bool frame(const char *snapshot = nullptr);
    void localize();
    void sync();
    void paintPreview(kit::Canvas &);

  private:
    void selectRow(int);
    std::set<int> extraRows;
    Rml::Element *drawerHome = nullptr;
    void press(kit::Canvas &, kit::Point);
    void layout();
    float width() const;
    Uint64 last = 0;
};
void qualityReview(Showcase &, bool);
void interactions(Showcase &);
void galleryTests(Showcase &);
void galleryBenchmark(Showcase &);
void benchmark(Showcase &, int seconds);
void platformIME(Showcase &);
void displays(Showcase &);
