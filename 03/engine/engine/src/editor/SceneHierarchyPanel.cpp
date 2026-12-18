#include <engine/editor/SceneHierarchyPanel.h>

#include <engine/UUID.h>
#include <engine/editor/AssetBrowserPanel.h>
#include <engine/editor/AssetPathField.h>
#include <engine/editor/EditorHistory.h>
#include <engine/editor/Prefab.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/audio/AudioEngine.h>
#include <engine/resource/ResourceManager.h>
#include <engine/renderer/Texture2D.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>
#include <engine/scene/systems/AnimationSystem.h>
#include <engine/scene/systems/AudioSystem.h>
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

void SceneHierarchyPanel::SetUiScale(float scale) {
    if (scale <= 0.0f || scale == m_UiScale) {
        return;
    }
    m_UiScale = scale;
    m_Relayout = true;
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

void SceneHierarchyPanel::DuplicateSelected() {
    if (m_Selected.IsValid()) {
        DuplicateEntity(m_Selected);
    }
}

void SceneHierarchyPanel::CopySelected() {
    if (!m_Selected.IsValid() || !m_Scene) {
        return;
    }
    std::string text;
    if (Prefab::CopyToString(*m_Scene, m_Selected, text)) {
        m_ClipboardText = std::move(text);
        ENGINE_CORE_INFO("Copied entity '{}'",
                         m_Selected.HasComponent<Tag>()
                             ? m_Selected.GetComponent<Tag>().Name
                             : std::string{"Entity"});
    }
}

void SceneHierarchyPanel::PasteClipboard() {
    if (!m_Scene || m_ClipboardText.empty()) {
        return;
    }
    Entity parent{};
    if (m_Selected.IsValid() && m_Selected.GetScene() == m_Scene) {
        // 貼上為選取 Entity 的子節點;若只想貼到頂層,先取消選取。
        parent = m_Selected;
    }
    PasteInto(parent);
}

void SceneHierarchyPanel::PasteInto(Entity parent) {
    if (!m_Scene || m_ClipboardText.empty()) {
        return;
    }
    const std::string before = CaptureScene();
    Entity pasted = Prefab::PasteFromString(*m_Scene, m_ClipboardText,
                                            parent.IsValid() ? parent : Entity{});
    if (!pasted.IsValid()) {
        return;
    }
    m_Selected = pasted;
    CommitEdit("Paste Entity", before);
    ENGINE_CORE_INFO("Pasted entity '{}'",
                     pasted.HasComponent<Tag>() ? pasted.GetComponent<Tag>().Name
                                                : std::string{"Entity"});
}

void SceneHierarchyPanel::DuplicateEntity(Entity entity) {
    if (!entity.IsValid() || !m_Scene || entity.GetScene() != m_Scene) {
        return;
    }
    const std::string before = CaptureScene();
    Entity copy = Prefab::Duplicate(*m_Scene, entity);
    if (!copy.IsValid()) {
        return;
    }
    m_Selected = copy;
    CommitEdit("Duplicate Entity", before);
    ENGINE_CORE_INFO("Duplicated entity '{}'", entity.HasComponent<Tag>()
                                                   ? entity.GetComponent<Tag>().Name
                                                   : std::string{"Entity"});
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
    m_Relayout = false;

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
    if (!m_Selected.HasComponent<CircleCollider2D>()) {
        any = true;
        addComponent("CircleCollider2D", [this] {
            m_Selected.AddComponent<CircleCollider2D>();
        });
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
    if (!m_Selected.HasComponent<Canvas>()) {
        any = true;
        addComponent("Canvas", [this] { m_Selected.AddComponent<Canvas>(); });
    }
    if (!m_Selected.HasComponent<UIRect>()) {
        any = true;
        addComponent("UIRect", [this] { m_Selected.AddComponent<UIRect>(); });
    }
    if (!m_Selected.HasComponent<TextComponent>()) {
        any = true;
        addComponent("TextComponent", [this] {
            m_Selected.AddComponent<TextComponent>();
        });
    }
    if (!m_Selected.HasComponent<UIButton>()) {
        any = true;
        addComponent("UIButton", [this] { m_Selected.AddComponent<UIButton>(); });
    }

    if (!any) {
        ImGui::TextDisabled("All components already added");
    }

    ImGui::EndPopup();
}

void SceneHierarchyPanel::DrawHierarchy() {
    const ImGuiCond layout = m_Relayout ? ImGuiCond_Always : ImGuiCond_FirstUseEver;
    ImGui::SetNextWindowPos(ImVec2(10.0f * m_UiScale, 520.0f * m_UiScale), layout);
    ImGui::SetNextWindowSize(ImVec2(430.0f * m_UiScale, 190.0f * m_UiScale), layout);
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

    if (ImGui::MenuItem("Copy", "Ctrl+C")) {
        m_Selected = entity;
        CopySelected();
    }
    if (ImGui::MenuItem("Paste as Child", "Ctrl+V", false,
                        !m_ClipboardText.empty())) {
        PasteInto(entity);
    }
    if (ImGui::MenuItem("Duplicate", "Ctrl+D")) {
        DuplicateEntity(entity);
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
    const ImGuiCond layout = m_Relayout ? ImGuiCond_Always : ImGuiCond_FirstUseEver;
    ImGui::SetNextWindowPos(ImVec2(450.0f * m_UiScale, 520.0f * m_UiScale), layout);
    ImGui::SetNextWindowSize(ImVec2(440.0f * m_UiScale, 190.0f * m_UiScale), layout);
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
            const std::string textureBefore = CaptureScene();
            if (AssetPathField::Draw("Texture path", path, AssetPathKind::Texture)) {
                if (ResourceManager::IsInitialized() && !path.empty()) {
                    sprite->Texture = ResourceManager::LoadTexture(path);
                } else {
                    sprite->Texture = {};
                }
                CommitEdit("Assign Texture", textureBefore);
            }

            if (sprite->Texture.IsValid()) {
                const float previewMax = 120.0f * m_UiScale;
                const u32 rendererID = sprite->Texture->GetRendererID();
                const u32 texWidth = std::max<u32>(1, sprite->Texture->GetWidth());
                const u32 texHeight = std::max<u32>(1, sprite->Texture->GetHeight());
                const float previewScale =
                    std::min(previewMax / static_cast<float>(texWidth),
                             previewMax / static_cast<float>(texHeight));
                if (rendererID != 0) {
                    ImGui::Image((ImTextureID)(intptr_t)rendererID,
                                 ImVec2(texWidth * previewScale,
                                        texHeight * previewScale));
                    if (ImGui::IsItemHovered() && ImGui::BeginTooltip()) {
                        ImGui::Text("%s", path.c_str());
                        ImGui::Text("%u x %u", sprite->Texture->GetWidth(),
                                    sprite->Texture->GetHeight());
                        ImGui::EndTooltip();
                    }
                    ImGui::SameLine();
                }
                ImGui::BeginGroup();
                ImGui::TextDisabled("Source image");
                ImGui::TextWrapped("%s",
                                   std::filesystem::path(path).filename().string().c_str());
                ImGui::Text("%u x %u", sprite->Texture->GetWidth(),
                            sprite->Texture->GetHeight());
                ImGui::TextDisabled("%s", path.c_str());
                ImGui::EndGroup();
            } else {
                ImGui::TextDisabled("No image assigned.");
            }

            if (ImGui::Button("Remove##Sprite")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<SpriteRenderer>();
                CommitEdit("Remove Component: SpriteRenderer", before);
            }
        }
    }

    if (auto* animator = registry.try_get<Animator>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Animator", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (animator->Clips.empty()) {
                ImGui::TextDisabled("No clips yet.");
            } else {
                const int clipIndex = std::clamp(
                    animator->CurrentClip, 0, static_cast<int>(animator->Clips.size()) - 1);
                std::vector<const char*> clipNames;
                clipNames.reserve(animator->Clips.size());
                for (const AnimationClip& entry : animator->Clips) {
                    clipNames.push_back(entry.Name.c_str());
                }
                int selectedClip = clipIndex;
                if (ImGui::Combo("Preview clip", &selectedClip, clipNames.data(),
                                 static_cast<int>(clipNames.size()))) {
                    const std::string before = CaptureScene();
                    animator->CurrentClip = selectedClip;
                    animator->CurrentFrame =
                        animator->Clips[static_cast<std::size_t>(selectedClip)].FirstFrame;
                    animator->Time = 0.0f;
                    if (const auto* sprite = registry.try_get<SpriteRenderer>(
                            m_Selected.GetHandle())) {
                        AnimationSystem::ApplyFrame(*sprite, *animator);
                    }
                    CommitEdit("Select Preview Clip", before);
                }
                const AnimationClip& active =
                    animator->Clips[static_cast<std::size_t>(std::clamp(
                        animator->CurrentClip, 0, static_cast<int>(animator->Clips.size()) - 1))];
                ImGui::Text("Current clip: %s", active.Name.c_str());
                ImGui::TextDisabled("%d clip(s) | frames %d-%d | %.1f FPS | %s",
                                    static_cast<int>(animator->Clips.size()),
                                    active.FirstFrame,
                                    active.FirstFrame + std::max(1, active.FrameCount) - 1,
                                    active.FramesPerSecond,
                                    animator->Playing ? "playing" : "paused");
                ImGui::TextDisabled("%d event(s) | %d transition(s)",
                                    static_cast<int>(active.Events.size()),
                                    static_cast<int>(animator->Transitions.size()));
                if (ImGui::Button(animator->Playing ? "Pause##Animator" : "Play##Animator")) {
                    const std::string before = CaptureScene();
                    animator->Playing = !animator->Playing;
                    CommitEdit("Toggle Animator Preview", before);
                }
                ImGui::SameLine();
                if (ImGui::Button("< Frame##Animator")) {
                    const std::string before = CaptureScene();
                    const int first = active.FirstFrame;
                    const int last = active.FirstFrame + std::max(1, active.FrameCount) - 1;
                    animator->CurrentFrame = std::max(first, animator->CurrentFrame - 1);
                    if (animator->CurrentFrame > last) {
                        animator->CurrentFrame = last;
                    }
                    animator->Time = 0.0f;
                    if (const auto* sprite = registry.try_get<SpriteRenderer>(
                            m_Selected.GetHandle())) {
                        AnimationSystem::ApplyFrame(*sprite, *animator);
                    }
                    CommitEdit("Step Animator Frame", before);
                }
                ImGui::SameLine();
                if (ImGui::Button("Frame >##Animator")) {
                    const std::string before = CaptureScene();
                    const int first = active.FirstFrame;
                    const int last = active.FirstFrame + std::max(1, active.FrameCount) - 1;
                    animator->CurrentFrame = std::min(last, animator->CurrentFrame + 1);
                    if (animator->CurrentFrame < first) {
                        animator->CurrentFrame = first;
                    }
                    animator->Time = 0.0f;
                    if (const auto* sprite = registry.try_get<SpriteRenderer>(
                            m_Selected.GetHandle())) {
                        AnimationSystem::ApplyFrame(*sprite, *animator);
                    }
                    CommitEdit("Step Animator Frame", before);
                }
            }
            if (ImGui::Button("Open Animation Editor")) {
                if (m_OnOpenAnimationEditor) {
                    m_OnOpenAnimationEditor();
                }
            }
            ImGui::SameLine();
            ImGui::TextDisabled("Tools window > Animation tab");
            if (ImGui::Button("Remove##Animator")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<Animator>();
                CommitEdit("Remove Component: Animator", before);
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
            std::string scriptPath = script->ScriptPath;
            const std::string scriptBefore = CaptureScene();
            if (AssetPathField::Draw("Script path", scriptPath, AssetPathKind::Script)) {
                script->ScriptPath = scriptPath;
                script->Started = false;
                CommitEdit("Edit Script Path", scriptBefore);
            }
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
            std::string clipPath = audio->ClipPath;
            const std::string audioBefore = CaptureScene();
            if (AssetPathField::Draw("Clip path", clipPath, AssetPathKind::Audio)) {
                audio->ClipPath = clipPath;
                CommitEdit("Edit Audio Clip Path", audioBefore);
            }
            ImGui::DragFloat("Volume", &audio->Volume, 0.01f, 0.0f, 4.0f);
            TrackItem("Edit Audio Volume", clickBefore);
            ImGui::Checkbox("Loop", &audio->Loop);
            TrackItem("Edit Audio Loop", clickBefore);
            ImGui::Checkbox("Play on awake", &audio->PlayOnAwake);
            TrackItem("Edit Audio Play On Awake", clickBefore);
            const bool playing = AudioSystem::IsSourcePlaying(*m_Scene, m_Selected);
            ImGui::Text("State: %s | runtime id: %u",
                        playing ? "playing" : (audio->Started ? "paused/stopped" : "idle"),
                        audio->RuntimeSoundID);
            if (ImGui::Button("Preview Sound")) {
                AudioSystem::PlaySource(*m_Scene, m_Selected);
            }
            ImGui::SameLine();
            if (ImGui::Button("Stop")) {
                AudioSystem::StopSource(*m_Scene, m_Selected);
            }
            ImGui::SameLine();
            if (ImGui::Button("Remove##AudioSource")) {
                const std::string before = CaptureScene();
                AudioSystem::StopSource(*m_Scene, m_Selected);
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

    if (auto* canvas = registry.try_get<Canvas>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Canvas", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::DragFloat("Reference width", &canvas->ReferenceWidth, 1.0f, 1.0f, 8192.0f);
            TrackItem("Edit Canvas Width", clickBefore);
            ImGui::DragFloat("Reference height", &canvas->ReferenceHeight, 1.0f, 1.0f, 8192.0f);
            TrackItem("Edit Canvas Height", clickBefore);
            ImGui::TextDisabled("Children use top-left pixel positions.");
            if (ImGui::Button("Remove##Canvas")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<Canvas>();
                CommitEdit("Remove Component: Canvas", before);
            }
        }
    }

    if (auto* rect = registry.try_get<UIRect>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("UIRect", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::DragFloat2("Size", &rect->Size.x, 1.0f, 0.0f, 8192.0f);
            TrackItem("Edit UIRect Size", clickBefore);
            ImGui::ColorEdit4("Color", &rect->Color.x);
            TrackItem("Edit UIRect Color", clickBefore);
            if (ImGui::Button("Remove##UIRect")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<UIRect>();
                CommitEdit("Remove Component: UIRect", before);
            }
        }
    }

    if (auto* text = registry.try_get<TextComponent>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("TextComponent", ImGuiTreeNodeFlags_DefaultOpen)) {
            char textBuffer[512];
            CopyToBuffer(textBuffer, sizeof(textBuffer), text->Text);
            if (ImGui::InputText("Text", textBuffer, sizeof(textBuffer))) {
                text->Text = textBuffer;
            }
            TrackItem("Edit Text", clickBefore);
            std::string fontPath = text->FontPath;
            const std::string fontBefore = CaptureScene();
            if (AssetPathField::Draw("Font path", fontPath, AssetPathKind::Font)) {
                text->FontPath = fontPath;
                CommitEdit("Edit Font Path", fontBefore);
            }
            ImGui::DragFloat("Font size", &text->FontSize, 0.01f, 0.01f, 512.0f);
            TrackItem("Edit Font Size", clickBefore);
            ImGui::ColorEdit4("Text color", &text->Color.x);
            TrackItem("Edit Text Color", clickBefore);
            const char* alignments[] = {"Left", "Center", "Right"};
            int alignment = std::clamp(text->Alignment, 0, 2);
            if (ImGui::Combo("Alignment", &alignment, alignments, 3)) {
                text->Alignment = alignment;
            }
            TrackItem("Edit Text Alignment", clickBefore);
            ImGui::TextDisabled("World text uses world units; Canvas child uses pixels.");
            if (ImGui::Button("Remove##TextComponent")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<TextComponent>();
                CommitEdit("Remove Component: TextComponent", before);
            }
        }
    }

    if (auto* button = registry.try_get<UIButton>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("UIButton", ImGuiTreeNodeFlags_DefaultOpen)) {
            char label[256];
            CopyToBuffer(label, sizeof(label), button->Label);
            if (ImGui::InputText("Label", label, sizeof(label))) {
                button->Label = label;
            }
            TrackItem("Edit Button Label", clickBefore);
            ImGui::DragFloat2("Button size", &button->Size.x, 1.0f, 0.0f, 8192.0f);
            TrackItem("Edit Button Size", clickBefore);
            ImGui::DragFloat("Font size", &button->FontSize, 0.5f, 1.0f, 256.0f);
            TrackItem("Edit Button Font Size", clickBefore);
            ImGui::ColorEdit4("Normal color", &button->NormalColor.x);
            TrackItem("Edit Button Normal Color", clickBefore);
            ImGui::ColorEdit4("Hover color", &button->HoverColor.x);
            TrackItem("Edit Button Hover Color", clickBefore);
            ImGui::ColorEdit4("Pressed color", &button->PressedColor.x);
            TrackItem("Edit Button Pressed Color", clickBefore);
            ImGui::ColorEdit4("Text color", &button->TextColor.x);
            TrackItem("Edit Button Text Color", clickBefore);
            ImGui::Checkbox("Interactable", &button->Interactable);
            TrackItem("Edit Button Interactable", clickBefore);
            ImGui::Text("Runtime: %s%s | clicks: %d",
                        button->Hovered ? "hover " : "",
                        button->Pressed ? "pressed" : (button->Hovered ? "" : "idle"),
                        button->ClickCount);
            if (ImGui::Button("Remove##UIButton")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<UIButton>();
                CommitEdit("Remove Component: UIButton", before);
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
            ImGui::DragInt("Collision Layer", &collider->Layer, 0.1f, 1, 8);
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                collider->Layer = std::clamp(collider->Layer, 1, 8);
            }
            TrackItem("Edit Collider Layer", clickBefore);
            ImGui::TextDisabled("Collides with layers:");
            for (int layer = 0; layer < 8; ++layer) {
                if (layer % 4 != 0) {
                    ImGui::SameLine();
                }
                bool enabled = (collider->Mask & (1u << layer)) != 0;
                const std::string label = "L" + std::to_string(layer + 1) +
                                          "##BoxMask";
                if (ImGui::Checkbox(label.c_str(), &enabled)) {
                    if (enabled) {
                        collider->Mask |= (1u << layer);
                    } else {
                        collider->Mask &= ~(1u << layer);
                    }
                    TrackItem("Edit Collider Mask", clickBefore);
                }
            }
            if (ImGui::Button("Remove##BoxCollider2D")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<BoxCollider2D>();
                CommitEdit("Remove Component: BoxCollider2D", before);
            }
        }
    }

    if (auto* collider = registry.try_get<CircleCollider2D>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("CircleCollider2D", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::DragFloat("Radius", &collider->Radius, 0.01f, 0.001f, 100.0f);
            TrackItem("Edit Circle Radius", clickBefore);
            ImGui::DragFloat2("Offset", &collider->Offset.x, 0.01f);
            TrackItem("Edit Circle Offset", clickBefore);
            ImGui::DragFloat("Density", &collider->Density, 0.01f, 0.0f, 100.0f);
            TrackItem("Edit Circle Density", clickBefore);
            ImGui::DragFloat("Friction", &collider->Friction, 0.01f, 0.0f, 1.0f);
            TrackItem("Edit Circle Friction", clickBefore);
            ImGui::DragFloat("Restitution", &collider->Restitution, 0.01f, 0.0f, 1.0f);
            TrackItem("Edit Circle Restitution", clickBefore);
            ImGui::Checkbox("Is Trigger", &collider->IsTrigger);
            TrackItem("Edit Circle Is Trigger", clickBefore);
            ImGui::DragInt("Collision Layer", &collider->Layer, 0.1f, 1, 8);
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                collider->Layer = std::clamp(collider->Layer, 1, 8);
            }
            TrackItem("Edit Circle Layer", clickBefore);
            ImGui::TextDisabled("Collides with layers:");
            for (int layer = 0; layer < 8; ++layer) {
                if (layer % 4 != 0) {
                    ImGui::SameLine();
                }
                bool enabled = (collider->Mask & (1u << layer)) != 0;
                const std::string label = "L" + std::to_string(layer + 1) +
                                          "##CircleMask";
                if (ImGui::Checkbox(label.c_str(), &enabled)) {
                    if (enabled) {
                        collider->Mask |= (1u << layer);
                    } else {
                        collider->Mask &= ~(1u << layer);
                    }
                    TrackItem("Edit Circle Mask", clickBefore);
                }
            }
            if (ImGui::Button("Remove##CircleCollider2D")) {
                const std::string before = CaptureScene();
                m_Selected.RemoveComponent<CircleCollider2D>();
                CommitEdit("Remove Component: CircleCollider2D", before);
            }
        }
    }

    ImGui::End();
}

} // namespace engine
