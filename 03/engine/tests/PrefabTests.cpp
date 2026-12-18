#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/editor/Prefab.h>

#include <cstdio>
#include <filesystem>
#include <string>

namespace {

int g_Failures = 0;

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

using namespace engine;

void TestPrefabSaveInstantiateAndReload() {
    const std::string prefabPath = "prefabs/prefab-test.prefab.json";
    const std::string sceneDumpPath = "prefab-test-not-a-prefab.json";

    Scene source;
    Entity root = source.CreateEntity("Tower");
    auto& rootTransform = root.AddComponent<Transform>();
    rootTransform.Position = {1.0f, 2.0f, 1.0f};
    rootTransform.Rotation = 0.25f;
    rootTransform.Scale = {2.0f, 2.0f};
    root.AddComponent<SpriteRenderer>();
    root.GetComponent<SpriteRenderer>().TilingFactor = 3.0f;

    Entity gun = source.CreateEntity("Gun");
    gun.AddComponent<Transform>().Position = {0.0f, 0.5f, 0.0f};
    auto& collider = gun.AddComponent<BoxCollider2D>();
    collider.Size = {2.0f, 3.0f};
    gun.AddComponent<ScriptComponent>().ScriptPath = "scripts/spinner.lua";
    Check(source.SetParent(gun, root), "source parent set");

    Entity tip = source.CreateEntity("Tip");
    tip.AddComponent<Transform>();
    Check(source.SetParent(tip, gun), "source grandchild parent set");

    Check(Prefab::SaveFromEntity(source, root, prefabPath), "save prefab succeeds");

    Scene target;
    glm::vec3 spawnPosition{5.0f, -3.0f, 1.0f};
    Entity instanceA = Prefab::Instantiate(target, prefabPath, &spawnPosition);
    Check(instanceA.IsValid(), "instantiate prefab");
    Check(target.GetEntityCount() == 3, "instantiate creates subtree");
    if (!instanceA.IsValid()) {
        return;
    }

    Check(instanceA.GetComponent<Tag>().Name == "Tower", "root tag copied");
    Check(instanceA.GetComponent<Transform>().Position.x == 5.0f &&
              instanceA.GetComponent<Transform>().Position.y == -3.0f,
          "spawn position overrides root transform");
    Check(instanceA.GetComponent<Transform>().Scale.x == 2.0f, "root scale copied");
    Check(instanceA.HasComponent<SpriteRenderer>() &&
              instanceA.GetComponent<SpriteRenderer>().TilingFactor == 3.0f,
          "sprite component copied");
    Check(instanceA.HasComponent<PrefabInstance>() &&
              instanceA.GetComponent<PrefabInstance>().PrefabPath == prefabPath,
          "prefab instance records source path");

    auto children = target.GetChildren(instanceA);
    Check(children.size() == 1 && children[0].GetComponent<Tag>().Name == "Gun",
          "child entity and parent relation copied");
    if (!children.empty()) {
        Entity gunCopy = children[0];
        Check(gunCopy.GetComponent<BoxCollider2D>().Size.x == 2.0f &&
                  gunCopy.GetComponent<BoxCollider2D>().Size.y == 3.0f,
              "collider component copied");
        Check(gunCopy.GetComponent<ScriptComponent>().ScriptPath == "scripts/spinner.lua",
              "script component copied");
        Check(!gunCopy.GetComponent<ScriptComponent>().Started,
              "script runtime state is reset");
        Check(gunCopy.GetComponent<ID>().Value.GetValue() !=
                  gun.GetComponent<ID>().Value.GetValue(),
              "instantiated entity gets new UUID");
        auto grandchildren = target.GetChildren(gunCopy);
        Check(grandchildren.size() == 1 &&
                  grandchildren[0].GetComponent<Tag>().Name == "Tip",
              "grandchild relation copied");
    }

    Entity instanceB = Prefab::Instantiate(target, prefabPath);
    Check(instanceB.IsValid(), "second instantiate succeeds");
    Check(instanceB.GetComponent<ID>().Value.GetValue() !=
              instanceA.GetComponent<ID>().Value.GetValue(),
          "second instance has unique root UUID");
    Check(instanceB.GetComponent<Transform>().Position.x == 1.0f &&
              instanceB.GetComponent<Transform>().Position.y == 2.0f,
          "default instantiate keeps prefab root position");
    Check(target.GetEntityCount() == 6, "two instances coexist");

    // 修改來源場景後重新存檔,實例可重新載入並保留目前位置。
    gun.GetComponent<BoxCollider2D>().Size = {4.0f, 5.0f};
    Entity shield = source.CreateEntity("Shield");
    shield.AddComponent<Transform>();
    Check(source.SetParent(shield, root), "source shield parent set");
    Check(Prefab::SaveFromEntity(source, root, prefabPath), "updated prefab saved");

    Entity reloaded = Prefab::ReloadInstance(target, instanceA);
    Check(reloaded.IsValid(), "reload returns new root");
    Check(!instanceA.IsValid(), "old instance root destroyed");
    Check(target.GetEntityCount() == 7, "reloaded subtree replaces old subtree");
    if (reloaded.IsValid()) {
        Check(reloaded.GetComponent<Transform>().Position.x == 5.0f &&
                  reloaded.GetComponent<Transform>().Position.y == -3.0f,
              "reload preserves instance position");
        Check(reloaded.HasComponent<PrefabInstance>(), "reload keeps prefab component");
        auto reloadedChildren = target.GetChildren(reloaded);
        bool foundGun = false;
        bool foundShield = false;
        for (const Entity child : reloadedChildren) {
            const std::string name = child.GetComponent<Tag>().Name;
            if (name == "Gun") {
                foundGun = true;
                Check(child.GetComponent<BoxCollider2D>().Size.x == 4.0f &&
                          child.GetComponent<BoxCollider2D>().Size.y == 5.0f,
                      "reload picks up updated component values");
            } else if (name == "Shield") {
                foundShield = true;
            }
        }
        Check(foundGun && foundShield, "reload picks up added child entity");
    }

    // PrefabInstance 會隨場景序列化保存。
    SceneSerializer serializer(target);
    std::string snapshot;
    Check(serializer.SerializeToString(snapshot), "target scene serializes");
    Check(snapshot.find("prefab-test.prefab.json") != std::string::npos,
          "scene snapshot stores prefab source");
    Check(serializer.DeserializeFromString(snapshot), "target scene restores");
    bool foundPrefabComponent = false;
    for (auto [handle, instance] : target.GetRegistry().view<PrefabInstance>().each()) {
        (void)handle;
        if (instance.PrefabPath == prefabPath) {
            foundPrefabComponent = true;
        }
    }
    Check(foundPrefabComponent, "prefab component restored from snapshot");

    // 非 Prefab JSON 與不存在的檔案都應拒絕實例化。
    Scene plain;
    Entity plainEntity = plain.CreateEntity("Plain");
    plainEntity.AddComponent<Transform>();
    SceneSerializer plainSerializer(plain);
    Check(plainSerializer.Serialize(sceneDumpPath), "write plain scene json");
    Check(!Prefab::Instantiate(target, sceneDumpPath).IsValid(),
          "plain scene JSON is rejected as prefab");
    Check(!Prefab::Instantiate(target, "prefabs/does-not-exist.prefab.json").IsValid(),
          "missing prefab fails");
    Check(!Prefab::SaveFromEntity(source, Entity{}, prefabPath),
          "saving invalid entity fails");

    std::error_code error;
    std::filesystem::remove(prefabPath, error);
    std::filesystem::remove(sceneDumpPath, error);
}

void TestDuplicateAndClipboard() {
    Scene scene;
    Entity root = scene.CreateEntity("Player");
    root.AddComponent<Transform>().Position = {2.0f, 1.0f, 0.0f};
    root.AddComponent<CircleCollider2D>().Radius = 0.4f;
    auto& script = root.AddComponent<ScriptComponent>();
    script.ScriptPath = "scripts/player.lua";
    script.Started = true;
    script.RuntimeRef = 7;

    Entity child = scene.CreateEntity("Weapon");
    child.AddComponent<Transform>();
    child.AddComponent<BoxCollider2D>().Size = {0.2f, 0.8f};
    Check(scene.SetParent(child, root), "duplicate source parent");

    Entity copy = Prefab::Duplicate(scene, root);
    Check(copy.IsValid(), "duplicate creates entity");
    Check(copy.GetComponent<Tag>().Name == "Player", "duplicate keeps tag");
    Check(copy.GetComponent<Transform>().Position.x == 2.25f,
          "duplicate offsets root position");
    Check(copy.HasComponent<CircleCollider2D>() &&
              copy.GetComponent<CircleCollider2D>().Radius == 0.4f,
          "duplicate copies circle collider");
    Check(!copy.GetComponent<ScriptComponent>().Started &&
              copy.GetComponent<ScriptComponent>().RuntimeRef == -1,
          "duplicate resets script runtime state");
    Check(copy.GetComponent<ID>().Value.GetValue() !=
              root.GetComponent<ID>().Value.GetValue(),
          "duplicate gets new UUID");
    auto children = scene.GetChildren(copy);
    Check(children.size() == 1 && children[0].GetComponent<Tag>().Name == "Weapon",
          "duplicate copies subtree and parent relation");

    std::string clipboard;
    Check(Prefab::CopyToString(scene, root, clipboard) && !clipboard.empty(),
          "copy entity to clipboard string");
    Entity pasted = Prefab::PasteFromString(scene, clipboard, copy);
    Check(pasted.IsValid(), "paste entity from clipboard");
    Check(pasted.GetComponent<Tag>().Name == "Player", "paste keeps tag");
    Check(scene.GetParent(pasted) == copy, "paste attaches to requested parent");
    Check(scene.GetChildren(pasted).size() == 1, "paste restores subtree");
    Check(!Prefab::PasteFromString(scene, "not json", {}).IsValid(),
          "paste rejects invalid clipboard data");
}

} // namespace

int main() {
    engine::Log::Init();
    TestPrefabSaveInstantiateAndReload();
    TestDuplicateAndClipboard();

    if (g_Failures == 0) {
        std::printf("PrefabTests: all passed\n");
        return 0;
    }
    std::printf("PrefabTests: %d failure(s)\n", g_Failures);
    return 1;
}
