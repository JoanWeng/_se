#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/systems/CameraSystem.h>
#include <engine/scene/systems/TransformSystem.h>

#include <glm/glm.hpp>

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

bool Near(float a, float b, float epsilon = 1e-4f) {
    return std::fabs(a - b) <= epsilon;
}

bool NearVec(const glm::vec4& value, const glm::vec3& expected, float epsilon = 1e-4f) {
    return Near(value.x, expected.x, epsilon) && Near(value.y, expected.y, epsilon) &&
           Near(value.z, expected.z, epsilon);
}

void TestEntityBasics() {
    using namespace engine;

    Scene scene;
    Entity entity = scene.CreateEntity("Player");

    Check(entity.IsValid(), "created entity is valid");
    Check(scene.GetEntityCount() == 1, "scene has one entity");
    Check(entity.HasComponent<Tag>(), "entity has Tag");
    Check(entity.HasComponent<ID>(), "entity has ID");
    Check(entity.GetComponent<Tag>().Name == "Player", "tag keeps name");

    Transform& transform = entity.AddComponent<Transform>();
    transform.Position = {3.0f, 4.0f, 0.0f};
    Check(entity.HasComponent<Transform>(), "entity has Transform");
    Check(Near(entity.GetComponent<Transform>().Position.x, 3.0f), "transform position set");

    entity.RemoveComponent<Transform>();
    Check(!entity.HasComponent<Transform>(), "component removed");

    scene.DestroyEntity(entity);
    Check(!entity.IsValid(), "destroyed entity is invalid");
    Check(scene.GetEntityCount() == 0, "scene is empty");
}

void TestTransformSystem() {
    using namespace engine;

    Scene scene;
    Entity entity = scene.CreateEntity("Mover");
    Transform& transform = entity.AddComponent<Transform>();
    transform.Position = {10.0f, 5.0f, 0.0f};
    transform.Rotation = glm::radians(90.0f);
    transform.Scale = {2.0f, 3.0f};

    TransformSystem::Update(scene);

    Check(NearVec(transform.Matrix * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f),
                  glm::vec3(10.0f, 5.0f, 0.0f)),
          "origin maps to position");

    // 單位 X 先縮放 2,再旋轉 90 度 -> (0, 2)。
    Check(NearVec(transform.Matrix * glm::vec4(1.0f, 0.0f, 0.0f, 1.0f),
                  glm::vec3(10.0f, 7.0f, 0.0f)),
          "scale then rotate then translate");

    Check(NearVec(transform.Matrix * glm::vec4(0.0f, 1.0f, 0.0f, 1.0f),
                  glm::vec3(7.0f, 5.0f, 0.0f)),
          "unit Y rotates to -X");
}

void TestHierarchy() {
    using namespace engine;

    Scene scene;
    Entity parent = scene.CreateEntity("Parent");
    auto& parentTransform = parent.AddComponent<Transform>();
    parentTransform.Position = {2.0f, 0.0f, 0.0f};
    parentTransform.Rotation = glm::radians(90.0f);

    Entity child = scene.CreateEntity("Child");
    auto& childTransform = child.AddComponent<Transform>();
    childTransform.Position = {1.0f, 0.0f, 0.0f};

    Check(scene.SetParent(child, parent), "set parent succeeds");
    Check(scene.GetParent(child) == parent, "parent lookup returns parent");
    Check(scene.GetChildren(parent).size() == 1, "parent has one child");
    Check(!scene.SetParent(parent, child), "cycle is rejected");

    TransformSystem::Update(scene);
    Check(NearVec(childTransform.Matrix * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f),
                  glm::vec3(2.0f, 1.0f, 0.0f)),
          "child transform composes with parent");

    scene.ClearParent(child);
    TransformSystem::Update(scene);
    Check(NearVec(childTransform.Matrix * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f),
                  glm::vec3(1.0f, 0.0f, 0.0f)),
          "clearing parent restores local transform");
    Check(!scene.GetParent(child).IsValid(), "cleared parent lookup is invalid");
}

void TestCameraSystem() {
    using namespace engine;

    Scene scene;
    Check(CameraSystem::GetPrimaryCamera(scene) == nullptr, "no camera without component");

    Entity cameraEntity = scene.CreateEntity("Camera");
    CameraComponent& cameraComponent = cameraEntity.AddComponent<CameraComponent>();
    cameraComponent.Camera = MakeRef<OrthographicCamera>(-2.0f, 2.0f, -1.0f, 1.0f);
    cameraComponent.Primary = true;

    Check(CameraSystem::GetPrimaryCamera(scene) == cameraComponent.Camera.get(),
          "primary camera found");

    cameraComponent.Primary = false;
    Check(CameraSystem::GetPrimaryCamera(scene) == nullptr,
          "non-primary camera ignored");
}

void TestUUID() {
    using namespace engine;

    UUID first = UUID::Generate();
    UUID second = UUID::Generate();

    Check(first != second, "generated UUIDs differ");
    Check(first.GetValue() != 0, "UUID is non-zero");
    Check(first.ToString().size() == 16, "UUID string is 16 hex chars");
    Check(UUID(42).ToString() == "000000000000002a", "UUID formatting");
}

} // namespace

int main() {
    TestEntityBasics();
    TestTransformSystem();
    TestHierarchy();
    TestCameraSystem();
    TestUUID();

    if (g_Failures == 0) {
        std::printf("SceneTests: all passed\n");
        return 0;
    }

    std::printf("SceneTests: %d failure(s)\n", g_Failures);
    return 1;
}
