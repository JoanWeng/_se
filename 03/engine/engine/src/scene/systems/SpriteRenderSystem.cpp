#include <engine/scene/systems/SpriteRenderSystem.h>

#include <engine/renderer/Renderer2D.h>
#include <engine/scene/systems/AnimationSystem.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>

#include <algorithm>
#include <vector>

namespace engine {

namespace {

struct SpriteDraw {
    float Z;
    const Transform* TransformData;
    const SpriteRenderer* SpriteData;
};

} // namespace

void SpriteRenderSystem::Render(Scene& scene, const OrthographicCamera& camera) {
    std::vector<SpriteDraw> draws;
    for (auto [entity, transform, sprite] :
         scene.GetRegistry().view<Transform, SpriteRenderer>().each()) {
        (void)entity;
        draws.push_back({transform.Position.z, &transform, &sprite});
    }

    // Position.z 決定 2D 疊放順序(小的先畫)。
    std::sort(draws.begin(), draws.end(), [](const SpriteDraw& a, const SpriteDraw& b) {
        return a.Z < b.Z;
    });

    Renderer2D::BeginScene(camera);

    // Tilemap 先畫,作為背景;tile 以 Transform 為中心排列。
    for (auto [entity, transform, tilemap] :
         scene.GetRegistry().view<Transform, Tilemap>().each()) {
        (void)entity;
        if (tilemap.Width <= 0 || tilemap.Height <= 0 || tilemap.TileSize <= 0.0f) {
            continue;
        }
        const Ref<Texture2D> texture = tilemap.Texture.GetRef();
        const int expected = tilemap.Width * tilemap.Height;
        const int count = std::min(expected, static_cast<int>(tilemap.Tiles.size()));
        for (int index = 0; index < count; ++index) {
            const int tile = tilemap.Tiles[index];
            if (tile < 0) {
                continue;
            }
            const int row = index / tilemap.Width;
            const int column = index % tilemap.Width;
            const glm::vec2 offset{
                (static_cast<float>(column) - static_cast<float>(tilemap.Width) * 0.5f +
                 0.5f) * tilemap.TileSize,
                (static_cast<float>(tilemap.Height) * 0.5f - static_cast<float>(row) - 0.5f) *
                    tilemap.TileSize};
            const glm::mat4 tileTransform =
                transform.Matrix * glm::translate(glm::mat4(1.0f), glm::vec3(offset, 0.0f)) *
                glm::scale(glm::mat4(1.0f), glm::vec3(tilemap.TileSize, tilemap.TileSize, 1.0f));
            if (texture) {
                const glm::vec4 uv =
                    AnimationSystem::GetFrameUV(tile, tilemap.Columns, tilemap.Rows);
                Renderer2D::DrawQuad(tileTransform, texture, {uv.x, uv.y}, {uv.z, uv.w},
                                     tilemap.Color);
            } else {
                Renderer2D::DrawQuad(tileTransform, tilemap.Color);
            }
        }
    }

    for (const SpriteDraw& draw : draws) {
        const Ref<Texture2D> texture = draw.SpriteData->Texture.GetRef();
        const auto& uv = draw.SpriteData->TexCoords;
        const bool fullTexture = uv.x == 0.0f && uv.y == 0.0f && uv.z == 1.0f &&
                                 uv.w == 1.0f;
        if (texture && !fullTexture) {
            Renderer2D::DrawQuad(draw.TransformData->Matrix, texture, {uv.x, uv.y},
                                 {uv.z, uv.w}, draw.SpriteData->Color);
        } else if (texture) {
            Renderer2D::DrawQuad(draw.TransformData->Matrix, texture,
                                 draw.SpriteData->TilingFactor, draw.SpriteData->Color);
        } else {
            Renderer2D::DrawQuad(draw.TransformData->Matrix, draw.SpriteData->Color);
        }
    }

    Renderer2D::EndScene();
}

} // namespace engine
