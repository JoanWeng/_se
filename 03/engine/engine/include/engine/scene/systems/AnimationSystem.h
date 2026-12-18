#pragma once

#include <glm/glm.hpp>

#include <string>

namespace engine {

class Scene;
class Entity;
struct SpriteRenderer;
struct Animator;

// 2D spritesheet 動畫:推進 Animator 時間、更新 atlas UV,並處理事件與簡易狀態機。
class AnimationSystem {
public:
    static glm::vec4 GetFrameUV(int frame, int columns, int rows);
    static void ApplyFrame(const SpriteRenderer& sprite, const Animator& animator);
    static void Update(Scene& scene, float dt);

    // 立即切換到指定名稱的片段(重設時間/影格、套用 UV、派發第 0 格事件)。
    static bool PlayClip(Scene& scene, Entity entity, const std::string& clipName);

    // 佇列狀態機 trigger;下一次 Update 會依 Animator.Transitions 轉移。
    static bool Trigger(Scene& scene, Entity entity, const std::string& trigger);

    // 目前片段名稱;Entity 無 Animator/片段時回傳空字串。
    static std::string GetCurrentClipName(const Animator& animator);
};

} // namespace engine
