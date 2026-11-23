#pragma once

// A game that makes its own samples (a sound chip of its own, say) heard
// through the computer's sound card: on a computer and in the editor's Play
// view. Not the engine's audio (that is SDL3Audio, with deki-audio): for a
// game without it, as PicoPwmAudio is on a Pico.

#include "SDL3Package.h"

#include <cstdint>

namespace DekiSdl3
{

class DEKI_SDL3_API SDL3SampleOutput
{
public:
    /// Fills `out` with `frames` samples, signed 16-bit mono. Called from
    /// SDL's audio thread: it must not wait on the game.
    using FillFn = void (*)(void* context, int16_t* out, int frames);

    /// Starts playing at `sampleRate` samples a second, asking `fill` for
    /// them. False when there is no output device, or one is playing.
    static bool Start(int sampleRate, FillFn fill, void* context);
    /// Stops. A fill in progress is waited for: `context` may go after.
    static void Stop();
};

}  // namespace DekiSdl3
