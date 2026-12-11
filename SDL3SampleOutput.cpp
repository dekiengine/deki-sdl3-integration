#include "SDL3SampleOutput.h"

#include <SDL3/SDL.h>

#include <deki/LogSystem.h>

namespace DekiSdl3
{

namespace
{

// Frames asked for per pass of the callback, on its stack.
constexpr int kSampleChunkFrames = 512;
// Set by whatever hosts the game to have it play silence: the editor's Play
// view has a switch for it. (SDL3Audio.cpp obeys it too.)
constexpr const char* kHostMutedHint = "DEKI_AUDIO_MUTED";

SDL_AudioStream* s_SampleStream = nullptr;
SDL3SampleOutput::FillFn s_SampleFill = nullptr;
void* s_SampleContext = nullptr;
bool s_SampleStartedAudio = false;

void SDLCALL FillSamples([[maybe_unused]] void* userdata, SDL_AudioStream* stream, int additionalAmount,
                         [[maybe_unused]] int totalAmount)
{
    const int frameBytes = static_cast<int>(sizeof(int16_t));
    int16_t chunk[kSampleChunkFrames];
    while (additionalAmount > 0 && s_SampleFill)
    {
        const int wanted = (additionalAmount + frameBytes - 1) / frameBytes;
        const int frames = wanted < kSampleChunkFrames ? wanted : kSampleChunkFrames;
        s_SampleFill(s_SampleContext, chunk, frames);
        // Asked for all the same, so the game's sound goes on in step; what
        // hosts the game (the editor's Play view) may want it not heard.
        if (SDL_GetHintBoolean(kHostMutedHint, false))
        {
            SDL_memset(chunk, 0, static_cast<size_t>(frames) * frameBytes);
        }
        SDL_PutAudioStreamData(stream, chunk, frames * frameBytes);
        additionalAmount -= frames * frameBytes;
    }
}

}  // namespace

bool SDL3SampleOutput::Start(int sampleRate, FillFn fill, void* context)
{
    if (s_SampleStream || !fill || sampleRate <= 0)
    {
        return false;
    }
    if (!SDL_WasInit(SDL_INIT_AUDIO))
    {
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        {
            DEKI_LOG_WARNING("SDL3SampleOutput: no audio: %s", SDL_GetError());
            return false;
        }
        s_SampleStartedAudio = true;
    }
    s_SampleFill = fill;
    s_SampleContext = context;
    SDL_AudioSpec spec;
    spec.format = SDL_AUDIO_S16;
    spec.channels = 1;
    spec.freq = sampleRate;
    s_SampleStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &FillSamples, nullptr);
    if (!s_SampleStream)
    {
        DEKI_LOG_WARNING("SDL3SampleOutput: no output device: %s", SDL_GetError());
        Stop();
        return false;
    }
    // Opened paused.
    SDL_ResumeAudioStreamDevice(s_SampleStream);
    return true;
}

void SDL3SampleOutput::Stop()
{
    if (s_SampleStream)
    {
        // Waits for a callback in progress, so the game is not asked after.
        SDL_DestroyAudioStream(s_SampleStream);
        s_SampleStream = nullptr;
    }
    s_SampleFill = nullptr;
    s_SampleContext = nullptr;
    if (s_SampleStartedAudio)
    {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        s_SampleStartedAudio = false;
    }
}

}  // namespace DekiSdl3
