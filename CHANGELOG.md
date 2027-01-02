# Changelog

Notable changes to `deki-sdl3-integration`. Engine and editor changes are in the
[engine changelog](https://github.com/dekiengine/deki-engine/blob/master/CHANGELOG.md).

A package's `minEngine` names the engine version it needs. Before 1.0 a
breaking change bumps the minor across the editor, the engine and every
package together, so a package with no changes of its own is still released
alongside one that has them.

## Unreleased

### Added
- **A screen that follows its window** (`followWindow` of `SDL3DisplaySetup`, off
  by default): the window can be resized, and in a browser the game fills the
  page, in the phone's own pixels, and turns with it.
- **Pinching with two fingers** on a touchscreen, as deki-input's `Pinch` event.
  A finger's Mouse events say so (`InputEvent::touch`). Needs deki-input
  0.72.1; with an earlier one both are left out.

## 0.72.2

### Fixed
- **In a browser, frames follow the screen.** They ran on a timer, which drew
  some that were never shown and out of step with the rest.

## 0.72.0

### Added
- **The mouse wheel, and the right and middle buttons as events of their own**
  (deki-input's `MouseWheel`, `MouseRightButtonDown`, `MouseMiddleButtonDown`
  and their `Up`). Needs the deki-input that has them.

### Changed
- Only the left button clicks. Every button did, so a right click pressed the
  button under it.

## 0.70.0

### Added
- **Ctrl+V (Cmd+V on a Mac) pastes into a text box.** The clipboard is read
  only then, and only while a text box has the focus.

## 0.60.1

### Fixed
- **Typing in a text box gives the letters typed.** Shift typed nothing (`A`
  came out `a`, `!` came out `1`), letters past English (ñ, é, ü) were
  dropped, and an input method could not type Japanese, Chinese or Korean.
  While a text box has the focus, the window turns the system's typing on and
  each KeyDown carries its character; an accent key waits for its letter
  (`^` then `e` gives `ê`). Typing is off otherwise, so the keys a game plays
  with never go to an input method. Needs `deki-input` 0.60.1, which says when
  a text box asks: `minEngine` is 0.60.1.

## 0.60.0

### Changed
- Code moved off C idioms, with no change in behaviour: `[[maybe_unused]]` in
  place of `(void)x`, `()` in place of `(void)` in parameter lists.

## 0.50.0

### Added
- **`SDL3SampleOutput`**: a game that makes its own samples (a sound chip of
  its own, say) plays them through the sound card with
  `Start(sampleRate, fill, context)` and `Stop()`, on a computer and in the
  editor's Play view. For a game without deki-audio.
- **The editor's sound switch is obeyed.** While the SDL hint
  `DEKI_AUDIO_MUTED` is set (the Play view's speaker button sets it),
  `SDL3SampleOutput` and `SDL3AudioSetup`'s output play silence; the game's
  sound goes on in step.
- **Sound.** `SDL3AudioSetup` plays deki-audio's mixer through the computer's
  speakers, or the browser's in a Web build: Sample Rate (48000), Channels
  and Initial Volume. It starts with the first sound. Without deki-audio in
  the project it does nothing and the game starts as usual.
- The editor's Play view plays the game's sound too, from Play until Stop,
  and pauses it with the game.

### Changed
- `minEngine` 0.50.0: uses what is new in engine 0.50.0, so an older editor keeps
  this package's previous version.

## 0.40.0

### Changed
- `minEngine` 0.40.0: built against engine 0.40.0. A build of this package
  from before does not load and is rebuilt.

### Added
- A gamepad's sticks are also read as sticks (`DekiInput::GetStick`): the
  one pushed furthest on any connected pad.
- Gamepads. `SDL3InputSetup` reads every connected pad as keys, the same keys a
  handheld's buttons send: the D-pad and left stick are the arrows, A and
  Start Enter, B Esc, X Space, Y Tab, Back Backspace, LB and RB Q and E, LT and
  RT Z and C. Its events come from the source "Gamepad". **Enable Gamepad**
  turns it off.

## 0.30.0

### Changed
- `minEngine` 0.30.0: built against engine 0.30.0. A build of this package
  from before does not load and is rebuilt.

### Declares the capabilities it uses
- `package.json` has `"capabilityDefines": ["opengl"]`: its GL presenter tests
  `DEKI_CAPABILITY_OPENGL`. The editor reads them instead of knowing `opengl`
  itself; needs the editor from this release.

### Added
- `SDL3GLDisplay`: where the platform provides `opengl`, the window presents
  through OpenGL and deki-rendering's `GLPresenter`, so the frame is built on
  the GPU and deki-3d's meshes draw straight into it. `SDL3DisplaySetup`'s
  `presentThroughOpenGL` (on by default) chooses it; SDL's GPU API remains the
  fallback.
- `SDL3DisplaySetup.draw2DOnGpu` (on by default): presenting through OpenGL,
  the 2D is drawn on the GPU too, by the presenter, and the CPU draws
  no pixels. The frame buffer then holds only what code writes into it
  directly, so a screenshot of it misses the 2D; turn it off for that, or to
  see the 565 rounding a device's screen shows.

## 0.22.0

### Added
- On Linux and macOS the game's window has the Deki cat as its icon. Windows
  takes it from the exe (deki-desktop-integration).

### Changed
- The game's window is drawn with SDL's GPU API (Direct3D 12 on Windows,
  Vulkan on Linux, Metal on macOS) instead of SDL's OpenGL renderer. It never
  waits for the display, so a hidden or background window cannot stall it.
- Every screen format updates only what changed; before, only RGB565 did.
  RGB888 frames show correctly: their 3-byte pixels were copied into a 4-byte
  texture.
- UI overlays are gone: nothing in the engine creates one.
- `minEngine` 0.22.0: built against engine 0.22.0. A build of this package
  from before does not load and is rebuilt.

## 0.21.0

### Added
- The clock gives microseconds (`GetTicksUs`), so the engine times frames
  finer than a millisecond.

### Changed
- `minEngine` 0.21.0: built against engine 0.21.0. A build of this package
  from before does not load and is rebuilt.

## 0.19.0

### Changed
- `minEngine` 0.19.0: built against engine 0.19.0, whose component metadata records the package each class is in. A build of this package from before does not load and is rebuilt.

### Added
- Japanese, Simplified Chinese and Korean: `editor/lang/ja.json`, `zh.json`
  and `ko.json` translate the names, tooltips and enum values this
  package's components show in the Inspector.

## 0.18.0

### Changed
- `minEngine` 0.18.0. Reflection ABI 21: the package must be rebuilt.
- **Names follow the code style** (deki-engine/docs/codestyle): types, functions and enum values are PascalCase, constants kPascalCase, members m_PascalCase, locals and parameters camelCase. The code is formatted with clang-format 22.
- The functions the editor finds by name are PascalCase: DekiSDL3RegisterComponents, DekiSDL3GetAutoComponentCount, DekiSDL3EnsureRegistered and the rest. Built against engine ABI 21; a build of this package from before does not load and is rebuilt.

### Removed
- The former names from before 0.16.0 (bare class names, and deki-gpio's
  `DekiEsp32::ESP32PinSetup`). A scene that old is upgraded with 0.17 first.

## 0.17.0

### Changed
- `minEngine` 0.17.0. Reflection ABI 20: the package must be rebuilt.
- The simulator window emulates the platform's pixel format too
  (`DEKI_SCREEN_COLOR_FORMAT`), which the display reports to the engine.
- The simulator window emulates the target platform's screen
  (`DEKI_SCREEN_WIDTH` x `DEKI_SCREEN_HEIGHT`) at a whole-number
  `windowScale`; `windowWidth` and `windowHeight` are gone. The display reports
  the screen's size, which is what the engine sizes the framebuffer to.
- Key ids come from deki-input's `Keys.h` instead of a copy of the numbers
  here. Tab and Delete are reported now; they used to be dropped.

## 0.16.0

### Fixed
- The input setup compiles in a runtime build. It calls into deki-input, whose
  namespace shares its name with its class, so a bare `DekiInput::` finds the
  namespace and not the class that owns `SetInput`. This code sits behind
  `#if !defined(DEKI_EDITOR)`, so the editor-side package compile check never
  saw it and only a simulator or firmware build did.

### Changed
- **Moved into the `DekiSdl3` namespace.** Every component was declared at global
  scope, which made its identity a bare class name — the name a scene file
  stores and the name the registry keys on — so two packages defining one name
  collided there with nothing to tell them apart. Each component carries
  `DEKI_FORMER_NAME` with the name it was saved under before, so existing
  scenes load unchanged and are written back qualified on the next save.
  Code naming these types needs the namespace: `using namespace DekiSdl3;` or a
  qualified name.
- Enum properties are stored by name rather than by number, so appending to an
  enum or reordering one no longer changes what a saved scene means. Files
  written before this still read.
- `minEngine` 0.16.0. Reflection ABI 17: the package must be rebuilt.

## 0.15.0

### Changed
- `Present` and `PresentRegions` take a `Deki::ColorFormat` instead of an
  `int`.
- Allocates through the engine with an explicit region instead of `new[]` and
  `malloc`.
