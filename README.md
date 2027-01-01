# InlayKit

InlayKit is a C++20 widget library for desktop editors. It grew out of work
on BoneFlow, a 2D animation editor.

[Gallery](#component-gallery) · [Examples](#try-it-on-windows) · [Integration guide](docs/integration.md)

![BoneFlow in Rig mode, showing a red fox with its mesh and bones between the hierarchy and inspector](docs/boneflow-rig.png)

## Component gallery

The [gallery](examples/showcase/Gallery.cpp) runs without BoneFlow.
Select an image to see it at full size.

<table>
  <tr>
    <td width="50%" valign="top">
      <a href="docs/control-states.png"><img src="docs/control-states.png" width="100%" alt="Buttons, a text field, a switch and a tab in four interaction states, with Chinese labels"></a><br>
      <strong>Control states</strong><br>
      Compare buttons, switches and tabs in four states.
    </td>
    <td width="50%" valign="top">
      <a href="docs/property-fields.png"><img src="docs/property-fields.png" width="100%" alt="Numeric and vector fields, an asset picker and a slider in the light theme"></a><br>
      <strong>Property editors</strong><br>
      Type a value or drag the slider to adjust it.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <a href="docs/asset-browser.png"><img src="docs/asset-browser.png" width="100%" alt="Asset thumbnails with a view selector and a search field"></a><br>
      <strong>Asset browser</strong><br>
      Filter 10,000 items without losing your selection.
    </td>
    <td width="50%" valign="top">
      <a href="docs/timeline-curve.png"><img src="docs/timeline-curve.png" width="100%" alt="Timeline keys and a blue curve aligned under the same orange playhead"></a><br>
      <strong>Timeline and curve</strong><br>
      Scrub the timeline and adjust the easing.
    </td>
  </tr>
</table>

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
**Menus & assets** to browse 10,000 items.

In the [audio catalog](examples/catalog/Main.cpp), pick a clip and drag its
gain slider. Press Esc before you let go. The number and waveform both
return to their starting values. The catalog uses 96 simulated recordings
and doesn't play audio.

<details>
<summary>Layout Playground: 3D viewport and curve editor</summary>

![InlayKit's layout playground with a 3D mesh, a property panel and a curve editor](docs/playground.png)

To run the 3D example, put `dxc` with SPIR-V support on `PATH`, build with
`-ShowcaseOnly` and run **Layout Playground.cmd**. Neither the gallery nor
the catalog needs DXC.

</details>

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

Open **View** in the gallery or playground to try a scrolling form, mixed
values, the asset drawer and keyframe selection across tracks. See
[Editing and navigation](docs/ui-components.md) for the APIs and CMake targets.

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

InlayKit is released under the [MIT License](LICENSE).
See [third-party notices](NOTICE.md) for the dependencies.

The BoneFlow screenshot and the fox artwork shown in it are not covered by
InlayKit's MIT license.
