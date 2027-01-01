#include <iostream>
#include <kit/Workspace.hpp>
#include <type_traits>
#include <vector>
static_assert(kit::SplashWindow::fit(1920, 1080, 960) == 60);
static_assert(kit::SplashWindow::fit(800, 600, 960) == 50);
static_assert(kit::SplashWindow::fit(1024, 450, 960) == 50);

static_assert(std::is_convertible_v<kit::Dialog *, kit::Popup *>);
static_assert(!std::is_move_constructible_v<kit::Dialog>);
static_assert(kit::Dialog::preservesForm(SDL_EVENT_WINDOW_FOCUS_LOST));
static_assert(kit::Dialog::preservesForm(SDL_EVENT_WINDOW_MINIMIZED));
static_assert(kit::Dialog::preservesForm(SDL_EVENT_WINDOW_DISPLAY_CHANGED));
static_assert(kit::Dialog::preservesForm(SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED));
static_assert(kit::Dialog::preservesForm(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED));
static_assert(!kit::Dialog::preservesForm(SDL_EVENT_WINDOW_CLOSE_REQUESTED));
static_assert(!kit::Dialog::preservesForm(SDL_EVENT_KEY_DOWN));
int main()
{
    using namespace kit;
    if (NumberSteppers::shifted("-73.44", 1.) != "-72.44" ||
        NumberSteppers::shifted("1", -.01) != "0.99" ||
        NumberSteppers::shifted("0.01", -.01) != "0" ||
        NumberSteppers::shifted("1.0000000000001", 1.) != "2.0000000000001" ||
        NumberSteppers::shifted("", 1.) || NumberSteppers::shifted("12px", 1.) ||
        NumberSteppers::shifted("nan", 1.))
        return 6;
    Toolbar view{Toolbar::Floating, .12f, .43f, false, true, true};
    auto labeled = ToolbarLayout::fit({800, 400}, view, 1, 100, {});
    if (!labeled || !labeled->captions || labeled->width < 100 + 31 + 2 + 2)
        return 7;
    Toolbar edit{Toolbar::Left, 0, 0, true, true, true};
    for (float width : {345.f, 350.f, 480.f, 1024.f})
        for (float height : {350.f, 600.f, 900.f})
        {
            Point size{width, height};
            std::vector<ToolRect> occupied{{width - 192, 8, 182, 32}};
            auto a = ToolbarLayout::fit(size, view, 6, 123, occupied);
            if (!a)
                return 1;
            occupied.push_back(a->box);
            auto b = ToolbarLayout::fit(size, edit, 8, 112, occupied);
            if (!b || b->box.overlaps(a->box) || b->box.y + b->box.h > height || b->box.x + b->box.w > width)
                return 2;
        }
    for (float dp : {1.f, 1.25f, 2.f})
    {
        Point size = Point{600, 400} * dp;
        view.move(Point{580, 120} * dp, {}, size, dp);
        if (view.dock != Toolbar::Right || !view.vertical)
            return 3;
        view.move(Point{100, 390} * dp, {}, size, dp);
        if (view.dock != Toolbar::Bottom || view.vertical)
            return 4;
        view.locked = true;
        auto saved = view;
        view.move(Point{10, 100} * dp, {}, size, dp);
        if (view != saved)
            return 5;
        view.locked = false;
    }
    std::cout << "Workspace toolbar layout, docking, DPI and locking passed\n";
}
