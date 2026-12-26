#include "Showcase.hpp"
#include <iostream>

int main(int argc, char **argv)
try
{
    Settings state;
    state.gallery = true;
    for (;;)
    {
        kit::Host host("InlayKit / Component Gallery", argc > 1 ? argv[1] : "auto", false);
        Showcase app(host, state);
        while (!app.quit && !app.restart)
        {
            app.events();
            if (!app.quit && !app.restart && !app.frame())
                SDL_Delay(30);
        }
        host.cancel();
        if (app.quit)
            return 0;
    }
}
catch (const std::exception &error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
