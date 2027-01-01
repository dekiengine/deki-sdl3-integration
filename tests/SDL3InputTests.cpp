// SDL3Input turns SDL's events into the engine's: keys mapped to the codes
// in deki-input's Keys.h, the mouse to pointer events, and the window closing
// to a quit. The events go through SDL's own queue (SDL_PushEvent, then
// Update), with only the event subsystem started, so no window is needed.
// Without a window, pointer coordinates are not scaled to the framebuffer.

#include <gtest/gtest.h>

#include "SDL3Input.h"
#include "DekiInput.h"
#include "Keys.h"

#include <SDL3/SDL.h>

#include <vector>

using namespace DekiSdl3;
namespace Keys = DekiInput::Keys;
using DekiInput::InputEvent;
using DekiInput::InputEventType;

namespace
{

class SDL3InputTest : public ::testing::Test
{
protected:
    static void SetUpTestSuite() { ASSERT_TRUE(SDL_Init(SDL_INIT_EVENTS)) << SDL_GetError(); }
    static void TearDownTestSuite() { SDL_Quit(); }

    void SetUp() override
    {
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        ASSERT_TRUE(input.Initialize());
        input.RegisterEventCallback([this](const InputEvent& e) { events.push_back(e); });
    }

    void Key(SDL_EventType type, SDL_Keycode key)
    {
        SDL_Event e{};
        e.type = type;
        e.key.key = key;
        e.key.down = (type == SDL_EVENT_KEY_DOWN);
        SDL_PushEvent(&e);
    }

    // The tests pass string literals, which outlive SDL's queue.
    void Text(const char* utf8)
    {
        SDL_Event e{};
        e.type = SDL_EVENT_TEXT_INPUT;
        e.text.text = utf8;
        SDL_PushEvent(&e);
    }

    void Mouse(SDL_EventType type, float x, float y, uint8_t button = SDL_BUTTON_LEFT)
    {
        SDL_Event e{};
        e.type = type;
        if (type == SDL_EVENT_MOUSE_MOTION)
        {
            e.motion.x = x;
            e.motion.y = y;
        }
        else
        {
            e.button.x = x;
            e.button.y = y;
            e.button.button = button;
            e.button.down = (type == SDL_EVENT_MOUSE_BUTTON_DOWN);
        }
        SDL_PushEvent(&e);
    }

    void Finger(SDL_EventType type, SDL_FingerID id, float x, float y)
    {
        SDL_Event e{};
        e.type = type;
        e.tfinger.touchID = 1;
        e.tfinger.fingerID = id;
        e.tfinger.x = x;
        e.tfinger.y = y;
        SDL_PushEvent(&e);
    }

    SDL3Input input;
    std::vector<InputEvent> events;
};

}  // namespace

TEST_F(SDL3InputTest, SpecialKeysMapToTheEnginesCodes)
{
    const std::pair<SDL_Keycode, uint32_t> map[] = {
        { SDLK_RETURN, Keys::Enter }, { SDLK_ESCAPE, Keys::Esc },    { SDLK_BACKSPACE, Keys::Backspace },
        { SDLK_TAB, Keys::Tab },      { SDLK_DELETE, Keys::Delete }, { SDLK_UP, Keys::Up },
        { SDLK_DOWN, Keys::Down },    { SDLK_LEFT, Keys::Left },     { SDLK_RIGHT, Keys::Right },
    };
    for (const auto& [sdl, deki] : map)
    {
        events.clear();
        Key(SDL_EVENT_KEY_DOWN, sdl);
        input.Update();
        ASSERT_EQ(events.size(), 1u) << sdl;
        EXPECT_EQ(events[0].type, InputEventType::KeyDown);
        EXPECT_EQ(events[0].key, deki) << sdl;
    }
}

TEST_F(SDL3InputTest, PrintableKeysKeepTheirCharacter)
{
    Key(SDL_EVENT_KEY_DOWN, SDLK_A);
    Key(SDL_EVENT_KEY_DOWN, SDLK_5);
    Key(SDL_EVENT_KEY_DOWN, SDLK_SPACE);
    input.Update();
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].key, uint32_t('a'));
    EXPECT_EQ(events[1].key, Keys::Num5);
    EXPECT_EQ(events[2].key, Keys::Space);
}

TEST_F(SDL3InputTest, KeyStateFollowsDownAndUp)
{
    Key(SDL_EVENT_KEY_DOWN, SDLK_LEFT);
    input.Update();
    EXPECT_TRUE(input.IsKeyPressed(Keys::Left));
    Key(SDL_EVENT_KEY_UP, SDLK_LEFT);
    input.Update();
    EXPECT_FALSE(input.IsKeyPressed(Keys::Left));
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[1].type, InputEventType::KeyUp);
    EXPECT_FALSE(events[1].pressed);
}

TEST_F(SDL3InputTest, KeysWithoutACodeAreNotReported)
{
    // F1 has no engine code. Reported as 0, it read as "key 0 pressed".
    Key(SDL_EVENT_KEY_DOWN, SDLK_F1);
    input.Update();
    EXPECT_TRUE(events.empty());
    EXPECT_FALSE(input.IsKeyPressed(0));
}

TEST_F(SDL3InputTest, OnlyTheLeftButtonClicks)
{
    Mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 11.0f, 21.0f, SDL_BUTTON_RIGHT);
    Mouse(SDL_EVENT_MOUSE_BUTTON_UP, 12.0f, 22.0f, SDL_BUTTON_RIGHT);
    Mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 13.0f, 23.0f, SDL_BUTTON_MIDDLE);
    Mouse(SDL_EVENT_MOUSE_BUTTON_UP, 14.0f, 24.0f, SDL_BUTTON_MIDDLE);
    // A side button has no event.
    Mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 15.0f, 25.0f, SDL_BUTTON_X1);
    input.Update();
    ASSERT_EQ(events.size(), 4u);
    EXPECT_EQ(events[0].type, InputEventType::MouseRightButtonDown);
    EXPECT_EQ(events[0].x, 11);
    EXPECT_EQ(events[0].y, 21);
    EXPECT_TRUE(events[0].pressed);
    EXPECT_EQ(events[1].type, InputEventType::MouseRightButtonUp);
    EXPECT_FALSE(events[1].pressed);
    EXPECT_EQ(events[2].type, InputEventType::MouseMiddleButtonDown);
    EXPECT_EQ(events[3].type, InputEventType::MouseMiddleButtonUp);
}

TEST_F(SDL3InputTest, TheWheelSaysHowFarItTurned)
{
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.y = -1.5f;
    e.wheel.mouse_x = 30.0f;
    e.wheel.mouse_y = 40.0f;
    SDL_PushEvent(&e);
    // Sideways.
    e.wheel.y = 0.0f;
    e.wheel.x = 1.0f;
    SDL_PushEvent(&e);
    input.Update();
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, InputEventType::MouseWheel);
    EXPECT_FLOAT_EQ(events[0].wheel, -1.5f);
    EXPECT_EQ(events[0].x, 30);
    EXPECT_EQ(events[0].y, 40);
}

TEST_F(SDL3InputTest, TheMouseBecomesPointerEvents)
{
    Mouse(SDL_EVENT_MOUSE_MOTION, 10.0f, 20.0f);
    Mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 11.0f, 21.0f);
    Mouse(SDL_EVENT_MOUSE_BUTTON_UP, 12.0f, 22.0f);
    input.Update();
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].type, InputEventType::MouseMove);
    EXPECT_EQ(events[0].x, 10);
    EXPECT_EQ(events[0].y, 20);
    EXPECT_EQ(events[1].type, InputEventType::MouseButtonDown);
    EXPECT_TRUE(events[1].pressed);
    EXPECT_EQ(events[2].type, InputEventType::MouseButtonUp);
    EXPECT_FALSE(events[2].pressed);
    EXPECT_EQ(events[2].x, 12);
}

TEST_F(SDL3InputTest, ClosingTheWindowIsAQuit)
{
    EXPECT_FALSE(input.CheckForQuit());
    SDL_Event e{};
    e.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&e);
    input.Update();
    EXPECT_TRUE(input.CheckForQuit());
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, InputEventType::AppQuit);
}

TEST_F(SDL3InputTest, TypedTextBecomesCharacters)
{
    // Text from SDL with no key before it (an input method, or typing that
    // comes alone): one KeyDown a character, with the key a plain character
    // has, or 0 past ASCII.
    Text("A");
    Text("\xE6\x97\xA5\xC3\xB1");
    input.Update();
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].type, InputEventType::KeyDown);
    EXPECT_EQ(events[0].character, uint32_t('A'));
    EXPECT_EQ(events[0].key, uint32_t('a'));
    EXPECT_EQ(events[1].character, 0x65E5u);
    EXPECT_EQ(events[1].key, 0u);
    EXPECT_EQ(events[2].character, 0xF1u);
    EXPECT_FALSE(input.IsKeyPressed(0)) << "typed text holds no key down";
}

TEST_F(SDL3InputTest, BrokenTextIsSkipped)
{
    // A lone continuation byte and a cut-off sequence give nothing; the
    // letters round them still arrive.
    Text("a\x80"
         "b\xE6\x97");
    input.Update();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].character, uint32_t('a'));
    EXPECT_EQ(events[1].character, uint32_t('b'));
}

TEST_F(SDL3InputTest, WithoutAWindowKeysAreNotHeld)
{
    // Asking for typed text turns typing on only for a window with the
    // keyboard; with none, a key goes straight away, as before.
    DekiInput::DekiInput::WantTextInput(true);
    Key(SDL_EVENT_KEY_DOWN, SDLK_A);
    input.Update();
    DekiInput::DekiInput::WantTextInput(false);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].key, uint32_t('a'));
    EXPECT_EQ(events[0].character, 0u);
}

TEST_F(SDL3InputTest, ThePasteShortcutIsAKeyWhileNothingWantsText)
{
    // A game may use Ctrl+V itself; the clipboard is left alone.
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = SDLK_V;
    e.key.mod = SDL_KMOD_LCTRL;
    e.key.down = true;
    SDL_PushEvent(&e);
    input.Update();
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].key, Keys::V);
    EXPECT_EQ(events[0].character, 0u);
}

TEST_F(SDL3InputTest, ThePasteShortcutSendsTheClipboardToATextBox)
{
    // SDL's dummy video driver keeps a clipboard of its own: the one of the
    // person running the tests is neither read nor changed.
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO)) << SDL_GetError();
    ASSERT_STREQ(SDL_GetCurrentVideoDriver(), "dummy");
    ASSERT_TRUE(SDL_SetClipboardText("P\xC3\xB1 1\r\n"));
    input.Update();
    events.clear();

    const auto press = [&](SDL_Keymod mod)
    {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.key = SDLK_V;
        e.key.mod = mod;
        e.key.down = true;
        SDL_PushEvent(&e);
        input.Update();
    };
    DekiInput::DekiInput::WantTextInput(true);
    press(SDL_KMOD_LCTRL);
    const std::vector<InputEvent> pasted = events;
    events.clear();
    // Ctrl and Alt together are AltGr, which types: no paste.
    press(SDL_KMOD_LCTRL | SDL_KMOD_RALT);
    DekiInput::DekiInput::WantTextInput(false);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);

    ASSERT_EQ(pasted.size(), 5u);
    const uint32_t characters[] = { 'P', 0xF1, ' ', '1', '\n' };
    for (size_t i = 0; i < pasted.size(); ++i)
    {
        EXPECT_EQ(pasted[i].type, InputEventType::KeyDown);
        EXPECT_EQ(pasted[i].key, 0u);
        EXPECT_EQ(pasted[i].character, characters[i]);
    }
    EXPECT_LE(events.size(), 1u);
}

TEST_F(SDL3InputTest, NothingIsReadWhenNotInitialized)
{
    input.Shutdown();
    Key(SDL_EVENT_KEY_DOWN, SDLK_A);
    input.Update();
    EXPECT_TRUE(events.empty());
    EXPECT_FALSE(input.IsInitialized());
}

// Without a render system a finger's place stays as SDL has it, a share of the
// window; larger numbers here stand for pixels.
TEST_F(SDL3InputTest, TwoFingersPinch)
{
    Finger(SDL_EVENT_FINGER_DOWN, 1, 100.0f, 100.0f);
    Finger(SDL_EVENT_FINGER_MOTION, 1, 110.0f, 100.0f);
    input.Update();
    EXPECT_TRUE(events.empty()) << "one finger is SDL's own Mouse events";

    Finger(SDL_EVENT_FINGER_DOWN, 2, 210.0f, 100.0f);
    Finger(SDL_EVENT_FINGER_MOTION, 2, 310.0f, 100.0f);
    Finger(SDL_EVENT_FINGER_MOTION, 1, 210.0f, 100.0f);
    Finger(SDL_EVENT_FINGER_UP, 1, 210.0f, 100.0f);
    Finger(SDL_EVENT_FINGER_MOTION, 2, 400.0f, 100.0f);
    Finger(SDL_EVENT_FINGER_UP, 2, 400.0f, 100.0f);
    input.Update();
    ASSERT_EQ(events.size(), 4u);
    for (const InputEvent& e : events)
    {
        EXPECT_EQ(e.type, InputEventType::Pinch);
        EXPECT_TRUE(e.touch);
    }
    EXPECT_FLOAT_EQ(events[0].pinch, 1.0f);
    EXPECT_EQ(events[0].x, 160);
    EXPECT_FLOAT_EQ(events[1].pinch, 2.0f);
    EXPECT_EQ(events[1].x, 210);
    EXPECT_FLOAT_EQ(events[2].pinch, 0.5f);
    EXPECT_TRUE(events[2].pressed);
    EXPECT_FALSE(events[3].pressed) << "a finger was lifted";
}

TEST_F(SDL3InputTest, AThirdFingerTakesALiftedOnesPlaceWithoutAJump)
{
    Finger(SDL_EVENT_FINGER_DOWN, 1, 0.0f, 0.0f);
    Finger(SDL_EVENT_FINGER_DOWN, 2, 100.0f, 0.0f);
    Finger(SDL_EVENT_FINGER_DOWN, 3, 400.0f, 0.0f);
    Finger(SDL_EVENT_FINGER_CANCELED, 1, 0.0f, 0.0f);
    input.Update();
    ASSERT_EQ(events.size(), 3u);
    EXPECT_FALSE(events[1].pressed);
    EXPECT_TRUE(events[2].pressed);
    EXPECT_FLOAT_EQ(events[2].pinch, 1.0f);
    EXPECT_EQ(events[2].x, 250);
}

TEST_F(SDL3InputTest, AFingersMouseEventsSaySo)
{
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.which = SDL_TOUCH_MOUSEID;
    SDL_PushEvent(&e);
    Mouse(SDL_EVENT_MOUSE_MOTION, 1.0f, 1.0f);
    input.Update();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_TRUE(events[0].touch);
    EXPECT_FALSE(events[1].touch);
}
