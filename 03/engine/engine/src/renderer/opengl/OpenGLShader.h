#pragma once

#include <engine/renderer/Shader.h>

#include <string>
#include <unordered_map>

namespace engine {

class OpenGLShader : public Shader {
public:
    OpenGLShader(const std::string& name,
                 const std::string& vertexSource,
                 const std::string& fragmentSource);
    ~OpenGLShader() override;

    void Bind() const override;
    void Unbind() const override;

    void SetInt(const std::string& name, int value) override;
    void SetIntArray(const std::string& name, int* values, u32 count) override;
    void SetFloat(const std::string& name, float value) override;
    void SetFloat3(const std::string& name, const glm::vec3& value) override;
    void SetFloat4(const std::string& name, const glm::vec4& value) override;
    void SetMat4(const std::string& name, const glm::mat4& value) override;

private:
    int GetUniformLocation(const std::string& name);

    u32 m_RendererID = 0;
    std::string m_Name;
    std::unordered_map<std::string, int> m_UniformCache;
};

} // namespace engine
