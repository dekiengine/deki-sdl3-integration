#include "SDL3Input.h"
#include "DekiInput.h"  // from deki-input
#include "Keys.h"       // from deki-input
#include "TypedText.h"  // from deki-input

#include <deki/Engine.h>
#include <deki/providers/IRenderSystem.h>

#include <algorithm>
#include <cmath>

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

// A finger's place, which SDL has as a share of its window.
void FingerToFramebuffer(float& x, float& y)
{
    if (const Deki::IRenderSystem* rs = Deki::Engine::GetInstance().GetRenderSystem())
    {
        x *= static_cast<float>(rs->GetScreenWidth());
        y *= static_cast<float>(rs->GetScreenHeight());
    }
}

// deki-input before 0.72.1 knows no fingers: its events then stay as they were,
// and there are none for a pinch. Templates, so that what is missing there is
// left out.
template <typename Event>
void SetTouch(Event& event, bool isTouch)
{
    if constexpr (requires { event.touch; })
    {
        event.touch = isTouch;
    }
}

template <typename Event>
bool MakePinch(Event& event, float times)
{
    using Type = decltype(event.type);
    if constexpr (requires {
                      Type::Pinch;
                      event.pinch;
                  })
    {
        event.type = Type::Pinch;
        event.pinch = times;
        return true;
    }
    return false;
}

// The event of a mouse button. False for one the engine has no event for.
bool ButtonEvent(uint8_t button, bool down, DekiInput::InputEventType& type)
{
    using DekiInput::InputEventType;
    switch (button)
    {
        case SDL_BUTTON_LEFT:
            type = down ? InputEventType::MouseButtonDown : InputEventType::MouseButtonUp;
            return true;
        case SDL_BUTTON_RIGHT:
            type = down ? InputEventType::MouseRightButtonDown : InputEventType::MouseRightButtonUp;
            return true;
        case SDL_BUTTON_MIDDLE:
            type = down ? InputEventType::MouseMiddleButtonDown : InputEventType::MouseMiddleButtonUp;
            return true;
        default: return false;
    }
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
    m_Fingers.clear();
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
            SetTouch(inputEvent, event.motion.which == SDL_TOUCH_MOUSEID);
            NotifyCallbacks(inputEvent);
            break;
        }

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        {
            const bool down = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            if (!ButtonEvent(event.button.button, down, inputEvent.type))
            {
                break;
            }
            float ex = event.button.x, ey = event.button.y;
            WindowToFramebuffer(event.button.windowID, ex, ey);
            inputEvent.x = static_cast<int32_t>(ex);
            inputEvent.y = static_cast<int32_t>(ey);
            inputEvent.pressed = down;
            SetTouch(inputEvent, event.button.which == SDL_TOUCH_MOUSEID);
            NotifyCallbacks(inputEvent);
            break;
        }

        case SDL_EVENT_MOUSE_WHEEL:
        {
            // Sideways only, on a wheel that tilts or a touchpad.
            if (event.wheel.y == 0.0f)
            {
                break;
            }
            float ex = event.wheel.mouse_x, ey = event.wheel.mouse_y;
            WindowToFramebuffer(event.wheel.windowID, ex, ey);
            inputEvent.type = DekiInput::InputEventType::MouseWheel;
            inputEvent.x = static_cast<int32_t>(ex);
            inputEvent.y = static_cast<int32_t>(ey);
            // As the system has it, "natural" scrolling included.
            inputEvent.wheel = event.wheel.y;
            NotifyCallbacks(inputEvent);
            break;
        }

        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED: OnFinger(event.tfinger); break;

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
            // While a text box wants text, the paste shortcut is the clipboard's
            // text, not a V. With Alt as well it is AltGr, which types.
            const bool shortcut = (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
            if (shortcut && (event.key.mod & SDL_KMOD_ALT) == 0 && genericKey == DekiInput::Keys::V &&
                DekiInput::DekiInput::WantsTextInput())
            {
                SendClipboard();
                break;
            }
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

void SDL3Input::OnFinger(const SDL_TouchFingerEvent& event)
{
    Finger finger{ event.touchID, event.fingerID, event.x, event.y };
    FingerToFramebuffer(finger.x, finger.y);
    const auto known = std::ranges::find_if(m_Fingers, [&finger](const Finger& other)
                                            { return other.device == finger.device && other.id == finger.id; });
    const bool isPinching = m_Fingers.size() >= 2;
    const bool isOfPinch = known - m_Fingers.begin() < 2;
    const auto apart = [this] { return std::hypot(m_Fingers[1].x - m_Fingers[0].x, m_Fingers[1].y - m_Fingers[0].y); };

    if (event.type == SDL_EVENT_FINGER_UP || event.type == SDL_EVENT_FINGER_CANCELED)
    {
        if (known == m_Fingers.end())
        {
            return;
        }
        if (isPinching && isOfPinch)
        {
            SendPinch(false, 1.0f);
        }
        m_Fingers.erase(known);
        // A third one takes its place.
        if (isPinching && isOfPinch && m_Fingers.size() >= 2)
        {
            m_FingersApart = apart();
            SendPinch(true, 1.0f);
        }
        return;
    }
    if (known == m_Fingers.end())
    {
        m_Fingers.push_back(finger);
        if (m_Fingers.size() == 2)
        {
            m_FingersApart = apart();
            SendPinch(true, 1.0f);
        }
        return;
    }
    *known = finger;
    if (isPinching && isOfPinch)
    {
        // Two fingers never are at one place; without this a driver that says
        // so would make the next step endless.
        const float now = std::max(apart(), 1.0f);
        const float times = now / std::max(m_FingersApart, 1.0f);
        m_FingersApart = now;
        SendPinch(true, times);
    }
}

void SDL3Input::SendPinch(bool isDown, float times)
{
    DekiInput::InputEvent event{};
    if (!MakePinch(event, times))
    {
        return;
    }
    event.timestamp = static_cast<uint32_t>(SDL_GetTicks());
    event.x = static_cast<int32_t>((m_Fingers[0].x + m_Fingers[1].x) * 0.5f);
    event.y = static_cast<int32_t>((m_Fingers[0].y + m_Fingers[1].y) * 0.5f);
    event.pressed = isDown;
    SetTouch(event, true);
    NotifyCallbacks(event);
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
    if (!utf8)
    {
        return;
    }
    // One KeyDown per character. The first goes on the key that typed it; the
    // rest (an input method's word, a dead key's two letters) stand alone.
    DekiInput::TypedText::SendTyped(utf8, static_cast<uint32_t>(SDL_GetTicks()),
                                    [this](DekiInput::InputEvent& typed)
                                    {
                                        if (m_HasPendingKey)
                                        {
                                            const uint32_t character = typed.character;
                                            typed = m_PendingKey;
                                            typed.character = character;
                                            m_HasPendingKey = false;
                                        }
                                        NotifyCallbacks(typed);
                                    });
}

void SDL3Input::SendClipboard()
{
    char* text = SDL_GetClipboardText();
    if (!text)
    {
        return;
    }
    DekiInput::TypedText::SendPasted(text, static_cast<uint32_t>(SDL_GetTicks()),
                                     [this](const DekiInput::InputEvent& pasted) { NotifyCallbacks(pasted); });
    SDL_free(text);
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
