#include "input.hpp"

#include <algorithm>
#include <cmath>

#include "canvas.hpp"

Input g_in;

namespace {

constexpr int kPad = 0;

bool padPressed(int button) { return IsGamepadAvailable(kPad) && IsGamepadButtonPressed(kPad, button); }

bool keyHit(int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); }

} // namespace

void Input::update(const Canvas& canvas, float dt) {
    up = down = left = right = confirm = back = shuffle = autoToggle = stickers = pause = fullscreen = tab = false;
    reloadArt = false;
    buyKey = -1;
    wheel = 0;

    if (injected.active) {
        // Scripted input only: the real devices are ignored so tests repeat exactly.
        if (injected.hasMouse) mouse = injected.mouse;
        mousePressed = injected.press;
        mouseReleased = injected.release;
        if (injected.press) scriptMouseDown_ = true;
        if (injected.release) scriptMouseDown_ = false;
        mouseDown = scriptMouseDown_;
        mouseInside = mouse.x >= 0 && mouse.y >= 0 && mouse.x < canvas.w && mouse.y < canvas.h;
        mouseMoved = mouse.x != lastMouse_.x || mouse.y != lastMouse_.y;
        lastMouse_ = mouse;
        for (int k : injected.keys) {
            switch (k) {
            case KEY_UP: up = true; break;
            case KEY_DOWN: down = true; break;
            case KEY_LEFT: left = true; break;
            case KEY_RIGHT: right = true; break;
            case KEY_ENTER: confirm = true; break;
            case KEY_ESCAPE: back = pause = true; break;
            case KEY_BACKSPACE: back = true; break;
            case KEY_SPACE: shuffle = true; break;
            case KEY_A: autoToggle = true; break;
            case KEY_S: stickers = true; break;
            case KEY_F11: fullscreen = true; break;
            case KEY_F5: reloadArt = true; break;
            case KEY_TAB: tab = true; break;
            default:
                if (k >= KEY_ONE && k <= KEY_NINE) buyKey = k - KEY_ONE;
                if (k == KEY_ZERO) buyKey = 9;
                break;
            }
        }
        injected.press = injected.release = false;
        injected.keys.clear();
        return;
    }

    // Mouse
    const Vector2 m = canvas.toCanvas(GetMousePosition());
    mouseMoved = std::fabs(m.x - lastMouse_.x) > 0.01f || std::fabs(m.y - lastMouse_.y) > 0.01f;
    lastMouse_ = m;
    mouse = m;
    mouseInside = IsCursorOnScreen() && m.x >= 0 && m.y >= 0 && m.x < canvas.w && m.y < canvas.h;
    mouseDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    mousePressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    mouseReleased = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
    wheel = GetMouseWheelMove();

    // Keyboard
    const bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
    up = keyHit(KEY_UP);
    down = keyHit(KEY_DOWN);
    left = keyHit(KEY_LEFT);
    right = keyHit(KEY_RIGHT);
    tab = keyHit(KEY_TAB);
    confirm = (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && !alt;
    back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE);
    pause = IsKeyPressed(KEY_ESCAPE);
    shuffle = IsKeyPressed(KEY_SPACE);
    autoToggle = IsKeyPressed(KEY_A);
    stickers = IsKeyPressed(KEY_S);
    fullscreen = IsKeyPressed(KEY_F11) || (alt && IsKeyPressed(KEY_ENTER));
    reloadArt = IsKeyPressed(KEY_F5);
    for (int k = KEY_ONE; k <= KEY_NINE; ++k)
        if (IsKeyPressed(k)) buyKey = k - KEY_ONE;
    if (IsKeyPressed(KEY_ZERO)) buyKey = 9;

    // Gamepad: d-pad and left stick navigate (with key-repeat), face buttons act.
    if (IsGamepadAvailable(kPad)) {
        confirm |= padPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        back |= padPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
        shuffle |= padPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
        autoToggle |= padPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP);
        stickers |= padPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1);
        pause |= padPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT);
        const float ax = GetGamepadAxisMovement(kPad, GAMEPAD_AXIS_LEFT_X);
        const float ay = GetGamepadAxisMovement(kPad, GAMEPAD_AXIS_LEFT_Y);
        int dir = -1;
        if (IsGamepadButtonDown(kPad, GAMEPAD_BUTTON_LEFT_FACE_UP) || ay < -0.55f) dir = 0;
        else if (IsGamepadButtonDown(kPad, GAMEPAD_BUTTON_LEFT_FACE_DOWN) || ay > 0.55f) dir = 1;
        else if (IsGamepadButtonDown(kPad, GAMEPAD_BUTTON_LEFT_FACE_LEFT) || ax < -0.55f) dir = 2;
        else if (IsGamepadButtonDown(kPad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || ax > 0.55f) dir = 3;
        bool fire = false;
        if (dir < 0) {
            navDir_ = -1;
        } else if (dir != navDir_) {
            navDir_ = dir;
            navHold_ = 0;
            navRepeat_ = 0;
            fire = true;
        } else {
            navHold_ += dt;
            if (navHold_ > 0.38f) {
                navRepeat_ -= dt;
                if (navRepeat_ <= 0) {
                    fire = true;
                    navRepeat_ = 0.09f;
                }
            }
        }
        if (fire) {
            up |= dir == 0;
            down |= dir == 1;
            left |= dir == 2;
            right |= dir == 3;
        }
    }
}
