# InlayKit

InlayKit is a C++20 widget library for desktop editors. It includes property
fields you can drag to adjust, trees and asset browsers that draw only the
visible rows, and canvases for timelines, curves and previews.

The [audio catalog](examples/catalog/Main.cpp) is a small example. Pick a clip,
drag its gain slider, then press Esc before you let go. The number and waveform
both return to their starting values. The slider and the text field share one
value, and the application decides when to save it.

![InlayKit's layout playground with a hierarchy, a viewport, a property panel and a curve editor](docs/playground.png)

## Try it on Windows

The build script targets Windows x64. It uses PowerShell 7.4 or later, CMake
4.2 or later, Visual Studio 2026 with Desktop development with C++, the Windows
SDK, `curl.exe` and `tar.exe`. The examples load Segoe UI, Segoe MDL2 Assets
and Microsoft YaHei from Windows. **Microsoft YaHei is required even in English.**

From the repository root:

```powershell
pwsh -File .\build.ps1
```

The first build downloads RmlUi 6.3, FreeType 2.14.1 and SDL 3.4.22, checks
their SHA-256 hashes and builds under `build/`. Run either example from there:

```powershell
.\build\Release\kit_gallery.exe
```

```powershell
.\build\Release\kit_catalog_demo.exe
```

In the gallery, click **English** in the top right to switch languages. Try
**Menus & assets** to browse 10,000 items. The catalog uses 96 simulated
recordings. It doesn't open audio files or play sound.

The gallery draws its preview with the canvas API. For the 3D mesh shown
above, put `dxc` with SPIR-V support on `PATH`, build with `-ShowcaseOnly`
and run **Layout Playground.cmd**. Neither of the other examples needs DXC.

## Use it in an editor

InlayKit uses [RmlUi](https://github.com/mikke89/RmlUi) for layout, styling
and text input. Your application supplies the document, data and commands.

- **`InlayKit::Widgets`** links to RmlUi Core. Use it if you already own the
  window and renderer. It has no SDL dependency.
- **`InlayKit::Host`** adds an SDL3 window, rendering, input routing, menus
  and the interactive asset browser. It includes `Widgets`.

With the [installed package](docs/integration.md):

```cmake
find_package(InlayKit 0.1 CONFIG REQUIRED COMPONENTS Host)
target_link_libraries(my_editor PRIVATE InlayKit::Host)
kit_theme_for(my_editor)
```

The [integration guide](docs/integration.md) covers source builds, runtime
files, event handling and object lifetimes. The C++ namespace is `kit`.
Existing projects can still use `find_package(EditorKit)` and `EditorKit::`
targets.

## Status

This is a preview for Windows x64 with MSVC. The supplied host owns one
window and runs on one UI thread. Drag and drop stays inside that window.
Other operating systems haven't been verified.

There are [known issues with text input, numeric edits and drag selection](docs/integration.md#known-issues).
Try those interactions with sample data before using the library in an editor.

Run the tests for your build with:

```powershell
ctest --test-dir build -C Release --output-on-failure --no-tests=error
```

The window tests need a desktop and graphics drivers. For just the model
tests, build with `-WidgetsOnly`.

The optional Windows IME probe needs a `-ShowcaseOnly` build and a Simplified
Chinese Pinyin input method. CTest never runs it, and `verify.ps1 -Platform`
skips it if the playground isn't built. The probe switches keyboard layouts on
the test thread and sends real keystrokes to the foreground window. Don't
change focus or type while it runs.

## License

[MIT](LICENSE). See [third-party notices](NOTICE.md) for the dependencies.
