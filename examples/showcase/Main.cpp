#include "Showcase.hpp"
#include <algorithm>
#include <iostream>

int main(int argc, char **argv)
try
{
    std::string api = argc > 1 ? argv[1] : "direct3d12", mode = argc > 2 ? argv[2] : "";
    if (api != "direct3d12" && api != "vulkan")
        throw std::invalid_argument("Use direct3d12 or vulkan");
    Settings state;
    state.gallery = argc == 1 || mode == "--gallery";
    if (mode == "--gallery" || mode == "--playground")
        mode.clear();
    int generation = 0;
    bool retried = false;
    for (;;)
        try
        {
            kit::Host host("InlayKit / Component Gallery + Layout Playground", api,
                           mode == "--bench" || mode == "--soak" || mode == "--gallery-bench");
            Showcase app(host, state);
            ++generation;
            std::cout << host.driver() << " generation=" << generation << std::endl;
            app.events();
            app.frame();
            if (mode == "--quality-review" || mode == "--quality")
            {
                qualityReview(app, mode == "--quality-review");
                return 0;
            }
            if (mode == "--gallery-bench")
            {
                galleryBenchmark(app);
                return 0;
            }
            if (mode == "--gallery-test")
            {
                galleryTests(app);
                return 0;
            }
            if (mode == "--test")
            {
                if (generation == 1)
                {
                    interactions(app);
                    app.action("rebuild");
                }
                else
                {
                    if (app.ui.input("name").GetValue() != "Rebuilt" || app.state.material != 1 ||
                        app.host.captured() || app.router.modal() || !app.frame())
                        throw std::runtime_error("Device rebuild lost state");
                    std::cout << "PASS re-created device, window, UI and GPU resources\n";
                    return 0;
                }
            }
            else if (mode == "--bench" || mode == "--soak")
            {
                benchmark(app,
                          mode == "--bench" ? 0 : (argc > 3 ? std::clamp(std::stoi(argv[3]), 1, 3600) : 180));
                return 0;
            }
            else if (mode == "--ime")
            {
                platformIME(app);
                return 0;
            }
            else if (mode == "--displays")
            {
                displays(app);
                return 0;
            }
            else if (mode == "--snapshot")
            {
                app.frame("showcase.png");
                app.action("theme");
                app.action("lang");
                app.action("asset");
                app.frame("properties.png");
                return 0;
            }
            else if (mode == "--review")
            {
                app.action("galleryTab");
                app.frame();
                app.frame("gallery.png");
                app.action("desktopTab");
                app.frame();
                app.frame("items.png");
                app.router.menus.open("demoView");
                for (auto key : {SDLK_DOWN, SDLK_RIGHT, SDLK_RIGHT})
                {
                    SDL_Event e{};
                    e.type = SDL_EVENT_KEY_DOWN;
                    e.key.key = key;
                    app.router.dispatch(e);
                }
                app.frame("menus.png");
                app.router.dismiss();
                app.action("canvasTab");
                app.frame();
                app.frame("canvases.png");
                app.action("style");
                app.action("theme");
                app.action("lang");
                app.action("fieldTab");
                app.frame();
                app.frame("fields.png");
                app.action("desktopTab");
                app.frame();
                app.frame("items-light.png");
                app.action("panelTab");
                app.frame();
                app.frame("panels.png");
                app.action("layoutTab");
                app.action("curveTab");
                app.frame();
                app.frame("playground.png");
                return 0;
            }
            else if (!mode.empty())
                throw std::invalid_argument("Unknown option");
            while (!app.quit && !app.restart)
            {
                app.events();
                if (!app.restart && !app.frame())
                    SDL_Delay(30);
            }
            if (app.quit)
                return 0;
            host.cancel();
        }
        catch (const kit::FrameFailure &e)
        {
            if (!mode.empty() || retried)
                throw;
            retried = true;
            std::cerr << "Frame submission failed; rebuilding the device once: " << e.what() << '\n';
        }
}
catch (const std::exception &e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
