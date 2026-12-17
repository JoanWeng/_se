#pragma once

#include <engine/KeyCodes.h>

#include <glm/glm.hpp>

#include <string>

namespace engine {

class Input {
public:
    static bool IsKeyDown(KeyCode key);
    static bool IsMouseButtonDown(MouseButton button);

    // 依名稱取得按鍵(供 Lua Input.IsKeyDown("A"/"Space"/"Left") 使用);
    // 不区分大小寫,不認識的名稱回傳 KeyCode::Unknown。
    static KeyCode KeyFromName(const std::string& name);

    static glm::vec2 MousePosition();
    static float MouseX();
    static float MouseY();
};

} // namespace engine
