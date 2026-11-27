#pragma once

#include <engine/Types.h>
#include <engine/renderer/OrthographicCamera.h>
#include <engine/renderer/Texture2D.h>

#include <glm/glm.hpp>

namespace engine {

class Renderer2D {
public:
    struct Statistics {
        u32 DrawCalls = 0;
        u32 QuadCount = 0;

        u32 GetTotalVertexCount() const { return QuadCount * 4; }
        u32 GetTotalIndexCount() const { return QuadCount * 6; }
    };

    static void Init();
    static void Shutdown();

    static void BeginScene(const OrthographicCamera& camera);
    static void EndScene();
    static void Flush();

    // 純色四邊形,position 為中心點。
    static void DrawQuad(const glm::vec2& position, const glm::vec2& size, const glm::vec4& color);
    static void DrawQuad(const glm::vec3& position, const glm::vec2& size, const glm::vec4& color);

    // 貼圖四邊形;tilingFactor 控制重複次數。
    static void DrawQuad(const glm::vec2& position, const glm::vec2& size,
                         const Ref<Texture2D>& texture, float tilingFactor = 1.0f,
                         const glm::vec4& tintColor = glm::vec4(1.0f));
    static void DrawQuad(const glm::vec3& position, const glm::vec2& size,
                         const Ref<Texture2D>& texture, float tilingFactor = 1.0f,
                         const glm::vec4& tintColor = glm::vec4(1.0f));

    // 旋轉版(rotation 單位為弧度)。
    static void DrawRotatedQuad(const glm::vec2& position, const glm::vec2& size, float rotation,
                                const glm::vec4& color);
    static void DrawRotatedQuad(const glm::vec3& position, const glm::vec2& size, float rotation,
                                const glm::vec4& color);
    static void DrawRotatedQuad(const glm::vec2& position, const glm::vec2& size, float rotation,
                                const Ref<Texture2D>& texture, float tilingFactor = 1.0f,
                                const glm::vec4& tintColor = glm::vec4(1.0f));

    static Statistics& GetStats();
    static void ResetStats();

private:
    static void DrawQuadInternal(const glm::mat4& transform, const glm::vec4& color,
                                 const Ref<Texture2D>& texture, float tilingFactor);
    static void StartBatch();
    static void FlushAndReset();
};

} // namespace engine
