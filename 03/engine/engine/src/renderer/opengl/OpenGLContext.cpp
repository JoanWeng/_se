#include <renderer/opengl/OpenGLContext.h>

#include <engine/Log.h>
#include <renderer/opengl/GlLoader.h>

#include <GLFW/glfw3.h>

namespace engine {

void OpenGLContext::Init() {
    glfwMakeContextCurrent(m_Window);

    if (!gl::Load(reinterpret_cast<gl::LoadProc>(glfwGetProcAddress))) {
        ENGINE_CORE_ERROR("Failed to load OpenGL functions");
        return;
    }

    const auto* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const auto* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const auto* glsl = reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION));

    ENGINE_CORE_INFO("OpenGL {} | {} | GLSL {}", version ? version : "?",
                     renderer ? renderer : "?", glsl ? glsl : "?");
}

Scope<GraphicsContext> GraphicsContext::Create(void* windowHandle) {
    return MakeScope<OpenGLContext>(static_cast<GLFWwindow*>(windowHandle));
}

} // namespace engine
