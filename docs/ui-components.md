# Editing and navigation in InlayKit 0.1.2

The **View** menu in Component Gallery and Layout Playground opens each example.
Try **Ctrl+Shift+K** to select keyframes across tracks. Use the arrow keys to
move between source keys and tracks, and Ctrl to extend the selection. The
curve shows reference amplitude. Zooming changes the view, not the source times.

## Link the extensions

The normal build includes Timeline with Widgets and Workspace with Host.
The two extensions have separate versions. Use only the targets you need.
For an installed SDK:

```cmake
find_package(InlayKit 0.1.2 EXACT CONFIG REQUIRED COMPONENTS Host)
find_package(InlayKitTimeline 0.1.1 EXACT CONFIG REQUIRED)
find_package(InlayKitWorkspace 0.1.4 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE InlayKit::Workspace InlayKit::Timeline)
kit_theme_for(app)
add_custom_command(TARGET app POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${InlayKitWorkspace_STYLE_DIR}/Workspace.rcss" "$<TARGET_FILE_DIR:app>" VERBATIM)
```

Load Tokens.rcss, Widgets.rcss and Workspace.rcss in that order. With
`add_subdirectory`, link the same targets and use the stylesheet under
`extensions/workspace`. On Windows also deploy the matching SDL3.dll.
The EditorKit, EditorKitTimeline and EditorKitWorkspace package names still
work with the corresponding `EditorKit::` targets. Rebuild consumers with
the new headers, including callers of previously inline popup navigation.

## Forms and precision

A popup borrows its trigger, overlay and unique-ID controls until dismissal.
Use `keepOpen` for input and validation actions and dismiss after a successful
commit. Navigation skips hidden, disabled and detached options. If no choice
is eligible, `highlighted()` may be empty. Keep all bindings on the UI thread.

For persistent forms use `router.dispatchForm(event)` instead of `dispatch`.
On focus loss or a display change the transient menu closes and the draft
stays open. Do not forward the event to Host again. Use normal `dispatch`
for transient popups. See the Workspace examples for prompt, parameter,
preview and workflow layouts. Only the body scrolls; `Dialog::locate(id)`
focuses a registered field and reveals the error. Cancel or invalidate
pending jobs before reopening. The example checks a batch one item per frame.

```cpp
kit::DecimalDraft duration(view.input("duration"), 0., 600., "s");
duration.begin(std::nullopt); // Start with differing values.
// On Apply, after composition has ended:
bool accepted = duration.commit([&](double seconds) {
    return applyDuration(seconds);
});
```

Bind an untruncated text field and display the unit separately. An unchanged
mixed field leaves individual values alone. A rejected commit retains the
draft. Use `cancel()` to restore its baseline. For atomic forms, read and
validate all fields before writing any. Existing float controls remain float.

## Menus, trees and assets

- `MenuBar::decorate` chooses an optional icon, reason, danger color and Shift
  modifier for an action. Keep it side-effect free; shortcut matching also
  uses it. `Action::Heading` is never a command. Long menus accept wheel,
  arrow, Home and End navigation. Disabled top-level menus block shortcuts.
- `Tree::reveal(sourceIndex)` opens the ancestor path without selecting it.
  Rebind after reordering. Map stable keys to current indices in your model.
  Update after a density change, reveal, then update again. Use `decorate`
  for additional selection markers. The example uses Ctrl to add rows.
- The drawer and gallery reuse one ItemView. After filtering and layout,
  use `revealId(id)` and update again. A filtered-out ID returns false.
  Empty-result Ctrl+A leaves the original selection alone.
- Turn on **Keep selection** to try a context menu that leaves selection
  unchanged. Right-click or Shift+F10 dispatches `kititemcontext` on the
  canvas. Read `item_id` (-1 for blank space), `mouse_x` and `mouse_y` in
  physical pixels. Stop propagation to replace the built-in menu.

## Check the installed package

With a Windows Release build that includes both sets of examples, run
`tests/ReleaseSDK.ps1 -Dependencies build -Destination build/rc` in PowerShell
7.4 or later. Use a fresh destination. The archive includes the dependencies
prepared by the build script. After extracting, run from its top directory:

```powershell
cmake -S samples/consumer -B ../client -G "Visual Studio 18 2026" -A x64 "-DCMAKE_PREFIX_PATH=$PWD" -DQUALIFY_RELEASE=ON
cmake --build ../client --config Release --target installed
../client/Release/installed.exe direct3d12
```

Run `bin/kit_gallery.exe direct3d12` or `bin/kit_showcase.exe direct3d12 --playground`
to try the examples. SHA256SUMS lists the files relative to the extracted root.
