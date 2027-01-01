#pragma once

#include <SDL3/SDL.h>

#include <unordered_map>
#include <vector>

#include "IDekiInput.h"  // from deki-input

namespace DekiSdl3
{

/// Keyboard and mouse input through SDL3.
class SDL3Input : public DekiInput::IDekiInput
{
private:
    bool initialized;
    std::vector<DekiInput::InputEventCallback> m_EventCallbacks;
    bool m_QuitFlag;  // Set when SDL reports a quit event

    std::unordered_map<uint32_t, bool> m_KeyStates;

    int32_t m_MouseX, m_MouseY;
    bool m_MousePressed;

    // The window SDL's text typing is on for, 0 while it is off. It is on
    // only while DekiInput::WantsTextInput(), so the keys a game plays with
    // never go to an input method.
    SDL_WindowID m_TextInputWindow = 0;

    // A KeyDown that types, held until SDL's text for it arrives (just
    // after it) so the one event carries both the key and the character.
    bool m_HasPendingKey = false;
    DekiInput::InputEvent m_PendingKey{};
    // Ctrl, Alt or the system key was held with it: a shortcut, sent even
    // when no text comes.
    bool m_PendingKeyIsShortcut = false;

    // The fingers on the screen, in framebuffer pixels: the first two are a
    // pinch.
    struct Finger
    {
        SDL_TouchID device = 0;
        SDL_FingerID id = 0;
        float x = 0.0f;
        float y = 0.0f;
    };
    std::vector<Finger> m_Fingers;
    // How far apart they were at the last Pinch event.
    float m_FingersApart = 0.0f;

    void ProcessSDLEvent(const SDL_Event& event);
    void OnFinger(const SDL_TouchFingerEvent& event);
    void SendPinch(bool isDown, float times);
    void NotifyCallbacks(const DekiInput::InputEvent& event);
    void SyncTextInput();
    void StopTextInput();
    void FlushPendingKey();
    void SendTypedText(const char* utf8);
    void SendClipboard();
    uint32_t ConvertSDLKeyToGeneric(SDL_Keycode sdlKey);

public:
    SDL3Input();
    virtual ~SDL3Input();

    // DekiInput::IDekiInput interface
    bool Initialize() override;
    void Shutdown() override;
    void Update() override;
    void RegisterEventCallback(const DekiInput::InputEventCallback& callback) override;
    bool IsInitialized() const override;
    bool GetPointerPosition(int32_t* x, int32_t* y) const override;
    bool IsKeyPressed(uint32_t key) const override;

    /// True once SDL has reported a quit event (the window was closed).
    bool CheckForQuit() const;
};

}  // namespace DekiSdl3
