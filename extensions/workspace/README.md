# InlayKitWorkspace 0.1.4

This C++20 header-only extension is built with InlayKit Host. Installed clients
use `find_package(InlayKitWorkspace 0.1.4 EXACT CONFIG REQUIRED)` and link
`InlayKit::Workspace`. Load `Workspace.rcss` from `InlayKitWorkspace_STYLE_DIR`
after `Widgets.rcss`. The extension depends on InlayKit 0.1.2 Host.

- `kit::SplashWindow` shows a borderless 16:9 image before host initialization. It requests centering, but the window manager may choose the position. Pass a borrowed SDL surface and preferred width. On the main thread call `close()` after presentation, before host destruction.

- `kit::Toolbar` stores a normalized viewport anchor, docking edge, orientation and lock/label flags. Persist it with the host's workspace. Layout changes never write document data.
- `kit::ToolbarGroup` borrows an element with class `toolbar`, its `barGrip` canvas and stable `Toolbar` state. Use standard buttons, with `icon` and `caption` children. Bind grip painting once. During layout supply visible buttons, the widest caption text width (excluding the icon and padding) and reserved `ToolRect` areas in dp, locked groups first. A failed layout returns false; callers can retry with a larger area. Use `drag` on a grip press and `menu` on a context request. All screen input is in physical pixels.
- `kit::Dialog` derives from `Popup`. Register buttons in the focus list and use `keepOpen` for commands that stay in the dialog. Body and backdrop clicks are ignored. When all forms on a router are dialogs, call `Dialog::routeWindowEvent(host, router, event)` before dispatch and consume handled events. Escape and close commands remain with the router. Dismiss and destroy the dialog before destroying its overlay.
- `kit::NumberSteppers` binds one numeric text input per positioned wrapper with `bind(view, inputId, step)`. Route button commands to `command` and non-modal keyboard events to `key`. Position and hide the wrapper as a unit. Arrows change draft text only; validation and submission remain with the caller.
- `kit::PopupField` attaches to a text input registered in `Popup` choices and `keepOpen`. Let `route` handle editing keys before router dispatch and `skipHidden` follow it, except while menus are active.
- Theme samples use standard `button` elements with `themeSample` and `sampleLight` or `sampleDark`, `sampleSide` and `sampleLine` children. `chosen` indicates the draft theme.

Use these APIs on the owning UI thread. The host must keep the document, view, controls and state alive until capture and menus are dismissed, and detach `PopupField` before destroying its input.

## 0.1.4 form composition

Use a single overlay and a single router on the UI thread. For form-aware windows,
call `router.dispatchForm(event)` once per event. The older
`if (!Dialog::routeWindowEvent(host, router, event)) router.dispatch(event);`
adapter still consumes handled window events. Do not chain the two policies.
If migrating from 0.1.3, the base router now skips ineligible choices and
routes text editing keys. PopupField is optional for those paths.

The same markup accepts `kitPrompt`, `kitParameters`, `kitPreview` or
`kitWorkflow` (420, 580, 860 and 1020dp maximum width, respectively).
The title, status line and footer do not scroll. Register only actual controls.

```html
<button id="trigger">Playback settings</button>
<div id="dialog" class="overlay scrim hidden">
  <div class="pop kitForm kitParameters">
    <div class="kitFormTitle">Playback</div>
    <div class="kitFormBody">
      <div class="kitFormRow">
        <div class="name">Duration</div><input type="text" id="duration"/>
        <div class="unit">s</div>
      </div>
    </div>
    <div class="kitFormStatus" id="status"/>
    <div class="kitFormFooter">
      <button class="cancel" id="cancel">Cancel</button>
      <button class="primary" id="apply">Apply</button>
    </div>
  </div>
</div>
```

```cpp
kit::Dialog form(view.get("trigger"), view.get("dialog"),
                 {&view.input("duration"), &view.get("cancel"), &view.get("apply")});
form.keepOpen = {"duration", "apply"};
router.open(form);
// During validation failure, before returning from the command handler:
view.text("status", "Enter 0 to 600 seconds.");
view.input("duration").SetClass("invalid", true);
form.locate("duration");
```

Call `router.dismiss()` on successful commit. Keep modal inputs alive until
dismissal and never store a second active popup over a pending form.
The source example `examples/showcase/Forms.hpp` shows live preview,
first-error focus, a cancellable UI-thread batch over an immutable snapshot and
explicit confirmation. External jobs must post results to the owning UI thread,
check a per-open generation and target before applying any result and provide a
cancel action only in cancellable phases. The sample has no background workers.
