#include "SDL3Input.h"
#include "DekiInput.h"  // from deki-input
#include "Keys.h"  // from deki-input

#include <deki/Engine.h>
#include <deki/providers/IRenderSystem.h>

namespace DekiSdl3
{

namespace
{
// Mouse events arrive in window pixels, but the engine's screen-to-world math
// expects framebuffer pixels. The window is larger than the framebuffer by
// windowScale, so coordinates are scaled down before dispatch. Window and
// framebuffer share an aspect ratio, so a straight ratio is exact, with no
// letterbox offset.
void WindowToFramebuffer(SDL_WindowID windowID, float& x, float& y)
{
    SDL_Window* window = SDL_GetWindowFromID(windowID);
    if (!window)
    {
        return;
    }
    int winW = 0, winH = 0;
    SDL_GetWindowSize(window, &winW, &winH);
    if (winW <= 0 || winH <= 0)
    {
        return;
    }

    Deki::IRenderSystem* rs = Deki::Engine::GetInstance().GetRenderSystem();
    if (!rs)
    {
        return;
    }
    int32_t fbW = rs->GetScreenWidth();
    int32_t fbH = rs->GetScreenHeight();
    if (fbW <= 0 || fbH <= 0)
    {
        return;
    }

    x *= static_cast<float>(fbW) / static_cast<float>(winW);
    y *= static_cast<float>(fbH) / static_cast<float>(winH);
}

// The next code point of UTF-8 text, moving `text` past it. 0 at the end. A
// broken sequence is skipped a byte at a time and gives nothing.
uint32_t NextCodePoint(const char*& text)
{
    while (*text)
    {
        const auto lead = static_cast<unsigned char>(*text);
        int length = 0;
        uint32_t point = 0;
        if (lead < 0x80)
        {
            ++text;
            return lead;
        }
        if ((lead & 0xE0) == 0xC0)
        {
            length = 2;
            point = lead & 0x1F;
        }
        else if ((lead & 0xF0) == 0xE0)
        {
            length = 3;
            point = lead & 0x0F;
        }
        else if ((lead & 0xF8) == 0xF0)
        {
            length = 4;
            point = lead & 0x07;
        }
        bool whole = length > 0;
        for (int i = 1; whole && i < length; ++i)
        {
            const auto next = static_cast<unsigned char>(text[i]);
            whole = (next & 0xC0) == 0x80;
            point = (point << 6) | (next & 0x3F);
        }
        if (!whole)
        {
            ++text;
            continue;
        }
        text += length;
        return point;
    }
    return 0;
}
}  // namespace

SDL3Input::SDL3Input()
    : initialized(false),
      m_QuitFlag(false),
      m_MouseX(0),
      m_MouseY(0),
      m_MousePressed(false)
{
}

SDL3Input::~SDL3Input()
{
    Shutdown();
}

bool SDL3Input::Initialize()
{
    if (initialized)
    {
        return true;
    }
    initialized = true;
    m_QuitFlag = false;
    return true;
}

void SDL3Input::Shutdown()
{
    StopTextInput();
    m_HasPendingKey = false;
    initialized = false;
}

void SDL3Input::Update()
{
    if (!initialized)
    {
        return;
    }

    SyncTextInput();

    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        ProcessSDLEvent(event);
    }
    // A key whose text never came goes as it is if it was a shortcut.
    FlushPendingKey();

    // Update mouse state (scale window pixels down to framebuffer pixels)
    float mx, my;
    SDL_MouseButtonFlags mouseState = SDL_GetMouseState(&mx, &my);
    if (SDL_Window* focus = SDL_GetMouseFocus())
    {
        WindowToFramebuffer(SDL_GetWindowID(focus), mx, my);
    }
    m_MouseX = static_cast<int32_t>(mx);
    m_MouseY = static_cast<int32_t>(my);
    m_MousePressed = (mouseState & SDL_BUTTON_LMASK) != 0;
}

void SDL3Input::ProcessSDLEvent(const SDL_Event& event)
{
    // Events keep their order: a held key goes before anything but its text.
    if (event.type != SDL_EVENT_TEXT_INPUT)
    {
        FlushPendingKey();
    }

    DekiInput::InputEvent inputEvent;
    inputEvent.timestamp = static_cast<uint32_t>(SDL_GetTicks());

    if (event.type == SDL_EVENT_QUIT)
    {
        m_QuitFlag = true;
        inputEvent.type = DekiInput::InputEventType::AppQuit;
        NotifyCallbacks(inputEvent);
        return;
    }

    switch (event.type)
    {
        case SDL_EVENT_MOUSE_MOTION:
        {
            float ex = event.motion.x, ey = event.motion.y;
            WindowToFramebuffer(event.motion.windowID, ex, ey);
            inputEvent.type = DekiInput::InputEventType::MouseMove;
            inputEvent.x = static_cast<int32_t>(ex);
            inputEvent.y = static_cast<int32_t>(ey);
            NotifyCallbacks(inputEvent);
            break;
        }

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        {
            float ex = event.button.x, ey = event.button.y;
            WindowToFramebuffer(event.button.windowID, ex, ey);
            inputEvent.type = DekiInput::InputEventType::MouseButtonDown;
            inputEvent.x = static_cast<int32_t>(ex);
            inputEvent.y = static_cast<int32_t>(ey);
            inputEvent.pressed = true;
            NotifyCallbacks(inputEvent);
            break;
        }

        case SDL_EVENT_MOUSE_BUTTON_UP:
        {
            float ex = event.button.x, ey = event.button.y;
            WindowToFramebuffer(event.button.windowID, ex, ey);
            inputEvent.type = DekiInput::InputEventType::MouseButtonUp;
            inputEvent.x = static_cast<int32_t>(ex);
            inputEvent.y = static_cast<int32_t>(ey);
            inputEvent.pressed = false;
            NotifyCallbacks(inputEvent);
            break;
        }

        case SDL_EVENT_KEY_DOWN:
        {
            // 0: a key the engine has no code for (F1, Shift). Reported, it
            // would read as "key 0 pressed" to everything that asks.
            uint32_t genericKey = ConvertSDLKeyToGeneric(event.key.key);
            if (genericKey == 0)
            {
                break;
            }
            m_KeyStates[genericKey] = true;

            inputEvent.type = DekiInput::InputEventType::KeyDown;
            inputEvent.key = genericKey;
            inputEvent.pressed = true;
            // A key that can type waits for its text while typing is on.
            if (m_TextInputWindow != 0 && genericKey >= 32 && genericKey < 127)
            {
                m_PendingKey = inputEvent;
                m_HasPendingKey = true;
                m_PendingKeyIsShortcut = (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0;
                break;
            }
            NotifyCallbacks(inputEvent);
        }
        break;

        case SDL_EVENT_TEXT_INPUT: SendTypedText(event.text.text); break;

        case SDL_EVENT_KEY_UP:
        {
            uint32_t genericKey = ConvertSDLKeyToGeneric(event.key.key);
            if (genericKey == 0)
            {
                break;
            }
            m_KeyStates[genericKey] = false;

            inputEvent.type = DekiInput::InputEventType::KeyUp;
            inputEvent.key = genericKey;
            inputEvent.pressed = false;
            NotifyCallbacks(inputEvent);
        }
        break;
    }
}

void SDL3Input::NotifyCallbacks(const DekiInput::InputEvent& event)
{
    for (const auto& callback : m_EventCallbacks)
    {
        callback(event);
    }
}

uint32_t SDL3Input::ConvertSDLKeyToGeneric(SDL_Keycode sdlKey)
{
    namespace Keys = DekiInput::Keys;

    switch (sdlKey)
    {
        case SDLK_RETURN: return Keys::Enter;
        case SDLK_ESCAPE: return Keys::Esc;
        case SDLK_BACKSPACE: return Keys::Backspace;
        case SDLK_TAB: return Keys::Tab;
        case SDLK_DELETE: return Keys::Delete;
        case SDLK_UP: return Keys::Up;
        case SDLK_DOWN: return Keys::Down;
        case SDLK_LEFT: return Keys::Left;
        case SDLK_RIGHT: return Keys::Right;
        default:
            if (sdlKey >= 32 && sdlKey <= 126)
            {
                return sdlKey;
            }
            return 0;
    }
}

void SDL3Input::SyncTextInput()
{
    SDL_Window* focus = DekiInput::DekiInput::WantsTextInput() ? SDL_GetKeyboardFocus() : nullptr;
    const SDL_WindowID wanted = focus ? SDL_GetWindowID(focus) : 0;
    if (wanted == m_TextInputWindow)
    {
        return;
    }
    StopTextInput();
    if (focus && SDL_StartTextInput(focus))
    {
        m_TextInputWindow = wanted;
    }
}

void SDL3Input::StopTextInput()
{
    if (m_TextInputWindow == 0)
    {
        return;
    }
    // The window can have closed since; then there is nothing to stop.
    if (SDL_Window* window = SDL_GetWindowFromID(m_TextInputWindow))
    {
        SDL_StopTextInput(window);
    }
    m_TextInputWindow = 0;
}

void SDL3Input::FlushPendingKey()
{
    if (!m_HasPendingKey)
    {
        return;
    }
    m_HasPendingKey = false;
    // Without Ctrl, Alt or the system key, a key that typed no text is an
    // accent key waiting for its letter (^ then e gives ê): sent alone, a
    // text box would type the ^ as well. It still counts as held.
    if (m_PendingKeyIsShortcut)
    {
        NotifyCallbacks(m_PendingKey);
    }
}

void SDL3Input::SendTypedText(const char* utf8)
{
    namespace Keys = DekiInput::Keys;
    if (!utf8)
    {
        return;
    }
    // One KeyDown per character. The first goes on the key that typed it; the
    // rest (an input method's word, a dead key's two letters) stand alone,
    // with the key a plain character would have, or 0 past ASCII.
    while (const uint32_t character = NextCodePoint(utf8))
    {
        if (character < 32 || character == 127)
        {
            continue;
        }
        DekiInput::InputEvent typed{};
        if (m_HasPendingKey)
        {
            typed = m_PendingKey;
            m_HasPendingKey = false;
        }
        else
        {
            typed.type = DekiInput::InputEventType::KeyDown;
            typed.key = character < 127 ? Keys::ForCharacter(character) : 0;
            typed.pressed = true;
            typed.timestamp = static_cast<uint32_t>(SDL_GetTicks());
        }
        typed.character = character;
        NotifyCallbacks(typed);
    }
}

void SDL3Input::RegisterEventCallback(const DekiInput::InputEventCallback& callback)
{
    m_EventCallbacks.push_back(callback);
}

bool SDL3Input::IsInitialized() const
{
    return initialized;
}

bool SDL3Input::GetPointerPosition(int32_t* x, int32_t* y) const
{
    if (x)
    {
        *x = m_MouseX;
    }
    if (y)
    {
        *y = m_MouseY;
    }
    return true;
}

bool SDL3Input::IsKeyPressed(uint32_t key) const
{
    auto it = m_KeyStates.find(key);
    if (it != m_KeyStates.end())
    {
        return it->second;
    }
    return false;
}

bool SDL3Input::CheckForQuit() const
{
    return m_QuitFlag;
}

}  // namespace DekiSdl3
