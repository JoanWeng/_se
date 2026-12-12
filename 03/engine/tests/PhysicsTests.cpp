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

    if (g_Failures == 0) {
        std::printf("PhysicsTests: all passed\n");
        return 0;
    }

    std::printf("PhysicsTests: %d failure(s)\n", g_Failures);
    return 1;
}
