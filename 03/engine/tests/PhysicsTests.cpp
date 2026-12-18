#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/systems/PhysicsSystem.h>

#include <cmath>
#include <cstdio>

namespace {

int g_Failures = 0;

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

bool Near(float a, float b, float epsilon = 1e-3f) {
    return std::fabs(a - b) <= epsilon;
}

void TestCircleColliderAndQueries() {
    using namespace engine;
    Scene scene;
    PhysicsSystem::Init({0.0f, -9.81f});

    Entity ground = scene.CreateEntity("CircleGround");
    ground.AddComponent<Transform>().Position = {0.0f, 0.0f, 0.0f};
    auto& groundBody = ground.AddComponent<Rigidbody2D>();
    groundBody.Type = RigidbodyType::Static;
    auto& groundCollider = ground.AddComponent<BoxCollider2D>();
    groundCollider.Size = {8.0f, 0.5f};

    Entity ball = scene.CreateEntity("Ball");
    auto& ballTransform = ball.AddComponent<Transform>();
    ballTransform.Position = {0.0f, 4.0f, 0.0f};
    auto& ballBody = ball.AddComponent<Rigidbody2D>();
    ballBody.Type = RigidbodyType::Dynamic;
    auto& circle = ball.AddComponent<CircleCollider2D>();
    circle.Radius = 0.5f;

    for (int i = 0; i < 180; ++i) {
        PhysicsSystem::Update(scene, 1.0f / 60.0f);
    }
    Check(ballTransform.Position.y > 0.0f && ballTransform.Position.y < 1.0f,
          "circle collider rests on ground");

    // 射線與圓形查詢。
    RaycastHit hit;
    Check(PhysicsSystem::Raycast({-5.0f, 0.25f}, {1.0f, 0.0f}, 20.0f, hit),
          "raycast hits a fixture");
    Check(hit.Entity != entt::null, "raycast returns entity");
    Check(Near(hit.Distance, 1.0f, 0.2f), "raycast reports distance");
    Check(!PhysicsSystem::Raycast({-5.0f, 5.0f}, {1.0f, 0.0f}, 20.0f, hit),
          "raycast misses empty space");

    const auto overlaps = PhysicsSystem::OverlapCircle({0.0f, 0.25f}, 0.75f);
    bool foundGround = false;
    for (const entt::entity handle : overlaps) {
        if (handle == ground.GetHandle()) {
            foundGround = true;
        }
    }
    Check(foundGround, "overlap circle finds ground");
    Check(PhysicsSystem::OverlapCircle({50.0f, 50.0f}, 0.5f).empty(),
          "overlap circle in empty space returns none");

    // 圖層遮罩:layer 1 只和 layer 2 碰撞,應穿過 layer 1 的地面。
    Scene maskedScene;
    Entity maskedGround = maskedScene.CreateEntity("MaskedGround");
    maskedGround.AddComponent<Transform>().Position = {0.0f, 0.0f, 0.0f};
    maskedGround.AddComponent<Rigidbody2D>().Type = RigidbodyType::Static;
    auto& maskedGroundCollider = maskedGround.AddComponent<BoxCollider2D>();
    maskedGroundCollider.Size = {8.0f, 0.5f};
    maskedGroundCollider.Layer = 1;
    maskedGroundCollider.Mask = 0xFFu;

    Entity ghost = maskedScene.CreateEntity("Ghost");
    auto& ghostTransform = ghost.AddComponent<Transform>();
    ghostTransform.Position = {0.0f, 4.0f, 0.0f};
    ghost.AddComponent<Rigidbody2D>().Type = RigidbodyType::Dynamic;
    auto& ghostCollider = ghost.AddComponent<BoxCollider2D>();
    ghostCollider.Size = {0.5f, 0.5f};
    ghostCollider.Layer = 1;
    ghostCollider.Mask = 1u << 1; // 只和 layer 2 碰撞
    for (int i = 0; i < 180; ++i) {
        PhysicsSystem::Update(maskedScene, 1.0f / 60.0f);
    }
    Check(ghostTransform.Position.y < -4.0f, "collision mask filters out ground");

    PhysicsSystem::Shutdown();
}

} // namespace

int main() {
    using namespace engine;

    Log::Init();

    Scene scene;
    PhysicsSystem::Init({0.0f, -9.81f});
    Check(PhysicsSystem::IsInitialized(), "physics initializes");

    Entity ground = scene.CreateEntity("Ground");
    auto& groundTransform = ground.AddComponent<Transform>();
    groundTransform.Position = {0.0f, -1.0f, 0.0f};
    auto& groundBody = ground.AddComponent<Rigidbody2D>();
    groundBody.Type = RigidbodyType::Static;
    auto& groundCollider = ground.AddComponent<BoxCollider2D>();
    groundCollider.Size = {10.0f, 0.2f};

    Entity box = scene.CreateEntity("Box");
    auto& boxTransform = box.AddComponent<Transform>();
    boxTransform.Position = {0.0f, 5.0f, 0.0f};
    auto& boxBody = box.AddComponent<Rigidbody2D>();
    boxBody.Type = RigidbodyType::Dynamic;
    auto& boxCollider = box.AddComponent<BoxCollider2D>();
    boxCollider.Size = {0.5f, 0.5f};

    for (int i = 0; i < 180; ++i) {
        PhysicsSystem::Update(scene, 1.0f / 60.0f);
    }

    Check(boxBody.RuntimeBody != nullptr, "dynamic body is created");
    Check(boxTransform.Position.y < 4.0f, "dynamic body falls");
    Check(boxTransform.Position.y > -1.5f, "dynamic body stays above ground");
    Check(Near(groundTransform.Position.y, -1.0f), "static body does not move");

    PhysicsSystem::Shutdown();
    Check(!PhysicsSystem::IsInitialized(), "physics shuts down");

    TestCircleColliderAndQueries();

    if (g_Failures == 0) {
        std::printf("PhysicsTests: all passed\n");
        return 0;
    }

    std::printf("PhysicsTests: %d failure(s)\n", g_Failures);
    return 1;
}
