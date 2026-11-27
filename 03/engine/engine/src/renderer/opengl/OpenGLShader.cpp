#include <renderer/opengl/OpenGLShader.h>

#include <engine/Assert.h>
#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <renderer/opengl/GlLoader.h>

#include <glm/gtc/type_ptr.hpp>

#include <vector>

namespace engine {

namespace {

std::string ShaderTypeName(GLenum type) {
    return type == GL_VERTEX_SHADER ? "vertex" : "fragment";
}

GLuint CompileShader(GLenum type, const std::string& source) {
    const GLuint shader = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success == GL_FALSE) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<std::size_t>(length > 1 ? length : 1));
        glGetShaderInfoLog(shader, length, nullptr, log.data());
        ENGINE_CORE_ERROR("{} shader compilation failed:\n{}", ShaderTypeName(type), log.data());
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

std::string StripShaderExtension(const std::string& path) {
    for (const char* ext : {".vert", ".frag", ".glsl"}) {
        const std::string suffix(ext);
        if (path.size() > suffix.size() &&
            path.compare(path.size() - suffix.size(), suffix.size(), suffix) == 0) {
            return path.substr(0, path.size() - suffix.size());
        }
    }
    return path;
}

} // namespace

OpenGLShader::OpenGLShader(const std::string& name,
                           const std::string& vertexSource,
                           const std::string& fragmentSource)
    : m_Name(name) {
    const GLuint vertex = CompileShader(GL_VERTEX_SHADER, vertexSource);
    const GLuint fragment = CompileShader(GL_FRAGMENT_SHADER, fragmentSource);
    ENGINE_ASSERT(vertex != 0 && fragment != 0, "Shader compilation failed");

    m_RendererID = glCreateProgram();
    glAttachShader(m_RendererID, vertex);
    glAttachShader(m_RendererID, fragment);
    glLinkProgram(m_RendererID);

    GLint success = 0;
    glGetProgramiv(m_RendererID, GL_LINK_STATUS, &success);
    if (success == GL_FALSE) {
        GLint length = 0;
        glGetProgramiv(m_RendererID, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<std::size_t>(length > 1 ? length : 1));
        glGetProgramInfoLog(m_RendererID, length, nullptr, log.data());
        ENGINE_CORE_ERROR("Shader link failed ({}):\n{}", name, log.data());
    }

    glDeleteShader(vertex);
    glDeleteShader(fragment);

    ENGINE_CORE_TRACE("Shader compiled: {}", m_Name);
}

OpenGLShader::~OpenGLShader() {
    glDeleteProgram(m_RendererID);
}

void OpenGLShader::Bind() const {
    glUseProgram(m_RendererID);
}

void OpenGLShader::Unbind() const {
    glUseProgram(0);
}

int OpenGLShader::GetUniformLocation(const std::string& name) {
    if (const auto it = m_UniformCache.find(name); it != m_UniformCache.end()) {
        return it->second;
    }

    const int location = glGetUniformLocation(m_RendererID, name.c_str());
    if (location == -1) {
        ENGINE_CORE_WARN("Uniform '{}' not found in shader '{}'", name, m_Name);
    }

    m_UniformCache.emplace(name, location);
    return location;
}

void OpenGLShader::SetInt(const std::string& name, int value) {
    glUniform1i(GetUniformLocation(name), value);
}

void OpenGLShader::SetIntArray(const std::string& name, int* values, u32 count) {
    glUniform1iv(GetUniformLocation(name), static_cast<GLsizei>(count), values);
}

void OpenGLShader::SetFloat(const std::string& name, float value) {
    glUniform1f(GetUniformLocation(name), value);
}

void OpenGLShader::SetFloat3(const std::string& name, const glm::vec3& value) {
    glUniform3f(GetUniformLocation(name), value.x, value.y, value.z);
}

void OpenGLShader::SetFloat4(const std::string& name, const glm::vec4& value) {
    glUniform4f(GetUniformLocation(name), value.x, value.y, value.z, value.w);
}

void OpenGLShader::SetMat4(const std::string& name, const glm::mat4& value) {
    glUniformMatrix4fv(GetUniformLocation(name), 1, GL_FALSE, glm::value_ptr(value));
}

Ref<Shader> Shader::Create(const std::string& path) {
    const std::string base = StripShaderExtension(path);
    const std::string vertexSource = FileSystem::ReadTextFile(base + ".vert");
    const std::string fragmentSource = FileSystem::ReadTextFile(base + ".frag");

    if (vertexSource.empty() || fragmentSource.empty()) {
        ENGINE_CORE_ERROR("Shader sources missing for '{}'", path);
    }

    return MakeRef<OpenGLShader>(path, vertexSource, fragmentSource);
}

Ref<Shader> Shader::Create(const std::string& name,
                           const std::string& vertexSource,
                           const std::string& fragmentSource) {
    return MakeRef<OpenGLShader>(name, vertexSource, fragmentSource);
}

} // namespace engine
