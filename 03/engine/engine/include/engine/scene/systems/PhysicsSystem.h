#pragma once

#include <glm/glm.hpp>

namespace engine {

class Scene;

// 建立 Box2D world,為有 Rigidbody2D + Transform 的 Entity 建立剛體,
// 步進後把 dynamic/kinematic body 的位置與角度寫回 Transform。
class PhysicsSystem {
public:
    static void Init(const glm::vec2& gravity = {0.0f, -9.81f});
    static void Shutdown();
    static bool IsInitialized();

    static void Update(Scene& scene, float fixedDt);

    // 讓刪除 Entity 時可同步移除對應的 Box2D body。
    static void DestroyBody(void* runtimeBody);
};

} // namespace engine
