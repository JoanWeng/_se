#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/UUID.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/scene/systems/TransformSystem.h>

#include <glm/glm.hpp>

#include <cmath>
#include <cstdio>
#include <string>

namespace {

int g_Failures = 0;

constexpr const char* kScenePath = "scene-serializer-test.json";

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

bool Near(float a, float b, float epsilon = 1e-4f) {
    return std::fabs(a - b) <= epsilon;
}

bool NearVec(const glm::vec3& value, const glm::vec3& expected) {
    return Near(value.x, expected.x) && Near(value.y, expected.y) && Near(value.z, expected.z);
}

engine::Entity FindEntity(engine::Scene& scene, const std::string& name) {
    for (auto [handle, tag] : scene.GetRegistry().view<engine::Tag>().each()) {
        if (tag.Name == name) {
            return engine::Entity{handle, &scene};
        }
    }
    return {};
}

void TestRoundTrip() {
    using namespace engine;

    Scene source;

    Entity cameraEntity = source.CreateEntity("MainCamera");
    auto& cameraComponent = cameraEntity.AddComponent<CameraComponent>();
    cameraComponent.Camera = MakeRef<OrthographicCamera>(-1.6f, 1.6f, -1.0f, 1.0f);
    cameraComponent.Camera->SetPosition({3.0f, 4.0f, 0.0f});
    cameraComponent.Camera->SetRotation(30.0f);
    cameraComponent.Camera->SetZoom(2.0f);
    cameraComponent.Primary = true;

    Entity spriteEntity = source.CreateEntity("Sprite");
    auto& transform = spriteEntity.AddComponent<Transform>();
    transform.Position = {1.25f, -2.5f, 0.75f};
    transform.Rotation = 1.234f;
    transform.Scale = {0.5f, 0.25f};

    auto& sprite = spriteEntity.AddComponent<SpriteRenderer>();
    sprite.Color = {0.1f, 0.2f, 0.3f, 0.4f};
    sprite.TilingFactor = 3.0f;

    auto& rigidbody = spriteEntity.AddComponent<Rigidbody2D>();
    rigidbody.Type = RigidbodyType::Kinematic;
    rigidbody.FixedRotation = true;
    rigidbody.GravityScale = 0.5f;

    auto& collider = spriteEntity.AddComponent<BoxCollider2D>();
    collider.Size = {2.0f, 1.0f};
    collider.Offset = {0.25f, -0.5f};
    collider.Density = 2.0f;
    collider.Friction = 0.4f;
    collider.Restitution = 0.2f;

    auto& script = spriteEntity.AddComponent<ScriptComponent>();
    script.ScriptPath = "scripts/spinner.lua";

    Entity emptyEntity = source.CreateEntity("Empty");

    const UUID cameraID = cameraEntity.GetComponent<ID>().Value;
    const UUID spriteID = spriteEntity.GetComponent<ID>().Value;
    const UUID emptyID = emptyEntity.GetComponent<ID>().Value;

    SceneSerializer serializer(source);
    Check(serializer.Serialize(kScenePath), "serialize succeeds");
    Check(!FileSystem::ReadTextFile(kScenePath).empty(), "scene file is written");

    Scene target;
    target.CreateEntity("Stale");
    SceneSerializer loader(target);
    Check(loader.Deserialize(kScenePath), "deserialize succeeds");
    Check(target.GetEntityCount() == 3, "old entities cleared, three loaded");

    Entity loadedCamera = FindEntity(target, "MainCamera");
    Entity loadedSprite = FindEntity(target, "Sprite");
    Entity loadedEmpty = FindEntity(target, "Empty");

    Check(loadedCamera.IsValid(), "camera entity restored");
    Check(loadedSprite.IsValid(), "sprite entity restored");
    Check(loadedEmpty.IsValid(), "empty entity restored");

    Check(loadedCamera.GetComponent<ID>().Value == cameraID, "camera UUID restored");
    Check(loadedSprite.GetComponent<ID>().Value == spriteID, "sprite UUID restored");
    Check(loadedEmpty.GetComponent<ID>().Value == emptyID, "empty UUID restored");

    const auto& loadedTransform = loadedSprite.GetComponent<Transform>();
    Check(NearVec(loadedTransform.Position, {1.25f, -2.5f, 0.75f}), "position restored");
    Check(Near(loadedTransform.Rotation, 1.234f), "rotation restored");
    Check(Near(loadedTransform.Scale.x, 0.5f) && Near(loadedTransform.Scale.y, 0.25f),
          "scale restored");

    const auto& loadedSpriteRenderer = loadedSprite.GetComponent<SpriteRenderer>();
    Check(Near(loadedSpriteRenderer.Color.x, 0.1f) &&
              Near(loadedSpriteRenderer.Color.w, 0.4f),
          "sprite color restored");
    Check(Near(loadedSpriteRenderer.TilingFactor, 3.0f), "tiling restored");
    Check(!loadedSpriteRenderer.Texture.IsValid(), "empty texture stays untextured");

    const auto& loadedRigidbody = loadedSprite.GetComponent<Rigidbody2D>();
    Check(loadedRigidbody.Type == RigidbodyType::Kinematic, "rigidbody type restored");
    Check(loadedRigidbody.FixedRotation, "rigidbody fixed rotation restored");
    Check(Near(loadedRigidbody.GravityScale, 0.5f), "rigidbody gravity restored");

    const auto& loadedCollider = loadedSprite.GetComponent<BoxCollider2D>();
    Check(Near(loadedCollider.Size.x, 2.0f) && Near(loadedCollider.Size.y, 1.0f),
          "collider size restored");
    Check(Near(loadedCollider.Offset.x, 0.25f) && Near(loadedCollider.Offset.y, -0.5f),
          "collider offset restored");
    Check(Near(loadedCollider.Density, 2.0f) && Near(loadedCollider.Friction, 0.4f) &&
              Near(loadedCollider.Restitution, 0.2f),
          "collider material restored");

    const auto& loadedScript = loadedSprite.GetComponent<ScriptComponent>();
    Check(loadedScript.ScriptPath == "scripts/spinner.lua", "script path restored");

    const auto& loadedCameraComponent = loadedCamera.GetComponent<CameraComponent>();
    Check(loadedCameraComponent.Primary, "primary flag restored");
    Check(loadedCameraComponent.Camera != nullptr, "camera object restored");
    if (loadedCameraComponent.Camera) {
        const auto& camera = *loadedCameraComponent.Camera;
        Check(NearVec(camera.GetPosition(), {3.0f, 4.0f, 0.0f}), "camera position restored");
        Check(Near(camera.GetRotation(), 30.0f), "camera rotation restored");
        Check(Near(camera.GetZoom(), 2.0f), "camera zoom restored");
        Check(Near(camera.GetLeft(), -1.6f) && Near(camera.GetRight(), 1.6f) &&
                  Near(camera.GetBottom(), -1.0f) && Near(camera.GetTop(), 1.0f),
              "camera bounds restored");
    }
}

void TestParentRoundTrip() {
    using namespace engine;

    Scene source;
    Entity parent = source.CreateEntity("Parent");
    auto& parentTransform = parent.AddComponent<Transform>();
    parentTransform.Position = {3.0f, 1.0f, 0.0f};

    Entity child = source.CreateEntity("Child");
    auto& childTransform = child.AddComponent<Transform>();
    childTransform.Position = {0.5f, -0.25f, 0.0f};
    Check(source.SetParent(child, parent), "serializer scene sets parent");

    SceneSerializer serializer(source);
    Check(serializer.Serialize("scene-hierarchy-test.json"), "hierarchy serialize succeeds");

    Scene target;
    SceneSerializer loader(target);
    Check(loader.Deserialize("scene-hierarchy-test.json"), "hierarchy deserialize succeeds");

    Entity loadedParent = FindEntity(target, "Parent");
    Entity loadedChild = FindEntity(target, "Child");
    Check(loadedParent.IsValid() && loadedChild.IsValid(), "hierarchy entities restored");
    Check(target.GetParent(loadedChild) == loadedParent, "parent relationship restored");

    TransformSystem::Update(target);
    const auto& loadedChildTransform = loadedChild.GetComponent<Transform>();
    Check(NearVec(loadedChildTransform.Matrix * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f),
                  glm::vec3(3.5f, 0.75f, 0.0f)),
          "restored hierarchy composes transforms");
}

void TestMalformedAndMissing() {
    using namespace engine;

    Scene scene;
    SceneSerializer serializer(scene);

    Check(!serializer.Deserialize("definitely-missing-scene.json"),
          "missing file fails");

    Check(FileSystem::WriteTextFile("scene-malformed-test.json", "{\"entities\": ["),
          "write malformed test file");
    Check(!serializer.Deserialize("scene-malformed-test.json"), "malformed JSON fails");

    Check(FileSystem::WriteTextFile("scene-no-entities-test.json", "{\"version\": 1}"),
          "write scene without entities");
    Check(!serializer.Deserialize("scene-no-entities-test.json"),
          "scene without entities array fails");
}

} // namespace

int main() {
    engine::Log::Init();

    TestRoundTrip();
    TestParentRoundTrip();
    TestMalformedAndMissing();

    if (g_Failures == 0) {
        std::printf("SceneSerializerTests: all passed\n");
        return 0;
    }

    std::printf("SceneSerializerTests: %d failure(s)\n", g_Failures);
    return 1;
}
