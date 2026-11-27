#pragma once

#include <engine/renderer/IndexBuffer.h>
#include <engine/renderer/VertexBuffer.h>

namespace engine {

class OpenGLVertexBuffer : public VertexBuffer {
public:
    explicit OpenGLVertexBuffer(u32 size);
    OpenGLVertexBuffer(const void* data, u32 size);
    ~OpenGLVertexBuffer() override;

    void Bind() const override;
    void Unbind() const override;
    void SetData(const void* data, u32 size) override;

    const BufferLayout& GetLayout() const override { return m_Layout; }
    void SetLayout(const BufferLayout& layout) override { m_Layout = layout; }

private:
    u32 m_RendererID = 0;
    BufferLayout m_Layout;
};

class OpenGLIndexBuffer : public IndexBuffer {
public:
    OpenGLIndexBuffer(const u32* indices, u32 count);
    ~OpenGLIndexBuffer() override;

    void Bind() const override;
    void Unbind() const override;

    u32 GetCount() const override { return m_Count; }

private:
    u32 m_RendererID = 0;
    u32 m_Count = 0;
};

} // namespace engine
