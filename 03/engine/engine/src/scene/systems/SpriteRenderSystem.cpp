#include <engine/scene/systems/SpriteRenderSystem.h>

#include <engine/renderer/Renderer2D.h>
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

    for (const SpriteDraw& draw : draws) {
        const Ref<Texture2D> texture = draw.SpriteData->Texture.GetRef();
        if (texture) {
            Renderer2D::DrawQuad(draw.TransformData->Matrix, texture,
                                 draw.SpriteData->TilingFactor, draw.SpriteData->Color);
        } else {
            Renderer2D::DrawQuad(draw.TransformData->Matrix, draw.SpriteData->Color);
        }
    }

    Renderer2D::EndScene();
}

} // namespace engine
