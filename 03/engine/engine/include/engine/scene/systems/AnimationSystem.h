#pragma once

#include <glm/glm.hpp>

namespace engine {

class Scene;
struct SpriteRenderer;
struct Animator;

// 2D spritesheet 動畫:推進 Animator 時間並更新 SpriteRenderer 的 atlas UV。
class AnimationSystem {
public:
    static glm::vec4 GetFrameUV(int frame, int columns, int rows);
    static void ApplyFrame(const SpriteRenderer& sprite, const Animator& animator);
    static void Update(Scene& scene, float dt);
};

} // namespace engine
