#pragma once

#include <engine/Types.h>

#include <glm/glm.hpp>

#include <vector>

namespace engine {

struct MeshVertex {
    glm::vec3 Position{0.0f};
    glm::vec3 Normal{0.0f, 1.0f, 0.0f};
    glm::vec2 TexCoord{0.0f};
};

// 3D 網格介面;目前提供程式產生的立方體。
class Mesh {
public:
    virtual ~Mesh() = default;

    virtual void Bind() const = 0;
    virtual u32 GetVertexCount() const = 0;
    virtual u32 GetIndexCount() const = 0;

    static Ref<Mesh> CreateCube(float size = 1.0f);
    static Ref<Mesh> Create(const std::vector<MeshVertex>& vertices,
                            const std::vector<u32>& indices);
};

} // namespace engine
