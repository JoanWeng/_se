#include <engine/editor/SceneHierarchyPanel.h>

#include <engine/UUID.h>
#include <engine/editor/AssetBrowserPanel.h>
#include <engine/editor/EditorHistory.h>
#include <engine/editor/Prefab.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/audio/AudioEngine.h>
#include <engine/resource/ResourceManager.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>
#include <engine/scene/systems/AnimationSystem.h>
#include <engine/scene/systems/PhysicsSystem.h>

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace engine {

namespace {

std::string ToLower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool ContainsIgnoreCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) {
        return true;
    }
    return ToLower(haystack).find(ToLower(needle)) != std::string::npos;
}

constexpr float kRadToDeg = 57.29577951308232f;
constexpr float kDegToRad = 0.017453292519943295f;
constexpr const char* kEntityPayload = "ENGINE_ENTITY";

void CopyToBuffer(char* buffer, std::size_t size, const std::string& value) {
    std::snprintf(buffer, size, "%s", value.c_str());
}

} // namespace

SceneHierarchyPanel::SceneHierarchyPanel(Scene* scene) : m_Scene(scene) {}

void SceneHierarchyPanel::SetScene(Scene* scene) {
    m_Scene = scene;
    ResetInteractionState();
    ClearSelection();
}

void SceneHierarchyPanel::ClearSelection() {
    m_Selected = {};
}

std::string SceneHierarchyPanel::CaptureScene() const {
    if (!m_Scene) {
        return {};
    }
    SceneSerializer serializer(*m_Scene);
    std::string text;
    serializer.SerializeToString(text);
    return text;
}

void SceneHierarchyPanel::CommitEdit(const std::string& name, const std::string& before) {
    if (!m_Scene || before.empty()) {
        return;
    }
    std::string after = CaptureScene();
    if (after.empty() || after == before) {
        return;
    }
    if (m_History) {
        m_History->Push(name, before, after);
    }
    if (m_OnSceneModified) {
        m_OnSceneModified();
    }
}

void SceneHierarchyPanel::TrackItem(const char* name, const std::string& clickBefore) {
    if (ImGui::IsItemActivated()) {
        m_InspectorBefore = CaptureScene();
        m_InspectorEditName = name;
    }
    const bool deactivatedAfterEdit = ImGui::IsItemDeactivatedAfterEdit();
    if (ImGui::IsItemEdited() && m_InspectorBefore.empty() && !clickBefore.empty()) {
        CommitEdit(name, clickBefore);
    }
    if (deactivatedAfterEdit) {
        const std::string before =
            m_InspectorBefore.empty() ? clickBefore : m_InspectorBefore;
        CommitEdit(name, before);
        m_InspectorBefore.clear();
        m_InspectorEditName.clear();
    } else if (ImGui::IsItemDeactivated() && !deactivatedAfterEdit) {
        m_InspectorBefore.clear();
        m_InspectorEditName.clear();
    }
}

void SceneHierarchyPanel::SetSelectedEntity(Entity entity) {
    m_Selected = entity;
}

void SceneHierarchyPanel::DeleteSelected() {
    if (m_Selected.IsValid()) {
        m_DeleteRequested = m_Selected;
    }
}

void SceneHierarchyPanel::OnImGuiRender() {
    if (!m_Scene) {
        return;
    }

    if (m_Selected.IsValid() && m_Selected.GetScene() != m_Scene) {
        ClearSelection();
    }

    DrawHierarchy();
    DrawInspector();

    if (m_DeleteRequested.IsValid() && m_DeleteRequested.GetScene() == m_Scene) {
        const std::string before = CaptureScene();
        if (m_Selected == m_DeleteRequested) {
            ClearSelection();
        }
        DestroyEntityRecursive(m_DeleteRequested);
        m_DeleteRequested = {};
        CommitEdit("Delete Entity", before);
    }
}

void SceneHierarchyPanel::DestroyEntityRecursive(Entity entity) {
    if (!entity.IsValid()) {
        return;
    }

    // 先刪子 Entity,避免留下指向已銷毀父節點的 Parent 元件。
    for (const Entity child : m_Scene->GetChildren(entity)) {
        DestroyEntityRecursive(child);
    }

    auto& registry = m_Scene->GetRegistry();
    if (auto* rigidbody = registry.try_get<Rigidbody2D>(entity.GetHandle())) {
        PhysicsSystem::DestroyBody(rigidbody->RuntimeBody);
    }
    if (auto* tilemap = registry.try_get<Tilemap>(entity.GetHandle())) {
        PhysicsSystem::DestroyBody(tilemap->RuntimeBody);
    }
    if (auto* audio = registry.try_get<AudioSource>(entity.GetHandle())) {
        AudioEngine::StopSound(SoundHandle{audio->RuntimeSoundID});
    }
    m_Scene->DestroyEntity(entity);
}

void SceneHierarchyPanel::SaveEntityAsPrefab(Entity entity) {
    if (!entity.IsValid() || !entity.HasComponent<Tag>() || !entity.HasComponent<ID>()) {
        return;
    }
    std::string name = entity.GetComponent<Tag>().Name;
    for (char& c : name) {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (!std::isalnum(uc) && c != '_' && c != '-') {
            c = '_';
        }
    }
    if (name.empty()) {
        name = "Prefab";
    }
    const std::string path = "prefabs/" + name + ".prefab.json";
    if (!Prefab::SaveFromEntity(*m_Scene, entity, path)) {
        return;
    }
    if (m_OnPrefabSaved) {
        m_OnPrefabSaved();
    }
}

void SceneHierarchyPanel::DrawPrefabSection() {
    if (!m_Selected.IsValid() || !m_Selected.HasComponent<PrefabInstance>()) {
        return;
    }
    const auto& instance = m_Selected.GetComponent<PrefabInstance>();
    if (!ImGui::CollapsingHeader("Prefab Instance", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }
    ImGui::TextWrapped("Source: %s", instance.PrefabPath.c_str());
    if (ImGui::Button("Reload Prefab")) {
        const std::string before = CaptureScene();
        const Entity selected = m_Selected;
        const Entity reloaded = Prefab::ReloadInstance(*m_Scene, selected);
        if (reloaded.IsValid()) {
            m_Selected = reloaded;
            CommitEdit("Reload Prefab", before);
            if (m_OnPrefabSaved) {
                m_OnPrefabSaved();
            }
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Apply to Prefab")) {
        if (Prefab::SaveFromEntity(*m_Scene, m_Selected, instance.PrefabPath)) {
            if (m_OnPrefabSaved) {
                m_OnPrefabSaved();
            }
        }
    }
    ImGui::Separator();
}

void SceneHierarchyPanel::AddComponentMenu() {
    if (!m_Selected.IsValid()) {
        return;
    }

    if (!ImGui::BeginPopup("AddComponent")) {
        return;
    }

    auto addComponent = [this](const char* label, auto&& addFn) {
        if (!ImGui::MenuItem(label)) {
            return;
        }
        const std::string before = CaptureScene();
        addFn();
        if (!m_Selected.HasComponent<Transform>()) {
            m_Selected.AddComponent<Transform>();
        }
        CommitEdit(std::string("Add Component: ") + label, before);
    };

    bool any = false;
    if (!m_Selected.HasComponent<SpriteRenderer>()) {
        any = true;
        addComponent("SpriteRenderer", [this] { m_Selected.AddComponent<SpriteRenderer>(); });
    }
    if (!m_Selected.HasComponent<CameraComponent>()) {
        any = true;
        addComponent("CameraComponent", [this] { m_Selected.AddComponent<CameraComponent>(); });
    }
    if (!m_Selected.HasComponent<Rigidbody2D>()) {
        any = true;
        addComponent("Rigidbody2D", [this] { m_Selected.AddComponent<Rigidbody2D>(); });
    }
    if (!m_Selected.HasComponent<BoxCollider2D>()) {
        any = true;
        addComponent("BoxCollider2D", [this] { m_Selected.AddComponent<BoxCollider2D>(); });
    }
    if (!m_Selected.HasComponent<ScriptComponent>()) {
        any = true;
        addComponent("ScriptComponent", [this] { m_Selected.AddComponent<ScriptComponent>(); });
    }
    if (!m_Selected.HasComponent<Animator>()) {
        any = true;
        addComponent("Animator", [this] { m_Selected.AddComponent<Animator>(); });
    }
    if (!m_Selected.HasComponent<AudioSource>()) {
        any = true;
        addComponent("AudioSource", [this] {
            auto& audio = m_Selected.AddComponent<AudioSource>();
            audio.ClipPath = "sounds/click.wav";
        });
    }
    if (!m_Selected.HasComponent<AudioListener>()) {
        any = true;
        addComponent("AudioListener", [this] {
            m_Selected.AddComponent<AudioListener>();
        });
    }
    if (!m_Selected.HasComponent<Tilemap>()) {
        any = true;
        addComponent("Tilemap", [this] {
            auto& tilemap = m_Selected.AddComponent<Tilemap>();
            tilemap.Tiles.assign(static_cast<std::size_t>(tilemap.Width * tilemap.Height), -1);
        });
    }

    if (!any) {
        ImGui::TextDisabled("All components already added");
    }

    ImGui::EndPopup();
}

void SceneHierarchyPanel::DrawHierarchy() {
    ImGui::SetNextWindowPos(ImVec2(10.0f, 520.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(430.0f, 190.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Hierarchy");

    if (ImGui::Button("+ Add Entity")) {
        const std::string before = CaptureScene();
        Entity entity = m_Scene->CreateEntity("Entity");
        entity.AddComponent<Transform>();
        m_Selected = entity;
        CommitEdit("Add Entity", before);
    }
    ImGui::SameLine();
    ImGui::Checkbox("Background sprites", &m_ShowBackgroundSprites);

    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##Filter", "Filter entities...", m_Filter, sizeof(m_Filter));

    ImGui::BeginChild("##EntityList", ImVec2(0.0f, 0.0f), false);
    auto& registry = m_Scene->GetRegistry();
    const bool filtering = m_Filter[0] != '\0';

    for (auto [handle, tag] : registry.view<Tag>().each()) {
        if (!m_ShowBackgroundSprites && tag.Name == "Sprite") {
            continue;
        }
        if (!ContainsIgnoreCase(tag.Name, m_Filter)) {
            continue;
        }

        Entity entity{handle, m_Scene};

        if (filtering) {
            // 過濾模式以扁平清單呈現符合項目。
            DrawFlatEntityRow(entity);
            continue;
        }

        const auto* parent = registry.try_get<Parent>(handle);
        const bool hasParent = parent && parent->Handle != entt::null &&
                               registry.valid(parent->Handle) &&
                               registry.all_of<Tag>(parent->Handle);
        if (!hasParent) {
            DrawEntityNode(entity);
        }
    }

    ImGui::EndChild();
    ImGui::End();

    // 建立 Entity 會修改 Tag pool,必須等 Hierarchy 迭代結束後再執行。
    if (m_PendingChildParent.IsValid()) {
        const std::string before = CaptureScene();
        Entity child = m_Scene->CreateEntity("Entity");
        child.AddComponent<Transform>();
        m_Scene->SetParent(child, m_PendingChildParent);
        m_Selected = child;
        m_PendingChildParent = {};
        CommitEdit("Add Child Entity", before);
    }
}

void SceneHierarchyPanel::DrawEntityNode(Entity entity) {
    auto& tag = entity.GetComponent<Tag>();
    const bool hasChildren = !m_Scene->GetChildren(entity).empty();

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow |
                               ImGuiTreeNodeFlags_SpanAvailWidth |
                               ImGuiTreeNodeFlags_DefaultOpen;
    if (!hasChildren) {
        flags |= ImGuiTreeNodeFlags_Leaf;
    }
    if (entity == m_Selected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    const bool open = ImGui::TreeNodeEx(
        reinterpret_cast<void*>(static_cast<std::intptr_t>(entity.GetHandle())), flags, "%s",
        tag.Name.c_str());

    if (ImGui::IsItemClicked()) {
        m_Selected = entity;
    }

    if (ImGui::BeginDragDropSource()) {
        const u64 id = entity.GetComponent<ID>().Value.GetValue();
        ImGui::SetDragDropPayload(kEntityPayload, &id, sizeof(id));
        ImGui::Text("Reparent %s", tag.Name.c_str());
        ImGui::EndDragDropSource();
    }

    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kEntityPayload)) {
            const UUID draggedID{*static_cast<const u64*>(payload->Data)};
            Entity dragged = m_Scene->GetEntityByUUID(draggedID);
            if (dragged.IsValid() && dragged != entity) {
                const std::string before = CaptureScene();
                if (m_Scene->SetParent(dragged, entity)) {
                    CommitEdit("Reparent Entity", before);
                }
            }
        }
        ImGui::EndDragDropTarget();
    }

    DrawEntityContextMenu(entity);

    if (open) {
        for (const Entity child : m_Scene->GetChildren(entity)) {
            DrawEntityNode(child);
        }
        ImGui::TreePop();
    }
}

void SceneHierarchyPanel::DrawFlatEntityRow(Entity entity) {
    auto& tag = entity.GetComponent<Tag>();
    const std::string label =
        tag.Name + "##" + entity.GetComponent<ID>().Value.ToString();

    if (ImGui::Selectable(label.c_str(), entity == m_Selected)) {
        m_Selected = entity;
    }

    if (ImGui::BeginDragDropSource()) {
        const u64 id = entity.GetComponent<ID>().Value.GetValue();
        ImGui::SetDragDropPayload(kEntityPayload, &id, sizeof(id));
        ImGui::Text("Reparent %s", tag.Name.c_str());
        ImGui::EndDragDropSource();
    }

    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kEntityPayload)) {
            const UUID draggedID{*static_cast<const u64*>(payload->Data)};
            Entity dragged = m_Scene->GetEntityByUUID(draggedID);
            if (dragged.IsValid() && dragged != entity) {
                const std::string before = CaptureScene();
                if (m_Scene->SetParent(dragged, entity)) {
                    CommitEdit("Reparent Entity", before);
                }
            }
        }
        ImGui::EndDragDropTarget();
    }

    DrawEntityContextMenu(entity);
}

void SceneHierarchyPanel::DrawEntityContextMenu(Entity entity) {
    if (!ImGui::BeginPopupContextItem()) {
        return;
    }

    const bool hasParent = m_Scene->GetParent(entity).IsValid();

    if (ImGui::MenuItem("Add Child Entity")) {
        m_PendingChildParent = entity;
    }

    if (ImGui::MenuItem("Clear Parent", nullptr, false, hasParent)) {
        const std::string before = CaptureScene();
        m_Scene->ClearParent(entity);
        CommitEdit("Clear Parent", before);
    }

    if (ImGui::MenuItem("Save as Prefab")) {
        SaveEntityAsPrefab(entity);
    }

    ImGui::Separator();
    if (ImGui::MenuItem("Delete Entity")) {
        m_DeleteRequested = entity;
    }

    ImGui::EndPopup();
}

void SceneHierarchyPanel::DrawInspector() {
    ImGui::SetNextWindowPos(ImVec2(450.0f, 520.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(440.0f, 190.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Inspector");

    if (!m_Selected.IsValid()) {
        ImGui::TextDisabled("Select an entity in the Hierarchy.");
        ImGui::End();
        return;
    }

    // 滑鼠點擊當下先留下前狀態,供 Checkbox/Combo 這類無 active 狀態的元件 Commit。
    std::string clickBefore;
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) &&
        (ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
         ImGui::IsMouseClicked(ImGuiMouseButton_Right))) {
        clickBefore = CaptureScene();
    }

    auto& registry = m_Scene->GetRegistry();
    auto& tag = m_Selected.GetComponent<Tag>();
    if (!m_Selected.HasComponent<Transform>()) {
        const std::string before = CaptureScene();
        m_Selected.AddComponent<Transform>();
        CommitEdit("Add Component: Transform", before);
    }
    auto& transform = m_Selected.GetComponent<Transform>();

    char nameBuffer[128];
    CopyToBuffer(nameBuffer, sizeof(nameBuffer), tag.Name);
    if (ImGui::InputText("Tag", nameBuffer, sizeof(nameBuffer))) {
        tag.Name = nameBuffer;
    }
    TrackItem("Rename Entity", clickBefore);

    ImGui::Text("ID: %s", m_Selected.GetComponent<ID>().Value.ToString().c_str());

    if (Entity parent = m_Scene->GetParent(m_Selected); parent.IsValid()) {
        ImGui::SameLine();
        ImGui::Text("| Parent: %s", parent.GetComponent<Tag>().Name.c_str());
        if (ImGui::Button("Clear Parent")) {
            const std::string before = CaptureScene();
            m_Scene->ClearParent(m_Selected);
            CommitEdit("Clear Parent", before);
        }
    }

    if (ImGui::Button("Add Component")) {
        ImGui::OpenPopup("AddComponent");
    }
    AddComponentMenu();

    ImGui::SameLine();
    if (ImGui::Button("Delete Entity")) {
        m_DeleteRequested = m_Selected;
    }
    ImGui::Separator();
    DrawPrefabSection();

    if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragFloat3("Position", &transform.Position.x, 0.01f);
        TrackItem("Edit Position", clickBefore);
        float rotationDegrees = transform.Rotation * kRadToDeg;
        if (ImGui::DragFloat("Rotation (deg)", &rotationDegrees, 0.5f)) {
            transform.Rotation = rotationDegrees * kDegToRad;
        }
        TrackItem("Edit Rotation", clickBefore);
        ImGui::DragFloat2("Scale", &transform.Scale.x, 0.01f, 0.001f, 100.0f);
        TrackItem("Edit Scale", clickBefore);
    }

    if (auto* sprite = registry.try_get<SpriteRenderer>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Sprite", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::ColorEdit4("Color", &sprite->Color.x);
            TrackItem("Edit Sprite Color", clickBefore);
            ImGui::DragFloat("Tiling", &sprite->TilingFactor, 0.1f, 0.1f, 64.0f);
            TrackItem("Edit Sprite Tiling", clickBefore);
            ImGui::DragInt("Sheet columns", &sprite->Columns, 0.1f, 1, 32);
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                sprite->TexCoords =
                    AnimationSystem::GetFrameUV(0, sprite->Columns, sprite->Rows);
            }
            TrackItem("Edit Sprite Columns", clickBefore);
            ImGui::DragInt("Sheet rows", &sprite->Rows, 0.1f, 1, 32);
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                sprite->TexCoords =
                    AnimationSystem::GetFrameUV(0, sprite->Columns, sprite->Rows);
            }
            TrackItem("Edit Sprite Rows", clickBefore);

            std::string path = ResourceManager::IsInitialized()
                                   ? ResourceManager::GetTexturePath(sprite->Texture)
                                   : std::string{};
            char texturePath[256];
            CopyToBuffer(texturePath, sizeof(texturePath), path);
            if (ImGui::InputText("Texture path", texturePath, sizeof(texturePath))) {
                if (ResourceManager::IsInitialized() && texturePath[0] != '\0') {
                    sprite->Texture = ResourceManager::LoadTexture(texturePath);
                } else {
                    sprite->Texture = {};
                }
            }
            TrackItem("Edit Texture Path", clickBefore);

            ImGui::Text("Texture: %s", sprite->Texture.IsValid() ? "assigned" : "none");

            // 從 Assets 面板拖曳貼圖到這裡即可指派。
            ImGui::Button("Drop texture here");
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(
                        AssetBrowserPanel::kAssetPathPayload)) {
                    const char* dropped = static_cast<const char*>(payload->Data);
                    if (ResourceManager::IsInitialized() && dropped[0] != '\0') {
                        const std::string before = CaptureScene();
                        sprite->Texture = ResourceManager::LoadTexture(dropped);
                        CommitEdit("Assign Texture", before);
                    }
                }
                ImGui::EndDragDropTarget();
            }

            if (ImGui::Button("Remove##Sprite")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<SpriteRenderer>();
                CommitEdit("Remove Component: SpriteRenderer", before);
            }
        }
    }

    if (auto* cameraComponent =
            registry.try_get<CameraComponent>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Primary", &cameraComponent->Primary);
            TrackItem("Edit Camera Primary", clickBefore);
            if (cameraComponent->Camera) {
                auto& camera = *cameraComponent->Camera;
                glm::vec3 position = camera.GetPosition();
                if (ImGui::DragFloat3("Camera position", &position.x, 0.01f)) {
                    camera.SetPosition(position);
                }
                TrackItem("Edit Camera Position", clickBefore);
                float rotation = camera.GetRotation();
                if (ImGui::DragFloat("Camera rotation", &rotation, 0.5f)) {
                    camera.SetRotation(rotation);
                }
                TrackItem("Edit Camera Rotation", clickBefore);
                float zoom = camera.GetZoom();
                if (ImGui::DragFloat("Zoom", &zoom, 0.01f, 0.1f, 20.0f)) {
                    camera.SetZoom(zoom);
                }
                TrackItem("Edit Camera Zoom", clickBefore);
            }
            if (ImGui::Button("Remove##Camera")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<CameraComponent>();
                CommitEdit("Remove Component: CameraComponent", before);
            }
        }
    }

    if (auto* rigidbody =
            registry.try_get<Rigidbody2D>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Rigidbody2D", ImGuiTreeNodeFlags_DefaultOpen)) {
            int type = static_cast<int>(rigidbody->Type);
            const char* types[] = {"Static", "Dynamic", "Kinematic"};
            if (ImGui::Combo("Body type", &type, types, 3)) {
                rigidbody->Type = static_cast<RigidbodyType>(type);
            }
            TrackItem("Edit Rigidbody Type", clickBefore);
            ImGui::Checkbox("Fixed rotation", &rigidbody->FixedRotation);
            TrackItem("Edit Fixed Rotation", clickBefore);
            ImGui::DragFloat("Gravity scale", &rigidbody->GravityScale, 0.01f, -10.0f,
                             10.0f);
            TrackItem("Edit Gravity Scale", clickBefore);
            ImGui::Text("Runtime body: %s",
                        rigidbody->RuntimeBody ? "created" : "pending");
            if (ImGui::Button("Remove##Rigidbody2D")) {
                const std::string before = CaptureScene();
                PhysicsSystem::DestroyBody(rigidbody->RuntimeBody);
                m_Selected.RemoveComponent<Rigidbody2D>();
                CommitEdit("Remove Component: Rigidbody2D", before);
            }
        }
    }

    if (auto* script = registry.try_get<ScriptComponent>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Script", ImGuiTreeNodeFlags_DefaultOpen)) {
            char scriptPath[256];
            CopyToBuffer(scriptPath, sizeof(scriptPath), script->ScriptPath);
            if (ImGui::InputText("Path", scriptPath, sizeof(scriptPath))) {
                script->ScriptPath = scriptPath;
                script->Started = false;
            }
            TrackItem("Edit Script Path", clickBefore);
            ImGui::Text("State: %s", script->Started ? "running" : "pending");
            if (ImGui::Button("Remove##Script")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<ScriptComponent>();
                CommitEdit("Remove Component: ScriptComponent", before);
            }
        }
    }

    if (auto* audio = registry.try_get<AudioSource>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("AudioSource", ImGuiTreeNodeFlags_DefaultOpen)) {
            char clipPath[256];
            CopyToBuffer(clipPath, sizeof(clipPath), audio->ClipPath);
            if (ImGui::InputText("Clip path", clipPath, sizeof(clipPath))) {
                audio->ClipPath = clipPath;
            }
            TrackItem("Edit Audio Clip Path", clickBefore);
            ImGui::DragFloat("Volume", &audio->Volume, 0.01f, 0.0f, 4.0f);
            TrackItem("Edit Audio Volume", clickBefore);
            ImGui::Checkbox("Loop", &audio->Loop);
            TrackItem("Edit Audio Loop", clickBefore);
            ImGui::Checkbox("Play on awake", &audio->PlayOnAwake);
            TrackItem("Edit Audio Play On Awake", clickBefore);
            ImGui::Text("State: %s | runtime id: %u",
                        audio->Started ? "playing" : "idle", audio->RuntimeSoundID);
            if (ImGui::Button("Preview Sound")) {
                if (AudioEngine::IsInitialized()) {
                    AudioEngine::PlaySound(audio->ClipPath, audio->Volume, false);
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Remove##AudioSource")) {
                const std::string before = CaptureScene();
                AudioEngine::StopSound(SoundHandle{audio->RuntimeSoundID});
                m_Selected.RemoveComponent<AudioSource>();
                CommitEdit("Remove Component: AudioSource", before);
            }
        }
    }

    if (auto* listener = registry.try_get<AudioListener>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("AudioListener", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Primary listener", &listener->Primary);
            TrackItem("Edit Audio Listener Primary", clickBefore);
            ImGui::DragFloat("Listener volume", &listener->Volume, 0.01f, 0.0f, 1.0f);
            TrackItem("Edit Audio Listener Volume", clickBefore);
            if (ImGui::Button("Remove##AudioListener")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<AudioListener>();
                CommitEdit("Remove Component: AudioListener", before);
            }
        }
    }

    if (auto* animator = registry.try_get<Animator>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Animator", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Text("Clips: %zu | current: %d", animator->Clips.size(),
                        animator->CurrentClip);
            ImGui::Text("Frame: %d | %s", animator->CurrentFrame,
                        animator->Playing ? "playing" : "paused");
            ImGui::TextDisabled("Edit clips in Tools > Animation tab.");
            if (ImGui::Button("Remove##Animator")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<Animator>();
                CommitEdit("Remove Component: Animator", before);
            }
        }
    }

    if (auto* tilemap = registry.try_get<Tilemap>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Tilemap", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Text("Map: %d x %d | tile %.2f", tilemap->Width, tilemap->Height,
                        tilemap->TileSize);
            ImGui::Text("Atlas: %d x %d", tilemap->Columns, tilemap->Rows);
            ImGui::TextDisabled("Paint tiles in Tools > Tilemap tab.");
            if (ImGui::Button("Remove##Tilemap")) {
                const std::string before = CaptureScene();
                PhysicsSystem::DestroyBody(tilemap->RuntimeBody);
                m_Selected.RemoveComponent<Tilemap>();
                CommitEdit("Remove Component: Tilemap", before);
            }
        }
    }

    if (auto* collider = registry.try_get<BoxCollider2D>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("BoxCollider2D", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::DragFloat2("Size", &collider->Size.x, 0.01f, 0.001f, 100.0f);
            TrackItem("Edit Collider Size", clickBefore);
            ImGui::DragFloat2("Offset", &collider->Offset.x, 0.01f);
            TrackItem("Edit Collider Offset", clickBefore);
            ImGui::DragFloat("Density", &collider->Density, 0.01f, 0.0f, 100.0f);
            TrackItem("Edit Collider Density", clickBefore);
            ImGui::DragFloat("Friction", &collider->Friction, 0.01f, 0.0f, 1.0f);
            TrackItem("Edit Collider Friction", clickBefore);
            ImGui::DragFloat("Restitution", &collider->Restitution, 0.01f, 0.0f, 1.0f);
            TrackItem("Edit Collider Restitution", clickBefore);
            ImGui::Checkbox("Is Trigger", &collider->IsTrigger);
            TrackItem("Edit Collider Is Trigger", clickBefore);
            if (collider->IsTrigger) {
                ImGui::TextDisabled("Trigger: no physical blocking; Lua gets OnTrigger*.");
            }
            if (ImGui::Button("Remove##BoxCollider2D")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<BoxCollider2D>();
                CommitEdit("Remove Component: BoxCollider2D", before);
            }
        }
    }

    ImGui::End();
}

} // namespace engine
