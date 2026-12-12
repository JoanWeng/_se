#include <engine/scene/SceneSerializer.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/UUID.h>
#include <engine/resource/ResourceManager.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>

#include <nlohmann/json.hpp>

#include <string>

namespace engine {

namespace {

using json = nlohmann::json;

json ToJson(const glm::vec2& value) {
    return json::array({value.x, value.y});
}

json ToJson(const glm::vec3& value) {
    return json::array({value.x, value.y, value.z});
}

json ToJson(const glm::vec4& value) {
    return json::array({value.x, value.y, value.z, value.w});
}

glm::vec2 Vec2FromJson(const json& value, const glm::vec2& fallback) {
    if (!value.is_array() || value.size() != 2) {
        return fallback;
    }
    return {value[0].get<float>(), value[1].get<float>()};
}

glm::vec3 Vec3FromJson(const json& value, const glm::vec3& fallback) {
    if (!value.is_array() || value.size() != 3) {
        return fallback;
    }
    return {value[0].get<float>(), value[1].get<float>(), value[2].get<float>()};
}

glm::vec4 Vec4FromJson(const json& value, const glm::vec4& fallback) {
    if (!value.is_array() || value.size() != 4) {
        return fallback;
    }
    return {value[0].get<float>(), value[1].get<float>(), value[2].get<float>(),
            value[3].get<float>()};
}

} // namespace

SceneSerializer::SceneSerializer(Scene& scene) : m_Scene(scene) {}

bool SceneSerializer::Serialize(const std::string& filePath) const {
    json root;
    root["version"] = 1;

    json entities = json::array();

    for (auto [handle, tag] : m_Scene.GetRegistry().view<Tag>().each()) {
        Entity entity{handle, &m_Scene};

        json entry;
        entry["tag"] = tag.Name;

        if (entity.HasComponent<ID>()) {
            entry["id"] = entity.GetComponent<ID>().Value.ToString();
        }

        if (entity.HasComponent<Transform>()) {
            const auto& transform = entity.GetComponent<Transform>();
            json jsonTransform;
            jsonTransform["position"] = ToJson(transform.Position);
            jsonTransform["rotation"] = transform.Rotation;
            jsonTransform["scale"] = ToJson(transform.Scale);
            entry["transform"] = std::move(jsonTransform);
        }

        if (entity.HasComponent<SpriteRenderer>()) {
            const auto& sprite = entity.GetComponent<SpriteRenderer>();
            json jsonSprite;
            jsonSprite["color"] = ToJson(sprite.Color);
            jsonSprite["tiling"] = sprite.TilingFactor;
            jsonSprite["texture"] = ResourceManager::GetTexturePath(sprite.Texture);
            entry["sprite"] = std::move(jsonSprite);
        }

        if (entity.HasComponent<CameraComponent>()) {
            const auto& cameraComponent = entity.GetComponent<CameraComponent>();
            json jsonCamera;
            jsonCamera["primary"] = cameraComponent.Primary;

            if (cameraComponent.Camera) {
                const auto& camera = *cameraComponent.Camera;
                jsonCamera["position"] = ToJson(camera.GetPosition());
                jsonCamera["rotation"] = camera.GetRotation();
                jsonCamera["zoom"] = camera.GetZoom();
                jsonCamera["bounds"] =
                    json::array({camera.GetLeft(), camera.GetRight(),
                                 camera.GetBottom(), camera.GetTop()});
            }

            entry["camera"] = std::move(jsonCamera);
        }

        if (entity.HasComponent<Rigidbody2D>()) {
            const auto& rigidbody = entity.GetComponent<Rigidbody2D>();
            json jsonRigidbody;
            jsonRigidbody["type"] = static_cast<int>(rigidbody.Type);
            jsonRigidbody["fixedRotation"] = rigidbody.FixedRotation;
            jsonRigidbody["gravityScale"] = rigidbody.GravityScale;
            entry["rigidbody2d"] = std::move(jsonRigidbody);
        }

        if (entity.HasComponent<BoxCollider2D>()) {
            const auto& collider = entity.GetComponent<BoxCollider2D>();
            json jsonCollider;
            jsonCollider["size"] = ToJson(collider.Size);
            jsonCollider["offset"] = ToJson(collider.Offset);
            jsonCollider["density"] = collider.Density;
            jsonCollider["friction"] = collider.Friction;
            jsonCollider["restitution"] = collider.Restitution;
            entry["boxCollider2d"] = std::move(jsonCollider);
        }

        if (entity.HasComponent<ScriptComponent>()) {
            const auto& script = entity.GetComponent<ScriptComponent>();
            json jsonScript;
            jsonScript["path"] = script.ScriptPath;
            entry["script"] = std::move(jsonScript);
        }

        entities.push_back(std::move(entry));
    }

    root["entities"] = std::move(entities);

    const bool written = FileSystem::WriteTextFile(filePath, root.dump(2));
    if (!written) {
        ENGINE_CORE_ERROR("Failed to serialize scene to '{}'", filePath);
    }
    return written;
}

bool SceneSerializer::Deserialize(const std::string& filePath) {
    const std::string text = FileSystem::ReadTextFile(filePath);
    if (text.empty()) {
        return false;
    }

    json root;
    try {
        root = json::parse(text);
    } catch (const json::exception& error) {
        ENGINE_CORE_ERROR("Failed to parse scene '{}': {}", filePath, error.what());
        return false;
    }

    if (!root.contains("entities") || !root["entities"].is_array()) {
        ENGINE_CORE_ERROR("Scene '{}' has no entities array", filePath);
        return false;
    }

    m_Scene.GetRegistry().clear();

    try {
        for (const json& entry : root["entities"]) {
            if (!entry.is_object()) {
                continue;
            }

            const std::string name = entry.value("tag", std::string("Entity"));

            UUID id = UUID::Generate();
            if (entry.contains("id") && entry["id"].is_string()) {
                const UUID parsed = UUID::FromString(entry["id"].get<std::string>());
                if (parsed.GetValue() != 0) {
                    id = parsed;
                }
            }

            Entity entity = m_Scene.CreateEntityWithUUID(id, name);

            if (entry.contains("transform")) {
                const json& jsonTransform = entry["transform"];
                auto& transform = entity.AddComponent<Transform>();
                if (jsonTransform.contains("position")) {
                    transform.Position = Vec3FromJson(jsonTransform["position"], transform.Position);
                }
                transform.Rotation = jsonTransform.value("rotation", transform.Rotation);
                if (jsonTransform.contains("scale")) {
                    transform.Scale = Vec2FromJson(jsonTransform["scale"], transform.Scale);
                }
            }

            if (entry.contains("sprite")) {
                const json& jsonSprite = entry["sprite"];
                auto& sprite = entity.AddComponent<SpriteRenderer>();
                if (jsonSprite.contains("color")) {
                    sprite.Color = Vec4FromJson(jsonSprite["color"], sprite.Color);
                }
                sprite.TilingFactor = jsonSprite.value("tiling", sprite.TilingFactor);

                if (jsonSprite.contains("texture") && jsonSprite["texture"].is_string()) {
                    const std::string path = jsonSprite["texture"].get<std::string>();
                    if (!path.empty() && ResourceManager::IsInitialized()) {
                        sprite.Texture = ResourceManager::LoadTexture(path);
                    }
                }
            }

            if (entry.contains("camera")) {
                const json& jsonCamera = entry["camera"];
                auto& cameraComponent = entity.AddComponent<CameraComponent>();
                cameraComponent.Primary = jsonCamera.value("primary", true);

                auto& camera = *cameraComponent.Camera;
                if (jsonCamera.contains("bounds") && jsonCamera["bounds"].is_array() &&
                    jsonCamera["bounds"].size() == 4) {
                    const auto& bounds = jsonCamera["bounds"];
                    camera.SetProjection(bounds[0].get<float>(), bounds[1].get<float>(),
                                         bounds[2].get<float>(), bounds[3].get<float>());
                }
                if (jsonCamera.contains("position")) {
                    camera.SetPosition(Vec3FromJson(jsonCamera["position"], camera.GetPosition()));
                }
                camera.SetRotation(jsonCamera.value("rotation", camera.GetRotation()));
                camera.SetZoom(jsonCamera.value("zoom", camera.GetZoom()));
            }

            if (entry.contains("rigidbody2d")) {
                const json& jsonRigidbody = entry["rigidbody2d"];
                auto& rigidbody = entity.AddComponent<Rigidbody2D>();
                const int type = jsonRigidbody.value("type", 1);
                if (type >= static_cast<int>(RigidbodyType::Static) &&
                    type <= static_cast<int>(RigidbodyType::Kinematic)) {
                    rigidbody.Type = static_cast<RigidbodyType>(type);
                }
                rigidbody.FixedRotation =
                    jsonRigidbody.value("fixedRotation", rigidbody.FixedRotation);
                rigidbody.GravityScale =
                    jsonRigidbody.value("gravityScale", rigidbody.GravityScale);
            }

            if (entry.contains("boxCollider2d")) {
                const json& jsonCollider = entry["boxCollider2d"];
                auto& collider = entity.AddComponent<BoxCollider2D>();
                if (jsonCollider.contains("size")) {
                    collider.Size = Vec2FromJson(jsonCollider["size"], collider.Size);
                }
                if (jsonCollider.contains("offset")) {
                    collider.Offset = Vec2FromJson(jsonCollider["offset"], collider.Offset);
                }
                collider.Density = jsonCollider.value("density", collider.Density);
                collider.Friction = jsonCollider.value("friction", collider.Friction);
                collider.Restitution =
                    jsonCollider.value("restitution", collider.Restitution);
            }

            if (entry.contains("script")) {
                const json& jsonScript = entry["script"];
                auto& script = entity.AddComponent<ScriptComponent>();
                script.ScriptPath = jsonScript.value("path", std::string{});
            }
        }
    } catch (const json::exception& error) {
        ENGINE_CORE_ERROR("Invalid scene data in '{}': {}", filePath, error.what());
        return false;
    }

    return true;
}

} // namespace engine
