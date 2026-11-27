#include <engine/renderer/RenderCommand.h>

#include <engine/Assert.h>
#include <renderer/opengl/GlLoader.h>

namespace engine {

void RenderCommand::Init() {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void RenderCommand::SetClearColor(const glm::vec4& color) {
    glClearColor(color.r, color.g, color.b, color.a);
}

void RenderCommand::Clear() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void RenderCommand::SetViewport(u32 x, u32 y, u32 width, u32 height) {
    glViewport(static_cast<GLint>(x), static_cast<GLint>(y),
               static_cast<GLsizei>(width), static_cast<GLsizei>(height));
}

void RenderCommand::DrawIndexed(const Ref<VertexArray>& vertexArray, u32 indexCount) {
    ENGINE_ASSERT(vertexArray, "VertexArray is null");

    vertexArray->Bind();
    const u32 count = indexCount > 0 ? indexCount : vertexArray->GetIndexBuffer()->GetCount();
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(count), GL_UNSIGNED_INT, nullptr);
}

void RenderCommand::DrawArrays(const Ref<VertexArray>& vertexArray, u32 vertexCount) {
    ENGINE_ASSERT(vertexArray, "VertexArray is null");

    vertexArray->Bind();
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertexCount));
}

} // namespace engine
