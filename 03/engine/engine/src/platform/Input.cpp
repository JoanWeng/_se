#include <engine/Input.h>

#include <platform/GlfwInput.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <utility>

namespace engine {

namespace {

GLFWwindow* s_Window = nullptr;

} // namespace

namespace detail {

void SetInputWindow(void* nativeWindow) {
    s_Window = static_cast<GLFWwindow*>(nativeWindow);
}

} // namespace detail

static_assert(static_cast<int>(KeyCode::Space) == GLFW_KEY_SPACE);
static_assert(static_cast<int>(KeyCode::A) == GLFW_KEY_A);
static_assert(static_cast<int>(KeyCode::Escape) == GLFW_KEY_ESCAPE);
static_assert(static_cast<int>(KeyCode::F1) == GLFW_KEY_F1);
static_assert(static_cast<int>(KeyCode::LeftShift) == GLFW_KEY_LEFT_SHIFT);
static_assert(static_cast<int>(KeyCode::Menu) == GLFW_KEY_MENU);
static_assert(static_cast<int>(MouseButton::Left) == GLFW_MOUSE_BUTTON_LEFT);
static_assert(static_cast<int>(MouseButton::Right) == GLFW_MOUSE_BUTTON_RIGHT);
static_assert(static_cast<int>(MouseButton::Middle) == GLFW_MOUSE_BUTTON_MIDDLE);

bool Input::IsKeyDown(KeyCode key) {
    if (!s_Window) {
        return false;
    }

    const int state = glfwGetKey(s_Window, static_cast<int>(key));
    return state == GLFW_PRESS || state == GLFW_REPEAT;
}

bool Input::IsMouseButtonDown(MouseButton button) {
    if (!s_Window) {
        return false;
    }

    return glfwGetMouseButton(s_Window, static_cast<int>(button)) == GLFW_PRESS;
}

KeyCode Input::KeyFromName(const std::string& name) {
    std::string key = name;
    std::transform(key.begin(), key.end(), key.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    if (key.size() == 1) {
        const char c = key[0];
        if (c >= 'a' && c <= 'z') {
            return static_cast<KeyCode>(static_cast<int>(KeyCode::A) + (c - 'a'));
        }
        if (c >= '0' && c <= '9') {
            return static_cast<KeyCode>(static_cast<int>(KeyCode::D0) + (c - '0'));
        }
        if (c == ' ') {
            return KeyCode::Space;
        }
    }

    static const std::pair<const char*, KeyCode> kNames[] = {
        {"space", KeyCode::Space},
        {"enter", KeyCode::Enter},
        {"return", KeyCode::Enter},
        {"escape", KeyCode::Escape},
        {"esc", KeyCode::Escape},
        {"tab", KeyCode::Tab},
        {"backspace", KeyCode::Backspace},
        {"delete", KeyCode::Delete},
        {"insert", KeyCode::Insert},
        {"left", KeyCode::Left},
        {"right", KeyCode::Right},
        {"up", KeyCode::Up},
        {"down", KeyCode::Down},
        {"home", KeyCode::Home},
        {"end", KeyCode::End},
        {"pageup", KeyCode::PageUp},
        {"pagedown", KeyCode::PageDown},
        {"shift", KeyCode::LeftShift},
        {"leftshift", KeyCode::LeftShift},
        {"rightshift", KeyCode::RightShift},
        {"ctrl", KeyCode::LeftControl},
        {"control", KeyCode::LeftControl},
        {"leftcontrol", KeyCode::LeftControl},
        {"rightcontrol", KeyCode::RightControl},
        {"alt", KeyCode::LeftAlt},
        {"leftalt", KeyCode::LeftAlt},
        {"rightalt", KeyCode::RightAlt},
        {"comma", KeyCode::Comma},
        {"period", KeyCode::Period},
        {"slash", KeyCode::Slash},
        {"minus", KeyCode::Minus},
        {"equal", KeyCode::Equal},
        {"semicolon", KeyCode::Semicolon},
        {"apostrophe", KeyCode::Apostrophe},
        {"backslash", KeyCode::Backslash},
        {"leftbracket", KeyCode::LeftBracket},
        {"rightbracket", KeyCode::RightBracket},
        {"grave", KeyCode::GraveAccent},
        {"f1", KeyCode::F1}, {"f2", KeyCode::F2}, {"f3", KeyCode::F3},
        {"f4", KeyCode::F4}, {"f5", KeyCode::F5}, {"f6", KeyCode::F6},
        {"f7", KeyCode::F7}, {"f8", KeyCode::F8}, {"f9", KeyCode::F9},
        {"f10", KeyCode::F10}, {"f11", KeyCode::F11}, {"f12", KeyCode::F12},
    };
    for (const auto& [entryName, code] : kNames) {
        if (key == entryName) {
            return code;
        }
    }
    return KeyCode::Unknown;
}

glm::vec2 Input::MousePosition() {
    if (!s_Window) {
        return glm::vec2(0.0f);
    }

    double x = 0.0;
    double y = 0.0;
    glfwGetCursorPos(s_Window, &x, &y);
    return glm::vec2(static_cast<float>(x), static_cast<float>(y));
}

float Input::MouseX() {
    return MousePosition().x;
}

float Input::MouseY() {
    return MousePosition().y;
}

} // namespace engine
