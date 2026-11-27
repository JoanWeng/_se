#pragma once

#include <engine/Types.h>

namespace engine {

class GraphicsContext {
public:
    virtual ~GraphicsContext() = default;

    // 建立/綁定 GL context 並載入 GL 函式。
    virtual void Init() = 0;

    // windowHandle 為平台視窗物件(GLFWwindow*),由 Window::NativeContextHandle() 取得。
    static Scope<GraphicsContext> Create(void* windowHandle);
};

} // namespace engine
