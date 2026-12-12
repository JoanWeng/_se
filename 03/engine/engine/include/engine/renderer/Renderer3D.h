#pragma once

#include <engine/Types.h>
#include <engine/renderer/Mesh.h>
#include <engine/renderer/PerspectiveCamera.h>
#include <engine/renderer/Texture2D.h>

#include <glm/glm.hpp>

namespace engine {

class Renderer3D {
public:
    struct Statistics {
        u32 DrawCalls = 0;
        u32 MeshCount = 0;
    };

    static void Init();
    static void Shutdown();

    static void BeginScene(const PerspectiveCamera& camera,
                           const glm::vec3& lightDirection = {-0.4f, -1.0f, -0.3f});
    static void DrawMesh(const Ref<Mesh>& mesh, const glm::mat4& transform,
                         const glm::vec4& color = glm::vec4(1.0f),
                         const Ref<Texture2D>& texture = nullptr);
    static void EndScene();

    static Statistics& GetStats();
};

} // namespace engine
