#pragma once

#include <engine/Types.h>

#include <glm/glm.hpp>

#include <string>

namespace engine {

class Shader {
public:
    virtual ~Shader() = default;

    virtual void Bind() const = 0;
    virtual void Unbind() const = 0;

    virtual void SetInt(const std::string& name, int value) = 0;
    virtual void SetIntArray(const std::string& name, int* values, u32 count) = 0;
    virtual void SetFloat(const std::string& name, float value) = 0;
    virtual void SetFloat3(const std::string& name, const glm::vec3& value) = 0;
    virtual void SetFloat4(const std::string& name, const glm::vec4& value) = 0;
    virtual void SetMat4(const std::string& name, const glm::mat4& value) = 0;

    // 以路徑建立:path 可為 "shaders/quad" 或 "shaders/quad.vert",
    // 會自動尋找對應的 .vert / .frag。
    static Ref<Shader> Create(const std::string& path);
    static Ref<Shader> Create(const std::string& name,
                              const std::string& vertexSource,
                              const std::string& fragmentSource);
};

} // namespace engine
