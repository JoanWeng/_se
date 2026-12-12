#include <engine/editor/SceneHierarchyPanel.h>

#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>
#include <engine/scene/systems/PhysicsSystem.h>

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>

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

} // namespace

SceneHierarchyPanel::SceneHierarchyPanel(Scene* scene) : m_Scene(scene) {}

void SceneHierarchyPanel::SetScene(Scene* scene) {
    m_Scene = scene;
    ClearSelection();
}

void SceneHierarchyPanel::ClearSelection() {
    m_Selected = {};
}

void SceneHierarchyPanel::SetSelectedEntity(Entity entity) {
    m_Selected = entity;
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
}

void SceneHierarchyPanel::DrawHierarchy() {
    ImGui::SetNextWindowPos(ImVec2(10.0f, 520.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(430.0f, 190.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Hierarchy");

    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##Filter", "Filter entities...", m_Filter, sizeof(m_Filter));
    ImGui::Checkbox("Show background sprites", &m_ShowBackgroundSprites);

    ImGui::BeginChild("##EntityList", ImVec2(0.0f, 0.0f), false);
    auto& registry = m_Scene->GetRegistry();

    for (auto [handle, tag] : registry.view<Tag>().each()) {
        if (!m_ShowBackgroundSprites && tag.Name == "Sprite") {
            continue;
        }
        if (!ContainsIgnoreCase(tag.Name, m_Filter)) {
            continue;
        }

        Entity entity{handle, m_Scene};
        const std::string label =
            tag.Name + "##" + entity.GetComponent<ID>().Value.ToString();
        const bool selected = m_Selected.GetHandle() == handle;
        if (ImGui::Selectable(label.c_str(), selected)) {
            m_Selected = entity;
        }
    }

    ImGui::EndChild();
    ImGui::End();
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

    auto& registry = m_Scene->GetRegistry();
    auto& tag = m_Selected.GetComponent<Tag>();
    auto& transform = m_Selected.GetComponent<Transform>();

    bool deleteRequested = false;

    char nameBuffer[128];
    std::snprintf(nameBuffer, sizeof(nameBuffer), "%s", tag.Name.c_str());
    if (ImGui::InputText("Tag", nameBuffer, sizeof(nameBuffer))) {
        tag.Name = nameBuffer;
    }

    ImGui::Text("ID: %s", m_Selected.GetComponent<ID>().Value.ToString().c_str());
    ImGui::Separator();

    if (ImGui::Button("Delete Entity")) {
        deleteRequested = true;
    }
    ImGui::Separator();

    if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragFloat3("Position", &transform.Position.x, 0.01f);
        float rotationDegrees = transform.Rotation * kRadToDeg;
        if (ImGui::DragFloat("Rotation (deg)", &rotationDegrees, 0.5f)) {
            transform.Rotation = rotationDegrees * kDegToRad;
        }
        ImGui::DragFloat2("Scale", &transform.Scale.x, 0.01f, 0.001f, 100.0f);
    }

    if (auto* sprite = registry.try_get<SpriteRenderer>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Sprite", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::ColorEdit4("Color", &sprite->Color.x);
            ImGui::DragFloat("Tiling", &sprite->TilingFactor, 0.1f, 0.1f, 64.0f);
            ImGui::Text("Texture: %s",
                        sprite->Texture.IsValid() ? "assigned" : "none");
        }
    }

    if (auto* cameraComponent =
            registry.try_get<CameraComponent>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Primary", &cameraComponent->Primary);
            if (cameraComponent->Camera) {
                auto& camera = *cameraComponent->Camera;
                glm::vec3 position = camera.GetPosition();
                if (ImGui::DragFloat3("Camera position", &position.x, 0.01f)) {
                    camera.SetPosition(position);
                }
                float rotation = camera.GetRotation();
                if (ImGui::DragFloat("Camera rotation", &rotation, 0.5f)) {
                    camera.SetRotation(rotation);
                }
                float zoom = camera.GetZoom();
                if (ImGui::DragFloat("Zoom", &zoom, 0.01f, 0.1f, 20.0f)) {
                    camera.SetZoom(zoom);
                }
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
            ImGui::Checkbox("Fixed rotation", &rigidbody->FixedRotation);
            ImGui::DragFloat("Gravity scale", &rigidbody->GravityScale, 0.01f, -10.0f,
                             10.0f);
            ImGui::Text("Runtime body: %s",
                        rigidbody->RuntimeBody ? "created" : "pending");
        }
    }

    if (auto* script = registry.try_get<ScriptComponent>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("Script", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Text("Path: %s", script->ScriptPath.c_str());
            ImGui::Text("State: %s", script->Started ? "running" : "pending");
        }
    }

    if (auto* collider = registry.try_get<BoxCollider2D>(m_Selected.GetHandle())) {
        if (ImGui::CollapsingHeader("BoxCollider2D", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::DragFloat2("Size", &collider->Size.x, 0.01f, 0.001f, 100.0f);
            ImGui::DragFloat2("Offset", &collider->Offset.x, 0.01f);
            ImGui::DragFloat("Density", &collider->Density, 0.01f, 0.0f, 100.0f);
            ImGui::DragFloat("Friction", &collider->Friction, 0.01f, 0.0f, 1.0f);
            ImGui::DragFloat("Restitution", &collider->Restitution, 0.01f, 0.0f, 1.0f);
        }
    }

    if (deleteRequested) {
        if (auto* rigidbody = registry.try_get<Rigidbody2D>(m_Selected.GetHandle())) {
            PhysicsSystem::DestroyBody(rigidbody->RuntimeBody);
        }
        m_Scene->DestroyEntity(m_Selected);
        ClearSelection();
    }

    ImGui::End();
}

} // namespace engine
