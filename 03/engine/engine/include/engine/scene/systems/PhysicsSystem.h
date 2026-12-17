#pragma once

#include <glm/glm.hpp>

#include <vector>

namespace engine {

class Scene;

// 物理除錯繪製用的世界座標多邊形(目前 Box2D 形狀皆為四邊形)。
struct PhysicsDebugShape {
    std::vector<glm::vec2> Vertices;
    bool Dynamic = false;
};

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

    // 取得目前 world 中所有 fixture 的世界座標多邊形,供 Play 除錯繪製。
    static void GetDebugShapes(std::vector<PhysicsDebugShape>& outShapes);
};

} // namespace engine
