#include <engine/renderer/Renderer3D.h>

#include <engine/Log.h>
#include <engine/renderer/RenderCommand.h>
#include <engine/renderer/Shader.h>
#include <engine/resource/ResourceManager.h>
#include <renderer/opengl/GlLoader.h>

namespace engine {

namespace {

struct Renderer3DData {
    Handle<Shader> BasicShader;
    Ref<Texture2D> WhiteTexture;
    glm::mat4 ViewProjection{1.0f};
    glm::vec3 LightDirection{-0.4f, -1.0f, -0.3f};
    Renderer3D::Statistics Stats;
};

Renderer3DData s_Data;

} // namespace

void Renderer3D::Init() {
    s_Data.BasicShader = ResourceManager::LoadShader("shaders/basic3d");

    const u32 whitePixel = 0xffffffff;
    s_Data.WhiteTexture = Texture2D::Create(1, 1, &whitePixel);

    ENGINE_CORE_INFO("Renderer3D initialized");
}

void Renderer3D::Shutdown() {
    ResourceManager::ReleaseShader(s_Data.BasicShader);
    s_Data.BasicShader = {};
    s_Data.WhiteTexture.reset();
    s_Data.Stats = {};
}

void Renderer3D::BeginScene(const PerspectiveCamera& camera,
                            const glm::vec3& lightDirection) {
    s_Data.ViewProjection = camera.GetViewProjectionMatrix();
    s_Data.LightDirection = lightDirection;
    s_Data.Stats = {};

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    s_Data.BasicShader->Bind();
    s_Data.BasicShader->SetMat4("u_ViewProjection", s_Data.ViewProjection);
    s_Data.BasicShader->SetFloat3("u_LightDirection",
                             glm::normalize(s_Data.LightDirection));
    s_Data.BasicShader->SetInt("u_Albedo", 0);
}

void Renderer3D::DrawMesh(const Ref<Mesh>& mesh, const glm::mat4& transform,
                          const glm::vec4& color, const Ref<Texture2D>& texture) {
    if (!mesh || !s_Data.BasicShader) {
        return;
    }

    s_Data.BasicShader->SetMat4("u_Model", transform);
    s_Data.BasicShader->SetFloat4("u_Color", color);

    const Ref<Texture2D>& albedo = texture ? texture : s_Data.WhiteTexture;
    albedo->Bind(0);

    mesh->Bind();
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh->GetIndexCount()),
                   GL_UNSIGNED_INT, nullptr);
    ++s_Data.Stats.DrawCalls;
    ++s_Data.Stats.MeshCount;
}

void Renderer3D::EndScene() {
    glDisable(GL_DEPTH_TEST);
}

Renderer3D::Statistics& Renderer3D::GetStats() {
    return s_Data.Stats;
}

} // namespace engine
