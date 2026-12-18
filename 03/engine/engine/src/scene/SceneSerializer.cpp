#include <engine/scene/SceneSerializer.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/UUID.h>
#include <engine/resource/ResourceManager.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/systems/AnimationSystem.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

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
    std::string text;
    if (!SerializeToString(text)) {
        return false;
    }
    const bool written = FileSystem::WriteTextFile(filePath, text);
    if (!written) {
        ENGINE_CORE_ERROR("Failed to serialize scene to '{}'", filePath);
    }
    return written;
}

bool SceneSerializer::SerializeToString(std::string& outText) const {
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

        if (entity.HasComponent<Parent>()) {
            const Entity parent = m_Scene.GetParent(entity);
            if (parent.IsValid() && parent.HasComponent<ID>()) {
                entry["parent"] = parent.GetComponent<ID>().Value.ToString();
            }
        }

        if (entity.HasComponent<SpriteRenderer>()) {
            const auto& sprite = entity.GetComponent<SpriteRenderer>();
            json jsonSprite;
            jsonSprite["color"] = ToJson(sprite.Color);
            jsonSprite["tiling"] = sprite.TilingFactor;
            jsonSprite["columns"] = sprite.Columns;
            jsonSprite["rows"] = sprite.Rows;
            jsonSprite["texture"] = ResourceManager::GetTexturePath(sprite.Texture);
            entry["sprite"] = std::move(jsonSprite);
        }

        if (entity.HasComponent<Animator>()) {
            const auto& animator = entity.GetComponent<Animator>();
            json jsonAnimator;
            json clips = json::array();
            for (const AnimationClip& clip : animator.Clips) {
                json events = json::array();
                for (const AnimationEvent& event : clip.Events) {
                    events.push_back(json{{"frame", event.Frame},
                                          {"name", event.Name}});
                }
                clips.push_back(json{{"name", clip.Name},
                                     {"firstFrame", clip.FirstFrame},
                                     {"frameCount", clip.FrameCount},
                                     {"fps", clip.FramesPerSecond},
                                     {"loop", clip.Loop},
                                     {"events", std::move(events)}});
            }
            jsonAnimator["clips"] = std::move(clips);
            json transitions = json::array();
            for (const AnimationTransition& transition : animator.Transitions) {
                transitions.push_back(json{{"from", transition.FromClip},
                                           {"to", transition.ToClip},
                                           {"trigger", transition.Trigger}});
            }
            jsonAnimator["transitions"] = std::move(transitions);
            jsonAnimator["currentClip"] = animator.CurrentClip;
            jsonAnimator["currentFrame"] = animator.CurrentFrame;
            jsonAnimator["time"] = animator.Time;
            jsonAnimator["playing"] = animator.Playing;
            entry["animator"] = std::move(jsonAnimator);
        }

        if (entity.HasComponent<Tilemap>()) {
            const auto& tilemap = entity.GetComponent<Tilemap>();
            json jsonTilemap;
            jsonTilemap["width"] = tilemap.Width;
            jsonTilemap["height"] = tilemap.Height;
            jsonTilemap["tileSize"] = tilemap.TileSize;
            jsonTilemap["texture"] = tilemap.Texture.IsValid()
                                         ? ResourceManager::GetTexturePath(tilemap.Texture)
                                         : tilemap.TexturePath;
            jsonTilemap["columns"] = tilemap.Columns;
            jsonTilemap["rows"] = tilemap.Rows;
            jsonTilemap["color"] = ToJson(tilemap.Color);
            jsonTilemap["tiles"] = tilemap.Tiles;
            entry["tilemap"] = std::move(jsonTilemap);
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
            jsonCollider["trigger"] = collider.IsTrigger;
            jsonCollider["layer"] = collider.Layer;
            jsonCollider["mask"] = collider.Mask;
            entry["boxCollider2d"] = std::move(jsonCollider);
        }

        if (entity.HasComponent<CircleCollider2D>()) {
            const auto& collider = entity.GetComponent<CircleCollider2D>();
            json jsonCollider;
            jsonCollider["radius"] = collider.Radius;
            jsonCollider["offset"] = ToJson(collider.Offset);
            jsonCollider["density"] = collider.Density;
            jsonCollider["friction"] = collider.Friction;
            jsonCollider["restitution"] = collider.Restitution;
            jsonCollider["trigger"] = collider.IsTrigger;
            jsonCollider["layer"] = collider.Layer;
            jsonCollider["mask"] = collider.Mask;
            entry["circleCollider2d"] = std::move(jsonCollider);
        }

        if (entity.HasComponent<ScriptComponent>()) {
            const auto& script = entity.GetComponent<ScriptComponent>();
            json jsonScript;
            jsonScript["path"] = script.ScriptPath;
            entry["script"] = std::move(jsonScript);
        }

        if (entity.HasComponent<PrefabInstance>()) {
            entry["prefab"] = entity.GetComponent<PrefabInstance>().PrefabPath;
        }

        if (entity.HasComponent<Canvas>()) {
            const auto& canvas = entity.GetComponent<Canvas>();
            entry["canvas"] = json{{"referenceWidth", canvas.ReferenceWidth},
                                   {"referenceHeight", canvas.ReferenceHeight}};
        }

        if (entity.HasComponent<UIRect>()) {
            const auto& rect = entity.GetComponent<UIRect>();
            entry["uiRect"] = json{{"size", ToJson(rect.Size)},
                                   {"color", ToJson(rect.Color)}};
        }

        if (entity.HasComponent<TextComponent>()) {
            const auto& text = entity.GetComponent<TextComponent>();
            entry["textComponent"] = json{{"text", text.Text},
                                          {"font", text.FontPath},
                                          {"fontSize", text.FontSize},
                                          {"color", ToJson(text.Color)},
                                          {"alignment", text.Alignment}};
        }

        if (entity.HasComponent<UIButton>()) {
            const auto& button = entity.GetComponent<UIButton>();
            entry["uiButton"] = json{{"label", button.Label},
                                     {"size", ToJson(button.Size)},
                                     {"fontSize", button.FontSize},
                                     {"normalColor", ToJson(button.NormalColor)},
                                     {"hoverColor", ToJson(button.HoverColor)},
                                     {"pressedColor", ToJson(button.PressedColor)},
                                     {"textColor", ToJson(button.TextColor)},
                                     {"interactable", button.Interactable}};
        }

        if (entity.HasComponent<AudioSource>()) {
            const auto& audio = entity.GetComponent<AudioSource>();
            entry["audioSource"] = json{{"path", audio.ClipPath},
                                        {"volume", audio.Volume},
                                        {"loop", audio.Loop},
                                        {"playOnAwake", audio.PlayOnAwake}};
        }

        if (entity.HasComponent<AudioListener>()) {
            const auto& listener = entity.GetComponent<AudioListener>();
            entry["audioListener"] = json{{"primary", listener.Primary},
                                          {"volume", listener.Volume}};
        }

        entities.push_back(std::move(entry));
    }

    root["entities"] = std::move(entities);
    outText = root.dump(2);
    return true;
}

bool SceneSerializer::Deserialize(const std::string& filePath) {
    const std::string text = FileSystem::ReadTextFile(filePath);
    if (text.empty()) {
        return false;
    }
    if (!DeserializeFromString(text)) {
        ENGINE_CORE_ERROR("Failed to parse scene '{}'", filePath);
        return false;
    }
    return true;
}

bool SceneSerializer::DeserializeFromString(const std::string& text) {
    if (text.empty()) {
        return false;
    }

    json root;
    try {
        root = json::parse(text);
    } catch (const json::exception& error) {
        ENGINE_CORE_ERROR("Failed to parse scene snapshot: {}", error.what());
        return false;
    }

    if (!root.contains("entities") || !root["entities"].is_array()) {
        ENGINE_CORE_ERROR("Scene snapshot has no entities array");
        return false;
    }

    m_Scene.GetRegistry().clear();

    std::unordered_map<u64, entt::entity> entitiesByUUID;
    std::vector<std::pair<entt::entity, UUID>> pendingParents;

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
            entitiesByUUID[id.GetValue()] = entity.GetHandle();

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
                sprite.Columns = std::max(1, jsonSprite.value("columns", sprite.Columns));
                sprite.Rows = std::max(1, jsonSprite.value("rows", sprite.Rows));
                sprite.TexCoords = AnimationSystem::GetFrameUV(0, sprite.Columns, sprite.Rows);

                if (jsonSprite.contains("texture") && jsonSprite["texture"].is_string()) {
                    const std::string path = jsonSprite["texture"].get<std::string>();
                    if (!path.empty() && ResourceManager::IsInitialized()) {
                        sprite.Texture = ResourceManager::LoadTexture(path);
                    }
                }
            }

            if (entry.contains("animator")) {
                const json& jsonAnimator = entry["animator"];
                auto& animator = entity.AddComponent<Animator>();
                animator.Clips.clear();
                if (jsonAnimator.contains("clips") && jsonAnimator["clips"].is_array()) {
                    for (const json& clipJson : jsonAnimator["clips"]) {
                        AnimationClip clip;
                        clip.Name = clipJson.value("name", clip.Name);
                        clip.FirstFrame = clipJson.value("firstFrame", clip.FirstFrame);
                        clip.FrameCount = std::max(1, clipJson.value("frameCount", clip.FrameCount));
                        clip.FramesPerSecond = clipJson.value("fps", clip.FramesPerSecond);
                        clip.Loop = clipJson.value("loop", clip.Loop);
                        if (clipJson.contains("events") && clipJson["events"].is_array()) {
                            for (const json& eventJson : clipJson["events"]) {
                                AnimationEvent event;
                                event.Frame = eventJson.value("frame", event.Frame);
                                event.Name = eventJson.value("name", event.Name);
                                clip.Events.push_back(std::move(event));
                            }
                        }
                        animator.Clips.push_back(std::move(clip));
                    }
                }
                if (animator.Clips.empty()) {
                    animator.Clips.push_back(AnimationClip{});
                }
                animator.Transitions.clear();
                if (jsonAnimator.contains("transitions") &&
                    jsonAnimator["transitions"].is_array()) {
                    for (const json& transitionJson : jsonAnimator["transitions"]) {
                        AnimationTransition transition;
                        transition.FromClip = transitionJson.value("from", std::string("*"));
                        transition.ToClip = transitionJson.value("to", std::string{});
                        transition.Trigger = transitionJson.value("trigger", std::string{});
                        animator.Transitions.push_back(std::move(transition));
                    }
                }
                animator.CurrentClip = jsonAnimator.value("currentClip", animator.CurrentClip);
                animator.CurrentFrame = jsonAnimator.value("currentFrame", animator.CurrentFrame);
                animator.Time = jsonAnimator.value("time", animator.Time);
                animator.Playing = jsonAnimator.value("playing", animator.Playing);
                animator.QueuedTriggers.clear();
            }

            if (entry.contains("tilemap")) {
                const json& jsonTilemap = entry["tilemap"];
                auto& tilemap = entity.AddComponent<Tilemap>();
                tilemap.Width = std::max(1, jsonTilemap.value("width", tilemap.Width));
                tilemap.Height = std::max(1, jsonTilemap.value("height", tilemap.Height));
                tilemap.TileSize = jsonTilemap.value("tileSize", tilemap.TileSize);
                tilemap.Columns = std::max(1, jsonTilemap.value("columns", tilemap.Columns));
                tilemap.Rows = std::max(1, jsonTilemap.value("rows", tilemap.Rows));
                if (jsonTilemap.contains("color")) {
                    tilemap.Color = Vec4FromJson(jsonTilemap["color"], tilemap.Color);
                }
                if (jsonTilemap.contains("texture") && jsonTilemap["texture"].is_string()) {
                    tilemap.TexturePath = jsonTilemap["texture"].get<std::string>();
                    if (!tilemap.TexturePath.empty() && ResourceManager::IsInitialized()) {
                        tilemap.Texture = ResourceManager::LoadTexture(tilemap.TexturePath);
                    }
                }
                const int expected = tilemap.Width * tilemap.Height;
                tilemap.Tiles.assign(expected, -1);
                if (jsonTilemap.contains("tiles") && jsonTilemap["tiles"].is_array()) {
                    const auto& tiles = jsonTilemap["tiles"];
                    const int count = std::min(expected, static_cast<int>(tiles.size()));
                    for (int i = 0; i < count; ++i) {
                        if (tiles[i].is_number_integer()) {
                            tilemap.Tiles[i] = tiles[i].get<int>();
                        }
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
                collider.IsTrigger = jsonCollider.value("trigger", collider.IsTrigger);
                collider.Layer = std::clamp(jsonCollider.value("layer", collider.Layer), 1, 8);
                collider.Mask = jsonCollider.value("mask", collider.Mask);
            }

            if (entry.contains("circleCollider2d")) {
                const json& jsonCollider = entry["circleCollider2d"];
                auto& collider = entity.AddComponent<CircleCollider2D>();
                collider.Radius = jsonCollider.value("radius", collider.Radius);
                if (jsonCollider.contains("offset")) {
                    collider.Offset = Vec2FromJson(jsonCollider["offset"], collider.Offset);
                }
                collider.Density = jsonCollider.value("density", collider.Density);
                collider.Friction = jsonCollider.value("friction", collider.Friction);
                collider.Restitution =
                    jsonCollider.value("restitution", collider.Restitution);
                collider.IsTrigger = jsonCollider.value("trigger", collider.IsTrigger);
                collider.Layer = std::clamp(jsonCollider.value("layer", collider.Layer), 1, 8);
                collider.Mask = jsonCollider.value("mask", collider.Mask);
            }

            if (entry.contains("parent") && entry["parent"].is_string()) {
                const UUID parentID = UUID::FromString(entry["parent"].get<std::string>());
                if (parentID.GetValue() != 0) {
                    pendingParents.emplace_back(entity.GetHandle(), parentID);
                }
            }

            if (entry.contains("script")) {
                const json& jsonScript = entry["script"];
                auto& script = entity.AddComponent<ScriptComponent>();
                script.ScriptPath = jsonScript.value("path", std::string{});
            }

            if (entry.contains("prefab") && entry["prefab"].is_string()) {
                entity.AddComponent<PrefabInstance>().PrefabPath =
                    entry["prefab"].get<std::string>();
            }

            if (entry.contains("canvas")) {
                const json& jsonCanvas = entry["canvas"];
                auto& canvas = entity.AddComponent<Canvas>();
                canvas.ReferenceWidth =
                    std::max(1.0f, jsonCanvas.value("referenceWidth", canvas.ReferenceWidth));
                canvas.ReferenceHeight =
                    std::max(1.0f, jsonCanvas.value("referenceHeight", canvas.ReferenceHeight));
            }

            if (entry.contains("uiRect")) {
                const json& jsonRect = entry["uiRect"];
                auto& rect = entity.AddComponent<UIRect>();
                if (jsonRect.contains("size")) {
                    rect.Size = Vec2FromJson(jsonRect["size"], rect.Size);
                }
                if (jsonRect.contains("color")) {
                    rect.Color = Vec4FromJson(jsonRect["color"], rect.Color);
                }
            }

            if (entry.contains("textComponent")) {
                const json& jsonText = entry["textComponent"];
                auto& text = entity.AddComponent<TextComponent>();
                text.Text = jsonText.value("text", text.Text);
                text.FontPath = jsonText.value("font", text.FontPath);
                text.FontSize = jsonText.value("fontSize", text.FontSize);
                if (jsonText.contains("color")) {
                    text.Color = Vec4FromJson(jsonText["color"], text.Color);
                }
                text.Alignment = std::clamp(jsonText.value("alignment", text.Alignment), 0, 2);
            }

            if (entry.contains("uiButton")) {
                const json& jsonButton = entry["uiButton"];
                auto& button = entity.AddComponent<UIButton>();
                button.Label = jsonButton.value("label", button.Label);
                if (jsonButton.contains("size")) {
                    button.Size = Vec2FromJson(jsonButton["size"], button.Size);
                }
                button.FontSize = jsonButton.value("fontSize", button.FontSize);
                if (jsonButton.contains("normalColor")) {
                    button.NormalColor = Vec4FromJson(jsonButton["normalColor"], button.NormalColor);
                }
                if (jsonButton.contains("hoverColor")) {
                    button.HoverColor = Vec4FromJson(jsonButton["hoverColor"], button.HoverColor);
                }
                if (jsonButton.contains("pressedColor")) {
                    button.PressedColor = Vec4FromJson(jsonButton["pressedColor"], button.PressedColor);
                }
                if (jsonButton.contains("textColor")) {
                    button.TextColor = Vec4FromJson(jsonButton["textColor"], button.TextColor);
                }
                button.Interactable = jsonButton.value("interactable", button.Interactable);
                button.Hovered = false;
                button.Pressed = false;
                button.Clicked = false;
                button.ClickCount = 0;
            }

            if (entry.contains("audioSource")) {
                const json& jsonAudio = entry["audioSource"];
                auto& audio = entity.AddComponent<AudioSource>();
                audio.ClipPath = jsonAudio.value("path", std::string{});
                audio.Volume = jsonAudio.value("volume", audio.Volume);
                audio.Loop = jsonAudio.value("loop", audio.Loop);
                audio.PlayOnAwake = jsonAudio.value("playOnAwake", audio.PlayOnAwake);
            }

            if (entry.contains("audioListener")) {
                const json& jsonListener = entry["audioListener"];
                auto& listener = entity.AddComponent<AudioListener>();
                listener.Primary = jsonListener.value("primary", listener.Primary);
                listener.Volume = jsonListener.value("volume", listener.Volume);
            }
        }
    } catch (const json::exception& error) {
        ENGINE_CORE_ERROR("Invalid scene snapshot data: {}", error.what());
        return false;
    }

    // 父 Entity 可能出現在子 Entity 之後,因此等全部建立後再解析。
    for (const auto& [child, parentID] : pendingParents) {
        const auto found = entitiesByUUID.find(parentID.GetValue());
        if (found == entitiesByUUID.end() || found->second == child) {
            continue;
        }
        auto& parent = m_Scene.GetRegistry().emplace_or_replace<Parent>(child);
        parent.Value = parentID;
        parent.Handle = found->second;
    }

    for (auto [handle, animator, sprite] :
         m_Scene.GetRegistry().view<Animator, SpriteRenderer>().each()) {
        (void)handle;
        AnimationSystem::ApplyFrame(sprite, animator);
    }

    return true;
}

} // namespace engine
