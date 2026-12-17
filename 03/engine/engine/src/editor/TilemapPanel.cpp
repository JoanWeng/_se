#include <engine/editor/TilemapPanel.h>

#include <engine/Log.h>
#include <engine/editor/EditorHistory.h>
#include <engine/resource/ResourceManager.h>
#include <engine/renderer/Texture2D.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/scene/systems/AnimationSystem.h>

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace engine {

namespace {

void CopyToBuffer(char* buffer, std::size_t size, const std::string& value) {
    std::snprintf(buffer, size, "%s", value.c_str());
}

ImVec2 PaletteUV(const glm::vec4& uv) {
    // ImGui 圖片原點在左上,引擎 atlas UV 在左下,因此交換 v。
    return {uv.x, 1.0f - uv.w};
}

ImVec2 PaletteUVEnd(const glm::vec4& uv) {
    return {uv.z, 1.0f - uv.y};
}

} // namespace

void TilemapPanel::SetScene(Scene* scene) {
    m_Scene = scene;
    ResetInteractionState();
}

void TilemapPanel::ResetInteractionState() {
    m_EditBefore.clear();
    m_EditName.clear();
    m_Painting = false;
    m_PaintBefore.clear();
}

std::string TilemapPanel::CaptureScene() const {
    if (!m_Scene) {
        return {};
    }
    SceneSerializer serializer(*m_Scene);
    std::string text;
    serializer.SerializeToString(text);
    return text;
}

void TilemapPanel::CommitEdit(const std::string& name, const std::string& before) {
    if (!m_Scene || before.empty()) {
        return;
    }
    const std::string after = CaptureScene();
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

void TilemapPanel::TrackItem(const char* name, const std::string& clickBefore) {
    if (ImGui::IsItemActivated()) {
        m_EditBefore = CaptureScene();
        m_EditName = name;
    }
    const bool deactivatedAfterEdit = ImGui::IsItemDeactivatedAfterEdit();
    if (ImGui::IsItemEdited() && m_EditBefore.empty() && !clickBefore.empty()) {
        CommitEdit(name, clickBefore);
    }
    if (deactivatedAfterEdit) {
        const std::string before =
            m_EditBefore.empty() ? clickBefore : m_EditBefore;
        CommitEdit(name, before);
        m_EditBefore.clear();
        m_EditName.clear();
    } else if (ImGui::IsItemDeactivated() && !deactivatedAfterEdit) {
        m_EditBefore.clear();
        m_EditName.clear();
    }
}

void TilemapPanel::DrawPalette(Tilemap& tilemap) {
    if (tilemap.Columns <= 0 || tilemap.Rows <= 0) {
        return;
    }
    const u32 rendererID = tilemap.Texture.IsValid() ? tilemap.Texture->GetRendererID() : 0;
    const int tileCount = tilemap.Columns * tilemap.Rows;
    ImGui::Text("Tile palette (%d tiles)", tileCount);
    ImGui::BeginChild("##TilePalette", ImVec2(0.0f, 92.0f), true,
                      ImGuiWindowFlags_HorizontalScrollbar);
    for (int tile = 0; tile < tileCount; ++tile) {
        ImGui::PushID(1000 + tile);
        bool clicked = false;
        if (rendererID != 0) {
            const glm::vec4 uv = AnimationSystem::GetFrameUV(tile, tilemap.Columns,
                                                              tilemap.Rows);
            clicked = ImGui::ImageButton("##tile", (ImTextureID)(intptr_t)rendererID,
                                          ImVec2(30.0f, 30.0f), PaletteUV(uv),
                                          PaletteUVEnd(uv));
        } else {
            const bool selected = tile == m_SelectedTile;
            if (selected) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.95f, 0.72f, 0.2f, 1.0f));
            }
            clicked = ImGui::Button(std::to_string(tile).c_str(), ImVec2(30.0f, 30.0f));
            if (selected) {
                ImGui::PopStyleColor();
            }
        }
        if (clicked) {
            m_SelectedTile = tile;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Tile %d%s", tile,
                              tile == m_SelectedTile ? " (selected)" : "");
        }
        if ((tile + 1) % 8 != 0 && tile + 1 < tileCount) {
            ImGui::SameLine();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::Text("Selected: %d | Left-click/drag paint, right-click erase", m_SelectedTile);
}

void TilemapPanel::DrawMap(Tilemap& tilemap) {
    const bool leftDown = ImGui::IsMouseDown(ImGuiMouseButton_Left);
    if (m_Painting && !leftDown) {
        CommitEdit("Paint Tilemap", m_PaintBefore);
        m_Painting = false;
        m_PaintBefore.clear();
    }

    const int expected = tilemap.Width * tilemap.Height;
    if (static_cast<int>(tilemap.Tiles.size()) != expected) {
        tilemap.Tiles.assign(static_cast<std::size_t>(expected), -1);
    }

    if (tilemap.Width <= 0 || tilemap.Height <= 0) {
        ImGui::TextDisabled("Invalid tilemap size.");
        return;
    }

    const u32 rendererID = tilemap.Texture.IsValid() ? tilemap.Texture->GetRendererID() : 0;
    const float cellSize = std::clamp(300.0f / static_cast<float>(std::max(tilemap.Width,
                                                                          tilemap.Height)),
                                      10.0f, 24.0f);
    ImGui::Text("Map %d x %d (%.2f per tile)", tilemap.Width, tilemap.Height,
                tilemap.TileSize);
    ImGui::BeginChild("##TileMapGrid", ImVec2(0.0f, 190.0f), true,
                      ImGuiWindowFlags_HorizontalScrollbar);
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(1.0f, 1.0f));
    for (int row = 0; row < tilemap.Height; ++row) {
        for (int column = 0; column < tilemap.Width; ++column) {
            const int index = row * tilemap.Width + column;
            ImGui::PushID(2000 + index);
            ImGui::InvisibleButton("##cell", ImVec2(cellSize, cellSize));
            const bool hovered = ImGui::IsItemHovered();
            const ImVec2 min = ImGui::GetItemRectMin();
            const ImVec2 max = ImGui::GetItemRectMax();
            const int tile = tilemap.Tiles[static_cast<std::size_t>(index)];
            drawList->AddRectFilled(min, max, IM_COL32(30, 32, 38, 255));
            if (tile >= 0 && rendererID != 0) {
                const glm::vec4 uv = AnimationSystem::GetFrameUV(tile, tilemap.Columns,
                                                                  tilemap.Rows);
                drawList->AddImage((ImTextureID)(intptr_t)rendererID, min, max,
                                   PaletteUV(uv), PaletteUVEnd(uv));
            } else if (tile >= 0) {
                const ImU32 color =
                    IM_COL32(90 + (tile * 47) % 140, 120 + (tile * 29) % 100,
                             140 + (tile * 73) % 90, 255);
                drawList->AddRectFilled(min, max, color);
            }
            drawList->AddRect(min, max, IM_COL32(70, 74, 84, 255));
            if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                const std::string before = CaptureScene();
                tilemap.Tiles[static_cast<std::size_t>(index)] = -1;
                CommitEdit("Erase Tilemap Tile", before);
            } else if (hovered && leftDown) {
                if (!m_Painting) {
                    m_PaintBefore = CaptureScene();
                    m_Painting = true;
                }
                if (tilemap.Tiles[static_cast<std::size_t>(index)] != m_SelectedTile) {
                    tilemap.Tiles[static_cast<std::size_t>(index)] = m_SelectedTile;
                }
            }
            ImGui::PopID();
            if (column + 1 < tilemap.Width) {
                ImGui::SameLine();
            }
        }
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();

    if (ImGui::Button("Clear Tiles")) {
        const std::string before = CaptureScene();
        std::fill(tilemap.Tiles.begin(), tilemap.Tiles.end(), -1);
        CommitEdit("Clear Tilemap", before);
    }
    ImGui::SameLine();
    if (ImGui::Button("Fill Selected")) {
        const std::string before = CaptureScene();
        std::fill(tilemap.Tiles.begin(), tilemap.Tiles.end(), m_SelectedTile);
        CommitEdit("Fill Tilemap", before);
    }
    ImGui::SameLine();
    ImGui::TextDisabled("Edits are undoable");
}

void TilemapPanel::DrawContents() {
    if (!m_Scene || !m_Selected.IsValid() || m_Selected.GetScene() != m_Scene) {
        ImGui::TextDisabled("Select an entity to edit a Tilemap.");
        return;
    }

    std::string clickBefore;
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        clickBefore = CaptureScene();
    }

    ImGui::BeginDisabled(!m_EditingEnabled);

    if (!m_Selected.HasComponent<Tilemap>()) {
        ImGui::TextDisabled("Entity has no Tilemap.");
        if (ImGui::Button("Add Tilemap")) {
            const std::string before = CaptureScene();
            if (!m_Selected.HasComponent<Transform>()) {
                m_Selected.AddComponent<Transform>();
            }
            auto& tilemap = m_Selected.AddComponent<Tilemap>();
            tilemap.Tiles.assign(static_cast<std::size_t>(tilemap.Width * tilemap.Height), -1);
            CommitEdit("Add Component: Tilemap", before);
        }
        ImGui::EndDisabled();
        return;
    }

    auto& tilemap = m_Selected.GetComponent<Tilemap>();
    tilemap.Columns = std::max(1, tilemap.Columns);
    tilemap.Rows = std::max(1, tilemap.Rows);

    char texturePath[256];
    CopyToBuffer(texturePath, sizeof(texturePath), tilemap.TexturePath);
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::InputText("Tilemap texture", texturePath, sizeof(texturePath))) {
        tilemap.TexturePath = texturePath;
        if (ResourceManager::IsInitialized()) {
            tilemap.Texture = tilemap.TexturePath.empty()
                                  ? Handle<Texture2D>{}
                                  : ResourceManager::LoadTexture(tilemap.TexturePath);
        }
    }
    TrackItem("Edit Tilemap Texture", clickBefore);

    ImGui::DragInt("Columns", &tilemap.Columns, 0.1f, 1, 32);
    TrackItem("Edit Tilemap Columns", clickBefore);
    ImGui::DragInt("Rows", &tilemap.Rows, 0.1f, 1, 32);
    TrackItem("Edit Tilemap Rows", clickBefore);
    ImGui::DragInt("Map width", &tilemap.Width, 0.1f, 1, 128);
    TrackItem("Edit Tilemap Width", clickBefore);
    ImGui::DragInt("Map height", &tilemap.Height, 0.1f, 1, 128);
    TrackItem("Edit Tilemap Height", clickBefore);
    ImGui::DragFloat("Tile size", &tilemap.TileSize, 0.01f, 0.01f, 10.0f);
    TrackItem("Edit Tilemap Tile Size", clickBefore);
    ImGui::ColorEdit4("Tint", &tilemap.Color.x);
    TrackItem("Edit Tilemap Tint", clickBefore);

    ImGui::Separator();
    DrawPalette(tilemap);
    ImGui::Separator();
    DrawMap(tilemap);

    ImGui::EndDisabled();
}

} // namespace engine
