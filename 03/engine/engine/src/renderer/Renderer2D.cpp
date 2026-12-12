#include <engine/renderer/Renderer2D.h>

#include <engine/Log.h>
#include <engine/renderer/RenderCommand.h>
#include <engine/renderer/Shader.h>
#include <engine/renderer/VertexArray.h>
#include <engine/resource/ResourceManager.h>

#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <cstddef>
#include <vector>

namespace engine {

namespace {

struct QuadVertex {
    glm::vec3 Position;
    glm::vec4 Color;
    glm::vec2 TexCoord;
    float TexIndex;
    float TilingFactor;
};

struct Renderer2DData {
    static constexpr u32 MaxQuads = 10000;
    static constexpr u32 MaxVertices = MaxQuads * 4;
    static constexpr u32 MaxIndices = MaxQuads * 6;
    static constexpr u32 MaxTextureSlots = 16;

    Ref<VertexArray> QuadVertexArray;
    Ref<VertexBuffer> QuadVertexBuffer;
    Handle<Shader> TextureShader;
    Ref<Texture2D> WhiteTexture;

    std::vector<QuadVertex> Vertices;
    QuadVertex* Base = nullptr;
    QuadVertex* Ptr = nullptr;
    u32 IndexCount = 0;

    std::array<Ref<Texture2D>, MaxTextureSlots> TextureSlots;
    u32 TextureSlotIndex = 1;

    glm::vec3 QuadPositions[4];
    glm::vec2 QuadTexCoords[4];

    glm::mat4 ViewProjection{1.0f};
    Renderer2D::Statistics Stats;
};

Renderer2DData s_Data;

} // namespace

void Renderer2D::Init() {
    ResourceManager::Init();

    s_Data.Vertices.resize(Renderer2DData::MaxVertices);
    s_Data.Base = s_Data.Vertices.data();
    s_Data.Ptr = s_Data.Base;

    s_Data.QuadVertexArray = VertexArray::Create();

    s_Data.QuadVertexBuffer = VertexBuffer::Create(Renderer2DData::MaxVertices * sizeof(QuadVertex));
    s_Data.QuadVertexBuffer->SetLayout({
        {ShaderDataType::Float3, "a_Position"},
        {ShaderDataType::Float4, "a_Color"},
        {ShaderDataType::Float2, "a_TexCoord"},
        {ShaderDataType::Float, "a_TexIndex"},
        {ShaderDataType::Float, "a_TilingFactor"},
    });
    s_Data.QuadVertexArray->AddVertexBuffer(s_Data.QuadVertexBuffer);

    std::vector<u32> indices(Renderer2DData::MaxIndices);
    u32 offset = 0;
    for (u32 i = 0; i < Renderer2DData::MaxIndices; i += 6) {
        indices[i + 0] = offset + 0;
        indices[i + 1] = offset + 1;
        indices[i + 2] = offset + 2;
        indices[i + 3] = offset + 2;
        indices[i + 4] = offset + 3;
        indices[i + 5] = offset + 0;
        offset += 4;
    }
    s_Data.QuadVertexArray->SetIndexBuffer(
        IndexBuffer::Create(indices.data(), Renderer2DData::MaxIndices));

    const u32 whitePixel = 0xffffffff;
    s_Data.WhiteTexture = Texture2D::Create(1, 1, &whitePixel);
    s_Data.TextureSlots[0] = s_Data.WhiteTexture;

    int samplers[Renderer2DData::MaxTextureSlots];
    for (u32 i = 0; i < Renderer2DData::MaxTextureSlots; ++i) {
        samplers[i] = static_cast<int>(i);
    }

    s_Data.TextureShader = ResourceManager::LoadShader("shaders/quad-batch");
    s_Data.TextureShader->Bind();
    s_Data.TextureShader->SetIntArray("u_Textures", samplers,
                                      Renderer2DData::MaxTextureSlots);

    s_Data.QuadPositions[0] = {-0.5f, -0.5f, 0.0f};
    s_Data.QuadPositions[1] = {0.5f, -0.5f, 0.0f};
    s_Data.QuadPositions[2] = {0.5f, 0.5f, 0.0f};
    s_Data.QuadPositions[3] = {-0.5f, 0.5f, 0.0f};

    s_Data.QuadTexCoords[0] = {0.0f, 0.0f};
    s_Data.QuadTexCoords[1] = {1.0f, 0.0f};
    s_Data.QuadTexCoords[2] = {1.0f, 1.0f};
    s_Data.QuadTexCoords[3] = {0.0f, 1.0f};

    ENGINE_CORE_INFO("Renderer2D initialized (max {} quads, {} texture slots)",
                     Renderer2DData::MaxQuads, Renderer2DData::MaxTextureSlots);
}

void Renderer2D::Shutdown() {
    ResourceManager::ReleaseShader(s_Data.TextureShader);
    s_Data.TextureShader = {};
    s_Data.WhiteTexture.reset();
    s_Data.QuadVertexBuffer.reset();
    s_Data.QuadVertexArray.reset();
    s_Data.Vertices.clear();
    s_Data.Base = nullptr;
    s_Data.Ptr = nullptr;
    s_Data.IndexCount = 0;
    s_Data.TextureSlotIndex = 1;
    s_Data.TextureSlots.fill(nullptr);
    s_Data.Stats = {};
}

void Renderer2D::BeginScene(const OrthographicCamera& camera) {
    s_Data.ViewProjection = camera.GetViewProjectionMatrix();

    s_Data.TextureShader->Bind();
    s_Data.TextureShader->SetMat4("u_ViewProjection", s_Data.ViewProjection);

    s_Data.Stats = {};
    StartBatch();
}

void Renderer2D::EndScene() {
    Flush();
}

void Renderer2D::Flush() {
    if (s_Data.IndexCount == 0) {
        return;
    }

    const auto dataSize = static_cast<u32>(
        reinterpret_cast<const u8*>(s_Data.Ptr) - reinterpret_cast<const u8*>(s_Data.Base));
    s_Data.QuadVertexBuffer->SetData(s_Data.Base, dataSize);

    for (u32 i = 0; i < s_Data.TextureSlotIndex; ++i) {
        s_Data.TextureSlots[i]->Bind(i);
    }

    RenderCommand::DrawIndexed(s_Data.QuadVertexArray, s_Data.IndexCount);
    ++s_Data.Stats.DrawCalls;
}

void Renderer2D::StartBatch() {
    s_Data.Ptr = s_Data.Base;
    s_Data.IndexCount = 0;
    s_Data.TextureSlotIndex = 1;
}

void Renderer2D::FlushAndReset() {
    Flush();
    StartBatch();
}

void Renderer2D::DrawQuadInternal(const glm::mat4& transform, const glm::vec4& color,
                                  const Ref<Texture2D>& texture, float tilingFactor,
                                  const glm::vec2& uv0, const glm::vec2& uv1) {
    if (s_Data.IndexCount >= Renderer2DData::MaxIndices) {
        FlushAndReset();
    }

    float textureIndex = 0.0f;
    if (texture) {
        for (u32 i = 1; i < s_Data.TextureSlotIndex; ++i) {
            if (s_Data.TextureSlots[i].get() == texture.get()) {
                textureIndex = static_cast<float>(i);
                break;
            }
        }

        if (textureIndex == 0.0f) {
            if (s_Data.TextureSlotIndex >= Renderer2DData::MaxTextureSlots) {
                FlushAndReset();
            }

            textureIndex = static_cast<float>(s_Data.TextureSlotIndex);
            s_Data.TextureSlots[s_Data.TextureSlotIndex] = texture;
            ++s_Data.TextureSlotIndex;
        }
    }

    for (int i = 0; i < 4; ++i) {
        s_Data.Ptr->Position = glm::vec3(transform * glm::vec4(s_Data.QuadPositions[i], 1.0f));
        s_Data.Ptr->Color = color;
        s_Data.Ptr->TexCoord = uv0 + (uv1 - uv0) * s_Data.QuadTexCoords[i];
        s_Data.Ptr->TexIndex = textureIndex;
        s_Data.Ptr->TilingFactor = tilingFactor;
        ++s_Data.Ptr;
    }

    s_Data.IndexCount += 6;
    ++s_Data.Stats.QuadCount;
}

void Renderer2D::DrawQuad(const glm::vec2& position, const glm::vec2& size,
                          const glm::vec4& color) {
    DrawQuad(glm::vec3(position, 0.0f), size, color);
}

void Renderer2D::DrawQuad(const glm::vec3& position, const glm::vec2& size,
                          const glm::vec4& color) {
    const glm::mat4 transform = glm::translate(glm::mat4(1.0f), position) *
                                glm::scale(glm::mat4(1.0f), glm::vec3(size, 1.0f));
    DrawQuadInternal(transform, color, nullptr, 1.0f);
}

void Renderer2D::DrawQuad(const glm::vec2& position, const glm::vec2& size,
                          const Ref<Texture2D>& texture, float tilingFactor,
                          const glm::vec4& tintColor) {
    DrawQuad(glm::vec3(position, 0.0f), size, texture, tilingFactor, tintColor);
}

void Renderer2D::DrawQuad(const glm::vec3& position, const glm::vec2& size,
                          const Ref<Texture2D>& texture, float tilingFactor,
                          const glm::vec4& tintColor) {
    const glm::mat4 transform = glm::translate(glm::mat4(1.0f), position) *
                                glm::scale(glm::mat4(1.0f), glm::vec3(size, 1.0f));
    DrawQuadInternal(transform, tintColor, texture, tilingFactor);
}

void Renderer2D::DrawRotatedQuad(const glm::vec2& position, const glm::vec2& size,
                                 float rotation, const glm::vec4& color) {
    DrawRotatedQuad(glm::vec3(position, 0.0f), size, rotation, color);
}

void Renderer2D::DrawRotatedQuad(const glm::vec3& position, const glm::vec2& size,
                                 float rotation, const glm::vec4& color) {
    const glm::mat4 transform =
        glm::translate(glm::mat4(1.0f), position) *
        glm::rotate(glm::mat4(1.0f), rotation, glm::vec3(0.0f, 0.0f, 1.0f)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(size, 1.0f));
    DrawQuadInternal(transform, color, nullptr, 1.0f);
}

void Renderer2D::DrawRotatedQuad(const glm::vec2& position, const glm::vec2& size,
                                 float rotation, const Ref<Texture2D>& texture,
                                 float tilingFactor, const glm::vec4& tintColor) {
    const glm::mat4 transform =
        glm::translate(glm::mat4(1.0f), glm::vec3(position, 0.0f)) *
        glm::rotate(glm::mat4(1.0f), rotation, glm::vec3(0.0f, 0.0f, 1.0f)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(size, 1.0f));
    DrawQuadInternal(transform, tintColor, texture, tilingFactor);
}

void Renderer2D::DrawQuad(const glm::mat4& transform, const glm::vec4& color) {
    DrawQuadInternal(transform, color, nullptr, 1.0f);
}

void Renderer2D::DrawQuad(const glm::mat4& transform, const Ref<Texture2D>& texture,
                          float tilingFactor, const glm::vec4& tintColor) {
    DrawQuadInternal(transform, tintColor, texture, tilingFactor);
}

void Renderer2D::DrawQuad(const glm::mat4& transform, const Ref<Texture2D>& texture,
                          const glm::vec2& uv0, const glm::vec2& uv1,
                          const glm::vec4& tintColor) {
    DrawQuadInternal(transform, tintColor, texture, 1.0f, uv0, uv1);
}

Renderer2D::Statistics& Renderer2D::GetStats() {
    return s_Data.Stats;
}

void Renderer2D::ResetStats() {
    s_Data.Stats = {};
}

} // namespace engine
