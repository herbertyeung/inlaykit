#include "Showcase.hpp"
#include <iostream>
#include <stdexcept>
#include <windows.h>

#include <imm.h>

void displays(Showcase &app)
{
    int count = 0;
    auto displays = SDL_GetDisplays(&count);
    mesh::require(displays != nullptr);
    std::unique_ptr<SDL_DisplayID, decltype(&SDL_free)> list(displays, SDL_free);
    float first = 0;
    bool changed = false;
    for (int i = 0; i < count; ++i)
    {
        SDL_Rect r{};
        mesh::require(SDL_GetDisplayUsableBounds(displays[i], &r));
        auto w = app.host.window();
        mesh::require(SDL_SetWindowPosition(w, r.x + 10, r.y + 10));
        mesh::require(SDL_SyncWindow(w));
        app.events();
        app.frame();
        float ratio = SDL_GetWindowDisplayScale(w);
        if (!i)
            first = ratio;
        changed |= first != ratio;
        if (SDL_GetDisplayForWindow(w) != displays[i] ||
            app.host.context().GetDensityIndependentPixelRatio() != ratio)
            throw std::runtime_error("Display routing mismatch");
        std::cout << "display=" << displays[i] << " bounds=" << r.w << 'x' << r.h << " scale=" << ratio
                  << '\n';
    }
    std::cout << (changed ? "PASS mixed DPI" : "SKIP no pair of displays with distinct scales") << '\n';
}
void platformIME(Showcase &app)
{
    // Opt-in probe: the Windows text service needs actual keyboard input in a foreground field.
    auto window = app.host.window();
    auto hwnd = static_cast<HWND>(
        SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    SDL_RaiseWindow(window);
    if (hwnd)
        SetForegroundWindow(hwnd);
    app.events();
    auto &input = app.ui.input("name");
    input.SetValue("");
    input.Focus();
    app.frame();
    bool composing = false, committed = false;
    auto pump = [&](int ms) {
        auto stop = SDL_GetTicks() + ms;
        do
        {
            SDL_Event e;
            while (SDL_PollEvent(&e))
            {
                if (e.type == SDL_EVENT_TEXT_EDITING && e.edit.text && e.edit.text[0])
                    composing = true;
                if (e.type == SDL_EVENT_TEXT_INPUT && e.text.text && Uint8(e.text.text[0]) >= 128)
                    committed = true;
                app.router.dispatch(e);
            }
            app.frame();
        } while (SDL_GetTicks() < stop);
    };
    pump(120);
    auto active = [&] {
        if (!hwnd || hwnd != GetFocus() || hwnd != GetForegroundWindow() || !SDL_TextInputActive(window) ||
            app.host.context().GetFocusElement() != &input || app.quit)
        {
            std::cerr << "foreground=" << (hwnd == GetForegroundWindow()) << " focus=" << (hwnd == GetFocus())
                      << " active=" << SDL_TextInputActive(window)
                      << " field=" << (app.host.context().GetFocusElement() == &input) << '\n';
            throw std::runtime_error("No local Showcase input focus");
        }
    };
    active();
    HKL layouts[32]{};
    int n = GetKeyboardLayoutList(32, layouts);
    struct Restore
    {
        HKL old = GetKeyboardLayout(0);
        ~Restore()
        {
            ActivateKeyboardLayout(old, 0);
        }
    } restore;
    for (int i = 0; i < n; ++i)
        if (LOWORD(reinterpret_cast<ULONG_PTR>(layouts[i])) == 0x804)
        {
            ActivateKeyboardLayout(layouts[i], 0);
            break;
        }
    pump(150);
    auto language = LOWORD(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(0)));
    std::cout << "Windows IME locale=" << language << " foreground=" << (GetForegroundWindow() == hwnd)
              << std::endl;
    if (language != 0x804)
        throw std::runtime_error("No active Simplified Chinese layout");
    if (auto ime = ImmGetContext(hwnd))
    {
        ImmSetOpenStatus(ime, TRUE);
        ImmReleaseContext(hwnd, ime);
    }
    INPUT keys[12]{};
    unsigned i = 0;
    for (WORD code : {'N', 'I', 'H', 'A', 'O', ' '})
    {
        INPUT down{};
        down.type = INPUT_KEYBOARD;
        down.ki.wScan = WORD(MapVirtualKeyW(code, MAPVK_VK_TO_VSC));
        down.ki.dwFlags = KEYEVENTF_SCANCODE;
        keys[i++] = down;
        down.ki.dwFlags |= KEYEVENTF_KEYUP;
        keys[i++] = down;
    }
    for (int key : {VK_CONTROL, VK_SHIFT, VK_MENU, VK_LWIN, VK_RWIN})
        if (GetAsyncKeyState(key) & 0x8000)
            throw std::runtime_error("Modifier held; cancelling IME probe");
    active();
    if (SendInput(i, keys, sizeof(INPUT)) != i)
        throw std::runtime_error("Windows input rejected");
    pump(800);
    std::cout << "preedit=" << composing << " commit=" << committed << " text=" << input.GetValue()
              << std::endl;
    if (!composing || !committed || app.host.composing() || input.GetValue() != "你好")
        throw std::runtime_error("Native IME did not compose and commit the expected text");
    std::cout << "PASS native IME: nihao + Space\n";
}
