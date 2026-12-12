#pragma once

#include <engine/renderer/IndexBuffer.h>
#include <engine/renderer/Mesh.h>
#include <engine/renderer/VertexArray.h>
#include <engine/renderer/VertexBuffer.h>

namespace engine {

class OpenGLMesh : public Mesh {
public:
    OpenGLMesh(const void* vertices, u32 vertexCount, const u32* indices,
               u32 indexCount);
    ~OpenGLMesh() override = default;

    void Bind() const override;
    u32 GetVertexCount() const override { return m_VertexCount; }
    u32 GetIndexCount() const override { return m_IndexCount; }

private:
    Ref<VertexArray> m_VertexArray;
    Ref<VertexBuffer> m_VertexBuffer;
    Ref<IndexBuffer> m_IndexBuffer;
    u32 m_VertexCount = 0;
    u32 m_IndexCount = 0;
};

} // namespace engine
