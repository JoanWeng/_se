#include <engine/editor/Prefab.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/UUID.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <unordered_map>
#include <vector>

namespace engine {

namespace {

using json = nlohmann::json;

void CollectSubtree(Scene& scene, Entity entity, std::vector<Entity>& out) {
    out.push_back(entity);
    for (const Entity child : scene.GetChildren(entity)) {
        CollectSubtree(scene, child, out);
    }
}

void CopyComponents(const Entity& source, Entity& target, bool includeID) {
    (void)includeID;
    if (source.HasComponent<Transform>()) {
        target.AddComponent<Transform>() = source.GetComponent<Transform>();
    }
    if (source.HasComponent<SpriteRenderer>()) {
        auto& sprite = target.AddComponent<SpriteRenderer>();
        const auto& sourceSprite = source.GetComponent<SpriteRenderer>();
        sprite.Color = sourceSprite.Color;
        sprite.Texture = sourceSprite.Texture;
        sprite.TilingFactor = sourceSprite.TilingFactor;
        sprite.Columns = sourceSprite.Columns;
        sprite.Rows = sourceSprite.Rows;
        sprite.TexCoords = sourceSprite.TexCoords;
    }
    if (source.HasComponent<CameraComponent>()) {
        auto& camera = target.AddComponent<CameraComponent>();
        const auto& sourceCamera = source.GetComponent<CameraComponent>();
        camera.Primary = sourceCamera.Primary;
        if (sourceCamera.Camera) {
            auto& dst = *camera.Camera;
            const auto& src = *sourceCamera.Camera;
            dst.SetProjection(src.GetLeft(), src.GetRight(), src.GetBottom(), src.GetTop());
            dst.SetPosition(src.GetPosition());
            dst.SetRotation(src.GetRotation());
            dst.SetZoom(src.GetZoom());
        }
    }
    if (source.HasComponent<Rigidbody2D>()) {
        auto& rigidbody = target.AddComponent<Rigidbody2D>();
        const auto& sourceRigidbody = source.GetComponent<Rigidbody2D>();
        rigidbody.Type = sourceRigidbody.Type;
        rigidbody.FixedRotation = sourceRigidbody.FixedRotation;
        rigidbody.GravityScale = sourceRigidbody.GravityScale;
        rigidbody.RuntimeBody = nullptr;
    }
    if (source.HasComponent<BoxCollider2D>()) {
        target.AddComponent<BoxCollider2D>() = source.GetComponent<BoxCollider2D>();
    }
    if (source.HasComponent<CircleCollider2D>()) {
        target.AddComponent<CircleCollider2D>() = source.GetComponent<CircleCollider2D>();
    }
    if (source.HasComponent<ScriptComponent>()) {
        auto& script = target.AddComponent<ScriptComponent>();
        script.ScriptPath = source.GetComponent<ScriptComponent>().ScriptPath;
        script.Started = false;
        script.RuntimeRef = -1;
        script.LastModifiedTime = 0.0;
        script.LastFileSize = 0;
    }
    if (source.HasComponent<Animator>()) {
        target.AddComponent<Animator>() = source.GetComponent<Animator>();
        auto& animator = target.GetComponent<Animator>();
        animator.Time = 0.0f;
        animator.QueuedTriggers.clear();
    }
    if (source.HasComponent<Tilemap>()) {
        auto& tilemap = target.AddComponent<Tilemap>();
        const auto& sourceTilemap = source.GetComponent<Tilemap>();
        tilemap.Width = sourceTilemap.Width;
        tilemap.Height = sourceTilemap.Height;
        tilemap.TileSize = sourceTilemap.TileSize;
        tilemap.TexturePath = sourceTilemap.TexturePath;
        tilemap.Texture = sourceTilemap.Texture;
        tilemap.Columns = sourceTilemap.Columns;
        tilemap.Rows = sourceTilemap.Rows;
        tilemap.Color = sourceTilemap.Color;
        tilemap.Tiles = sourceTilemap.Tiles;
        tilemap.RuntimeBody = nullptr;
    }
    if (source.HasComponent<Canvas>()) {
        target.AddComponent<Canvas>() = source.GetComponent<Canvas>();
    }
    if (source.HasComponent<UIRect>()) {
        target.AddComponent<UIRect>() = source.GetComponent<UIRect>();
    }
    if (source.HasComponent<TextComponent>()) {
        target.AddComponent<TextComponent>() = source.GetComponent<TextComponent>();
    }
    if (source.HasComponent<UIButton>()) {
        auto& button = target.AddComponent<UIButton>();
        const auto& sourceButton = source.GetComponent<UIButton>();
        button.Label = sourceButton.Label;
        button.Size = sourceButton.Size;
        button.FontSize = sourceButton.FontSize;
        button.NormalColor = sourceButton.NormalColor;
        button.HoverColor = sourceButton.HoverColor;
        button.PressedColor = sourceButton.PressedColor;
        button.TextColor = sourceButton.TextColor;
        button.Interactable = sourceButton.Interactable;
    }
    if (source.HasComponent<AudioSource>()) {
        auto& audio = target.AddComponent<AudioSource>();
        const auto& sourceAudio = source.GetComponent<AudioSource>();
        audio.ClipPath = sourceAudio.ClipPath;
        audio.Volume = sourceAudio.Volume;
        audio.Loop = sourceAudio.Loop;
        audio.PlayOnAwake = sourceAudio.PlayOnAwake;
    }
    if (source.HasComponent<AudioListener>()) {
        target.AddComponent<AudioListener>() = source.GetComponent<AudioListener>();
    }
    if (source.HasComponent<PrefabInstance>()) {
        target.AddComponent<PrefabInstance>() = source.GetComponent<PrefabInstance>();
    }
}

void DestroySubtree(Scene& scene, Entity entity) {
    if (!entity.IsValid()) {
        return;
    }
    for (const Entity child : scene.GetChildren(entity)) {
        DestroySubtree(scene, child);
    }
    scene.DestroyEntity(entity);
}

} // namespace

bool Prefab::CopyToString(Scene& scene, Entity root, std::string& outText) {
    outText.clear();
    if (!root.IsValid() || root.GetScene() != &scene ||
        !root.HasComponent<ID>() || !root.HasComponent<Tag>()) {
        return false;
    }

    std::vector<Entity> subtree;
    CollectSubtree(scene, root, subtree);

    // 以暫存 Scene 重用 SceneSerializer,確保 Prefab 與場景格式一致。
    Scene temp;
    std::unordered_map<u32, Entity> copied;
    for (const Entity& source : subtree) {
        const UUID id = source.GetComponent<ID>().Value;
        Entity copy = temp.CreateEntityWithUUID(id, source.GetComponent<Tag>().Name);
        CopyComponents(source, copy, true);
        copied.emplace(static_cast<u32>(source.GetHandle()), copy);
    }
    for (const Entity& source : subtree) {
        const Entity parent = scene.GetParent(source);
        if (!parent.IsValid() || source == root) {
            continue;
        }
        const auto childIt = copied.find(static_cast<u32>(source.GetHandle()));
        const auto parentIt = copied.find(static_cast<u32>(parent.GetHandle()));
        if (childIt != copied.end() && parentIt != copied.end()) {
            temp.SetParent(childIt->second, parentIt->second);
        }
    }

    SceneSerializer serializer(temp);
    if (!serializer.SerializeToString(outText)) {
        return false;
    }
    json rootJson;
    try {
        rootJson = json::parse(outText);
    } catch (const json::exception&) {
        outText.clear();
        return false;
    }
    rootJson["prefabRoot"] = root.GetComponent<ID>().Value.ToString();
    rootJson["prefabName"] = root.GetComponent<Tag>().Name;
    outText = rootJson.dump(2);
    return true;
}

bool Prefab::SaveFromEntity(Scene& scene, Entity root, const std::string& filePath) {
    if (filePath.empty()) {
        return false;
    }
    std::string text;
    if (!CopyToString(scene, root, text)) {
        ENGINE_CORE_ERROR("Failed to serialize prefab '{}'", filePath);
        return false;
    }
    const std::filesystem::path path(filePath);
    if (path.has_parent_path()) {
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
    }
    if (!FileSystem::WriteTextFile(filePath, text)) {
        ENGINE_CORE_ERROR("Failed to write prefab '{}'", filePath);
        return false;
    }
    std::vector<Entity> subtree;
    CollectSubtree(scene, root, subtree);
    ENGINE_APP_INFO("Prefab saved: {} ({} entities)", filePath, subtree.size());
    return true;
}

Entity Prefab::Instantiate(Scene& scene, const std::string& filePath,
                           const glm::vec3* position) {
    const std::string text = FileSystem::ReadTextFile(filePath);
    if (text.empty()) {
        ENGINE_APP_WARN("Prefab '{}' not found", filePath);
        return {};
    }

    json rootJson;
    try {
        rootJson = json::parse(text);
    } catch (const json::exception& error) {
        ENGINE_APP_WARN("Invalid prefab '{}': {}", filePath, error.what());
        return {};
    }
    if (!rootJson.contains("prefabRoot") || !rootJson["prefabRoot"].is_string()) {
        ENGINE_APP_WARN("'{}' is not a prefab file", filePath);
        return {};
    }

    const UUID rootID = UUID::FromString(rootJson["prefabRoot"].get<std::string>());
    Scene temp;
    SceneSerializer serializer(temp);
    if (!serializer.DeserializeFromString(text)) {
        return {};
    }
    Entity rootSource = temp.GetEntityByUUID(rootID);
    if (!rootSource.IsValid()) {
        ENGINE_APP_WARN("Prefab '{}' root entity missing", filePath);
        return {};
    }

    std::unordered_map<u32, Entity> created;
    for (auto [handle, tag] : temp.GetRegistry().view<Tag>().each()) {
        Entity source{handle, &temp};
        const UUID newID = UUID::Generate();
        Entity createdEntity = scene.CreateEntityWithUUID(newID, tag.Name);
        CopyComponents(source, createdEntity, false);
        created.emplace(static_cast<u32>(handle), createdEntity);
    }

    // 依原 Prefab 的 Parent 關係重建,根 Entity 不掛回外部父節點。
    for (auto [handle, tag] : temp.GetRegistry().view<Tag>().each()) {
        (void)tag;
        Entity source{handle, &temp};
        if (source == rootSource) {
            continue;
        }
        const Entity parent = temp.GetParent(source);
        if (!parent.IsValid()) {
            continue;
        }
        const auto childIt = created.find(static_cast<u32>(handle));
        const auto parentIt = created.find(static_cast<u32>(parent.GetHandle()));
        if (childIt != created.end() && parentIt != created.end()) {
            scene.SetParent(childIt->second, parentIt->second);
        }
    }

    Entity root = created.at(static_cast<u32>(rootSource.GetHandle()));
    root.AddComponent<PrefabInstance>().PrefabPath = filePath;
    if (position) {
        if (!root.HasComponent<Transform>()) {
            root.AddComponent<Transform>();
        }
        root.GetComponent<Transform>().Position = *position;
    }
    ENGINE_APP_INFO("Prefab instantiated: {} ({} entities)", filePath, created.size());
    return root;
}

Entity Prefab::Duplicate(Scene& scene, Entity root) {
    if (!root.IsValid() || root.GetScene() != &scene) {
        return {};
    }
    std::vector<Entity> subtree;
    CollectSubtree(scene, root, subtree);
    const Entity parent = scene.GetParent(root);

    std::unordered_map<u32, Entity> copied;
    Entity newRoot;
    for (const Entity& source : subtree) {
        const std::string name =
            source.HasComponent<Tag>() ? source.GetComponent<Tag>().Name : "Entity";
        Entity copy = scene.CreateEntity(name);
        CopyComponents(source, copy, false);
        if (source == root) {
            newRoot = copy;
            if (copy.HasComponent<Transform>()) {
                copy.GetComponent<Transform>().Position.x += 0.25f;
            }
        }
        copied.emplace(static_cast<u32>(source.GetHandle()), copy);
    }
    for (const Entity& source : subtree) {
        if (source == root) {
            continue;
        }
        const auto childIt = copied.find(static_cast<u32>(source.GetHandle()));
        if (childIt == copied.end()) {
            continue;
        }
        const Entity sourceParent = scene.GetParent(source);
        const auto parentIt = copied.find(static_cast<u32>(sourceParent.GetHandle()));
        if (parentIt != copied.end()) {
            scene.SetParent(childIt->second, parentIt->second);
        } else if (!sourceParent.IsValid()) {
            scene.SetParent(childIt->second, newRoot);
        }
    }
    if (parent.IsValid() && newRoot.IsValid()) {
        scene.SetParent(newRoot, parent);
    }
    return newRoot;
}

Entity Prefab::PasteFromString(Scene& scene, const std::string& text,
                               Entity parent) {
    if (text.empty()) {
        return {};
    }
    json rootJson;
    try {
        rootJson = json::parse(text);
    } catch (const json::exception&) {
        return {};
    }
    if (!rootJson.contains("prefabRoot") || !rootJson["prefabRoot"].is_string()) {
        return {};
    }
    const UUID rootID = UUID::FromString(rootJson["prefabRoot"].get<std::string>());
    Scene temp;
    SceneSerializer serializer(temp);
    if (!serializer.DeserializeFromString(text)) {
        return {};
    }
    Entity rootSource = temp.GetEntityByUUID(rootID);
    if (!rootSource.IsValid()) {
        return {};
    }

    std::unordered_map<u32, Entity> created;
    for (auto [handle, tag] : temp.GetRegistry().view<Tag>().each()) {
        Entity source{handle, &temp};
        const UUID newID = UUID::Generate();
        Entity createdEntity = scene.CreateEntityWithUUID(newID, tag.Name);
        CopyComponents(source, createdEntity, false);
        created.emplace(static_cast<u32>(handle), createdEntity);
    }
    for (auto [handle, tag] : temp.GetRegistry().view<Tag>().each()) {
        (void)tag;
        Entity source{handle, &temp};
        if (source == rootSource) {
            continue;
        }
        const Entity sourceParent = temp.GetParent(source);
        if (!sourceParent.IsValid()) {
            continue;
        }
        const auto childIt = created.find(static_cast<u32>(handle));
        const auto parentIt = created.find(static_cast<u32>(sourceParent.GetHandle()));
        if (childIt != created.end() && parentIt != created.end()) {
            scene.SetParent(childIt->second, parentIt->second);
        }
    }
    const auto rootIt = created.find(static_cast<u32>(rootSource.GetHandle()));
    if (rootIt == created.end()) {
        return {};
    }
    Entity newRoot = rootIt->second;
    if (parent.IsValid() && parent.GetScene() == &scene) {
        scene.SetParent(newRoot, parent);
    }
    if (newRoot.HasComponent<Transform>()) {
        newRoot.GetComponent<Transform>().Position.x += 0.25f;
    }
    return newRoot;
}

Entity Prefab::ReloadInstance(Scene& scene, Entity instanceRoot) {
    if (!instanceRoot.IsValid() || instanceRoot.GetScene() != &scene ||
        !instanceRoot.HasComponent<PrefabInstance>()) {
        return instanceRoot;
    }
    const std::string prefabPath = instanceRoot.GetComponent<PrefabInstance>().PrefabPath;
    if (prefabPath.empty()) {
        return instanceRoot;
    }

    glm::vec3 savedPosition{0.0f};
    bool hasTransform = false;
    if (instanceRoot.HasComponent<Transform>()) {
        savedPosition = instanceRoot.GetComponent<Transform>().Position;
        hasTransform = true;
    }
    const Entity savedParent = scene.GetParent(instanceRoot);

    DestroySubtree(scene, instanceRoot);

    Entity newRoot = Instantiate(scene, prefabPath, hasTransform ? &savedPosition : nullptr);
    if (!newRoot.IsValid()) {
        ENGINE_APP_WARN("Failed to reload prefab '{}'", prefabPath);
        return {};
    }
    if (savedParent.IsValid()) {
        scene.SetParent(newRoot, savedParent);
    }
    return newRoot;
}

} // namespace engine
