#include <renderer/opengl/OpenGLVertexArray.h>

#include <engine/Assert.h>
#include <renderer/opengl/GlLoader.h>

#include <cstdint>

namespace engine {

namespace {

GLenum ShaderDataTypeToOpenGLBaseType(ShaderDataType type) {
    switch (type) {
        case ShaderDataType::Float:
        case ShaderDataType::Float2:
        case ShaderDataType::Float3:
        case ShaderDataType::Float4:
        case ShaderDataType::Mat3:
        case ShaderDataType::Mat4:
            return GL_FLOAT;
        case ShaderDataType::Int:
        case ShaderDataType::Int2:
        case ShaderDataType::Int3:
        case ShaderDataType::Int4:
            return GL_INT;
        case ShaderDataType::Bool:
            return GL_BOOL;
        case ShaderDataType::None:
            break;
    }
    return GL_FLOAT;
}

} // namespace

OpenGLVertexArray::OpenGLVertexArray() {
    glGenVertexArrays(1, &m_RendererID);
}

OpenGLVertexArray::~OpenGLVertexArray() {
    glDeleteVertexArrays(1, &m_RendererID);
}

void OpenGLVertexArray::Bind() const {
    glBindVertexArray(m_RendererID);
}

void OpenGLVertexArray::Unbind() const {
    glBindVertexArray(0);
}

void OpenGLVertexArray::AddVertexBuffer(const Ref<VertexBuffer>& vertexBuffer) {
    ENGINE_ASSERT(vertexBuffer, "VertexBuffer is null");
    ENGINE_ASSERT(!vertexBuffer->GetLayout().GetElements().empty(), "VertexBuffer has no layout");

    glBindVertexArray(m_RendererID);
    vertexBuffer->Bind();

    const BufferLayout& layout = vertexBuffer->GetLayout();
    u32 index = 0;
    for (const BufferElement& element : layout) {
        glEnableVertexAttribArray(index);
        glVertexAttribPointer(index,
                              static_cast<GLint>(element.GetComponentCount()),
                              ShaderDataTypeToOpenGLBaseType(element.Type),
                              element.Normalized ? GL_TRUE : GL_FALSE,
                              static_cast<GLsizei>(layout.GetStride()),
                              reinterpret_cast<const void*>(static_cast<std::uintptr_t>(element.Offset)));
        ++index;
    }

    m_VertexBuffers.push_back(vertexBuffer);
}

void OpenGLVertexArray::SetIndexBuffer(const Ref<IndexBuffer>& indexBuffer) {
    ENGINE_ASSERT(indexBuffer, "IndexBuffer is null");

    glBindVertexArray(m_RendererID);
    indexBuffer->Bind();

    m_IndexBuffer = indexBuffer;
}

Ref<VertexArray> VertexArray::Create() {
    return MakeRef<OpenGLVertexArray>();
}

} // namespace engine
