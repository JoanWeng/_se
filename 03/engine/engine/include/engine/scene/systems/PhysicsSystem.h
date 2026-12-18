#pragma once

#include <glm/glm.hpp>

#include <entt/entt.hpp>

#include <vector>

namespace engine {

class Scene;

enum class CollisionPhase {
    Enter = 0,
    Stay,
    Exit,
};

// 一次物理步進產生的碰撞/觸發事件(EntityA/EntityB 為接觸的兩個 Entity)。
struct CollisionEvent {
    entt::entity EntityA = entt::null;
    entt::entity EntityB = entt::null;
    CollisionPhase Phase = CollisionPhase::Enter;
    bool Trigger = false;
};

// 物理除錯繪製用的世界座標多邊形(圓形以 16 邊形近似)。
struct PhysicsDebugShape {
    std::vector<glm::vec2> Vertices;
    bool Dynamic = false;
};

// 2D 射線查詢結果。
struct RaycastHit {
    entt::entity Entity = entt::null;
    glm::vec2 Point{0.0f};
    glm::vec2 Normal{0.0f, 1.0f};
    float Distance = 0.0f;
    bool Trigger = false;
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

    // 取出並清空自上次呼叫以來累積的碰撞/觸發事件(由 ScriptSystem 消費)。
    static void ConsumeCollisionEvents(std::vector<CollisionEvent>& outEvents);

    // 2D 射線查詢:回傳最近命中的非 trigger fixture;ignore 可忽略自身 Entity。
    // direction 不需正規化;未命中回傳 false。
    static bool Raycast(const glm::vec2& origin, const glm::vec2& direction,
                        float maxDistance, RaycastHit& outHit,
                        entt::entity ignoreEntity = entt::null,
                        bool includeTriggers = false);

    // 圓形重疊查詢:回傳與圓形範圍重疊的 Entity(不含重複)。
    static std::vector<entt::entity> OverlapCircle(const glm::vec2& center,
                                                   float radius,
                                                   bool includeTriggers = false);
};

} // namespace engine
