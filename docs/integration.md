# Using InlayKit

## Build from source

The [Windows build script](../build.ps1) prepares the dependencies under
`build/` in the InlayKit checkout. Run it with `-KitOnly` to skip the examples
or `-WidgetsOnly` to skip both the examples and SDL. It uses the Visual Studio
2026 generator, which requires CMake 4.2 or newer. The CMake project itself
requires 3.25 or newer and a C++20 compiler with `std::format`.

If you keep InlayKit in `third_party/inlaykit`, add this after your
application target:

```cmake
add_subdirectory(third_party/inlaykit EXCLUDE_FROM_ALL)
target_link_libraries(my_editor PRIVATE InlayKit::Host)
kit_theme_for(my_editor)
```

For an existing RmlUi application, set `KIT_HOST` to `OFF` before
`add_subdirectory` and link `InlayKit::Widgets` instead. See
[Using your own renderer](#using-your-own-renderer) below.

You can point `KIT_DEPS` at a directory with the same layout as `build/` or
provide dependencies yourself. `Widgets` needs RmlUi 6.3. The default build
uses its FreeType font engine. Building `Host` also requires SDL 3.4 and the
RmlUi 6.3 **source tree**, including `Backends/`. Set `KIT_RML` to that tree
even if your application already provides `RmlUi::Core`.

## Install instead

After a Release build, install into an empty directory:

```powershell
cmake --install build --config Release --prefix "$PWD/build/sdk"
```

In your application, replace `add_subdirectory` with:

```cmake
find_package(InlayKit 0.1 CONFIG REQUIRED COMPONENTS Host)
```

Use `COMPONENTS Widgets` for a build without SDL. Keep the same link target
and `kit_theme_for` call as in the source build. The default installation
includes RmlUi, but not the FreeType or SDL development packages. Here is how
to build the [consumer test](../tests/consumer) from the InlayKit checkout:

```powershell
cmake -S tests/consumer -B build/client -G "Visual Studio 18 2026" -A x64 `
  "-DCMAKE_PREFIX_PATH=$PWD/build/sdk;$PWD/build/prefix;$PWD/build/SDL3-3.4.22"
```

```powershell
cmake --build build/client --config Release
```

```powershell
.\build\client\Release\consumer.exe direct3d12
```

The test checks the stylesheets, opens a window, filters a model and exits.
For an interactive example, see [Field Notes](../examples/catalog/Main.cpp).

The libraries are static. Use the same compiler, architecture and C++ runtime
as your application. RmlUi's build options must match too. For example, the
default SDK uses `RMLUI_THIRDPARTY_CONTAINERS=ON`. Turning it off changes the
layout of `Rml::Element` even in the same release of RmlUi. If you use a custom
RmlUi build, build InlayKit from source against that same target.

Rebuild clients when updating the SDK. `EditorKit` and
`InlayKit` refer to the same libraries in this installation. Older EditorKit
packages only know the old name.

## Files next to the executable

`kit_theme_for` copies `Tokens.rcss` and `Widgets.rcss`. Copy your own RML
and stylesheets as well. The Windows host built by the script also needs
`SDL3.dll`. `Host::loadDocument` resolves paths relative to the executable.
Load the shared styles first so your rules can override them:

```xml
<rml>
<head>
  <link type="text/rcss" href="Tokens.rcss"/>
  <link type="text/rcss" href="Widgets.rcss"/>
</head>
<body>
  <input id="gain" type="text" style="left:16dp; top:16dp; width:100dp;"/>
</body>
</rml>
```

## Editing a value

Save that document as `Mixer.rml`. The field holds a draft. Press Enter to
commit a valid number. An out-of-range value stays in the field and the
application gets no callback. Press Esc to restore the last accepted value.

```cpp
#include <kit/Router.hpp>

int main()
{
    kit::Host host("Mixer");
    auto& doc = host.loadDocument("Mixer.rml");
    kit::View view(doc);
    float gain = 0;
    kit::NumericInput field{view.input("gain"), -24, 12, 0.5f, 1};
    field.set(gain);
    kit::PropertyView form;
    form.bind(field);

    bool running = true;
    kit::Router input(host, doc);
    input.properties = &form;
    input.close = [&] { running = false; };
    input.commit = [&](kit::NumericInput& draft) {
        if (auto value = draft.read())
            gain = *value;
        draft.set(gain);
    };

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event))
            input.dispatch(event);
        view.update();
        if (host.begin())
            host.end();
        else
            SDL_Delay(30);
    }
    host.cancel();
}
```

`Router::dispatch` forwards events to RmlUi. Don't send the same event to
`Host::route` a second time. Call `end()` exactly once for each successful
`begin()`. A minimized window can return `false` from `begin()`.

Keep the host, document, controls and router on one UI thread. Construct them
in that order and destroy them in reverse. Cancel any drag and close popups
before changing bindings. A router borrows registered controls, so don't
destroy them in a callback.

`PropertyView::reset` replaces the fields it owns. If you passed any of them
to `Router::slider` or `Router::label`, destroy that router **before** the
reset. After a successful reset, call `find` again and register the new
fields with a new router. For a panel that changes often, use
`Router::properties` to look fields up instead of keeping fixed bindings.

## Using your own renderer

`Host` initializes and shuts down SDL and RmlUi for the process. If your
application already manages them, link `Widgets` alone. Supply the RmlUi
render interface, initialize RmlUi and register the canvas before loading
any document:

```cpp
#include <kit/Components.hpp>

// Keep this instance alive until after Rml::Shutdown().
Rml::ElementInstancerGeneric<kit::Canvas> canvas;
Rml::Factory::RegisterElementInstancer("canvas", &canvas);
```

Your application handles input and frame submission. The SDL event router,
menus and `ItemView` are part of `Host`. The [models](../include/kit/Models.hpp),
[tree and canvas](../include/kit/Components.hpp), [numeric fields](../include/kit/Properties.hpp)
and [curve and timeline controls](../include/kit/Controls.hpp) are in `Widgets`.

## Fonts and styling

Set `HostOptions::fonts` to replace the Windows defaults. The shared styles
use the `studio` and `icons` family names. Include fallback faces for the
scripts you display. The SDK doesn't include the Windows system fonts.

The [design tokens](../include/kit/Design.def) supply the default colors and
sizes. Use `View::theme` to apply a `kit::Theme` to both the document and
canvas palette. See [the catalog theme](../examples/catalog/Main.cpp) for an
example. If you use custom artwork, supply textures yourself; the SDL GPU
backend doesn't load image files.

## Editing and navigation components

See [Editing and navigation](ui-components.md) for the optional timeline and
workspace targets, precise fields, revisable menu state, virtual lists and
modal input routing. The gallery and playground share the same examples.

## Known issues

- If you switch fields during IME composition and the window then loses
  focus, the new field can lose text. This was reproduced with simulated
  SDL editing events, not a system input method.
- A numeric field can show a value the application never received. Two
  cases are opening a menu with F10 before committing the edit, and dragging
  a typed value away and back before pressing Tab.
- A menu opened near the bottom of a window can overlap its own button and
  select a command on the opening click.
- Ctrl-dragging one of several selected items can remove it from the set
  passed to the drop callback.
