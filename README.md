# Deki SDL3 Integration

Docs: https://dekiengine.github.io/deki-sdl3-integration/ (components and properties, generated from the code)

SDL3 display, input, and filesystem integration for the Deki Engine.

Part of [Deki Engine](https://github.com/dekiengine/deki-engine).

## Namespace

Types live in `DekiSdl3`. Scene files store the qualified name, and so does code:

```cpp
using namespace DekiSdl3;
obj->AddComponent<SomeComponent>();
```

## Install

Package Manager in the Deki Editor, or `DekiEditor --packages-add deki-sdl3-integration <project>`.

## Dependencies

| Dependency | Type |
|---|---|
| `deki-input` | Deki package |
| `SDL3` (3.2.8) | External (zlib License) |

## Gamepads

With **Enable Gamepad** on (the default), `SDL3InputSetup` reads every connected
gamepad as the keys a handheld's buttons send: the D-pad and left stick are the
arrows, A and Start Enter, B Esc, X Space, Y Tab, Back Backspace, LB and RB Q
and E, LT and RT Z and C. Both sticks are also read as sticks
(`DekiInput::GetStick`), from whichever pad has them pushed furthest. The
editor's Play view reads gamepads the same way.

Two fingers on a touchscreen are a `Pinch` event, in a browser on a phone too.

## A screen of any size

The window shows the target platform's screen, at `windowScale`. With
`followWindow` on, it can be resized and the screen is as large as it, in the
monitor's own pixels. In a browser the game then fills the page, or what the page
gives the canvas, and turns with a phone. The camera scales to it: see
[Screens](https://dekiengine.github.io/docs/guide-screens.html).

## Partial present

`SDL3Display::PresentRegions` uploads only the changed rectangles of an RGB565
framebuffer (`SDL_LockTexture` with a rect) when the project's dirty-rect
tracking is on; the window is still redrawn from the texture every frame.
Other framebuffer formats use the whole-frame path.

## Presenting through OpenGL

Where the platform provides `opengl`, `SDL3DisplaySetup` opens an OpenGL
window instead (`SDL3GLDisplay`), presented by deki-rendering's `GLPresenter`:
the frame is built on the GPU, and deki-3d draws meshes straight into it
rather than reading them back. The context is OpenGL ES 3.0 on Linux, the API a handheld
has, and desktop OpenGL 3.3 core elsewhere. The frame buffer is then RGB565A8,
whatever the platform's screen format, so the 2D can be composed in layers.

`presentThroughOpenGL` turns it off. Without OpenGL, or if it does not
come up, the window is `SDL3Display` over SDL's GPU API as before.

Presenting through OpenGL, the 2D is drawn on the GPU too: sprites, text,
shapes, particles and tiles go straight into the frame, and the CPU draws no
pixels. `draw2DOnGpu` turns that off, and the 2D is drawn on the CPU and
uploaded as a layer. The GPU keeps 8 bits a channel where a device's screen
rounds to 565, so gradients and blends come out a little smoother than on the
device; the frame buffer holds only what code writes into it directly, so a
screenshot taken from it misses the 2D.

## Community

Questions, ideas and what you made with Deki: [the Deki Discord](https://dekiengine.com/discord/).

## License

Apache 2.0. See [LICENSE](LICENSE).

Third-party licenses are listed in [NOTICE](NOTICE).
