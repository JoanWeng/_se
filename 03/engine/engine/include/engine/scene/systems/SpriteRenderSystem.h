#pragma once

namespace engine {

class Scene;
class OrthographicCamera;

class SpriteRenderSystem {
public:
    // 會自行 BeginScene/EndScene,呼叫端只需先清畫面。
    static void Render(Scene& scene, const OrthographicCamera& camera);
};

} // namespace engine
