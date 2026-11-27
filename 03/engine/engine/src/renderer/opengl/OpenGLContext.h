#pragma once

#include <engine/renderer/GraphicsContext.h>

struct GLFWwindow;

namespace engine {

class OpenGLContext : public GraphicsContext {
public:
    explicit OpenGLContext(GLFWwindow* window) : m_Window(window) {}

    void Init() override;

private:
    GLFWwindow* m_Window = nullptr;
};

} // namespace engine
