#pragma once

#include <engine/Types.h>
#include <engine/renderer/VertexArray.h>

#include <glm/glm.hpp>

namespace engine {

class RenderCommand {
public:
    // 設定全域渲染狀態(混色、深度),需在 GL context 建立後呼叫一次。
    static void Init();

    static void SetClearColor(const glm::vec4& color);
    static void Clear();
    static void SetViewport(u32 x, u32 y, u32 width, u32 height);

    static void DrawIndexed(const Ref<VertexArray>& vertexArray, u32 indexCount = 0);
    static void DrawArrays(const Ref<VertexArray>& vertexArray, u32 vertexCount);
};

} // namespace engine
