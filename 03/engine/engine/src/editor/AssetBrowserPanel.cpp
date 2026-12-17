#include <engine/editor/AssetBrowserPanel.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/audio/AudioEngine.h>
#include <engine/resource/ResourceManager.h>
#include <engine/renderer/Texture2D.h>

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace engine {

namespace {

bool HasExtension(const std::string& path, std::initializer_list<const char*> extensions) {
    const std::string ext = std::filesystem::path(path).extension().string();
    for (const char* candidate : extensions) {
        if (ext == candidate) {
            return true;
        }
    }
    return false;
}

} // namespace

bool AssetBrowserPanel::IsTexturePath(const std::string& path) const {
    return HasExtension(path, {".png", ".jpg", ".jpeg", ".bmp"});
}

Handle<Texture2D> AssetBrowserPanel::GetThumbnail(const std::string& path) {
    if (!ResourceManager::IsInitialized()) {
        return {};
    }
    auto found = m_Thumbnails.find(path);
    if (found != m_Thumbnails.end()) {
        return found->second;
    }
    Handle<Texture2D> texture = ResourceManager::LoadTexture(path);
    m_Thumbnails.emplace(path, texture);
    return texture;
}

void AssetBrowserPanel::Refresh() {
    m_Groups.clear();
    m_Thumbnails.clear();
    const std::pair<const char*, const char*> groups[] = {
        {"Textures", "textures"}, {"Scripts", "scripts"}, {"Sounds", "sounds"},
        {"Shaders", "shaders"},   {"Fonts", "fonts"},     {"Prefabs", "prefabs"},
    };

    for (const auto& [label, path] : groups) {
        AssetGroup group;
        group.Label = label;
        group.RelativePath = path;

        const std::string resolved = FileSystem::ResolveAssetPath(path);
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(resolved, error)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            const std::string filename = entry.path().filename().string();
            if (std::string(label) == "Prefabs" && !filename.ends_with(".prefab.json")) {
                continue;
            }
            group.Files.push_back(std::string(path) + "/" + filename);
        }
        std::sort(group.Files.begin(), group.Files.end());
        m_Groups.push_back(std::move(group));
    }

    m_Scanned = true;
}

void AssetBrowserPanel::DrawAssetRow(const std::string& path) {
    const std::string label = std::filesystem::path(path).filename().string();
    static constexpr float kThumbSize = 22.0f;

    if (IsTexturePath(path)) {
        Handle<Texture2D> texture = GetThumbnail(path);
        const u32 rendererID = texture.IsValid() ? texture->GetRendererID() : 0;
        if (rendererID != 0) {
            ImGui::Image((ImTextureID)(intptr_t)rendererID, ImVec2(kThumbSize, kThumbSize));
            if (ImGui::IsItemHovered() && ImGui::BeginTooltip()) {
                const float maxSize = 180.0f;
                const float scale = std::min(
                    maxSize / static_cast<float>(std::max<u32>(1, texture->GetWidth())),
                    maxSize / static_cast<float>(std::max<u32>(1, texture->GetHeight())));
                ImGui::Text("%s (%ux%u)", label.c_str(), texture->GetWidth(),
                            texture->GetHeight());
                ImGui::Image((ImTextureID)(intptr_t)rendererID,
                             ImVec2(texture->GetWidth() * scale, texture->GetHeight() * scale));
                ImGui::EndTooltip();
            }
            ImGui::SameLine();
        }
    } else {
        ImGui::Bullet();
        ImGui::SameLine();
    }

    if (ImGui::Selectable(label.c_str(), path == m_SelectedPath,
                          ImGuiSelectableFlags_AllowDoubleClick)) {
        m_SelectedPath = path;
    }

    if (ImGui::BeginDragDropSource()) {
        ImGui::SetDragDropPayload(kAssetPathPayload, path.c_str(),
                                  static_cast<int>(path.size() + 1));
        if (path.ends_with(".prefab.json")) {
            ImGui::Text("Instantiate %s", label.c_str());
        } else {
            ImGui::Text("Assign %s", path.c_str());
        }
        ImGui::EndDragDropSource();
    }

    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        if (path.ends_with(".wav") && AudioEngine::IsInitialized()) {
            AudioEngine::PlaySound(path, 0.65f);
            ENGINE_APP_INFO("Asset preview: {}", path);
        } else if (path.ends_with(".prefab.json")) {
            ENGINE_APP_INFO("Prefab asset: {} (drag into Scene Viewport)", path);
        } else if (path.ends_with(".lua")) {
            ENGINE_APP_INFO("Script asset: {}", path);
        } else {
            ENGINE_APP_INFO("Asset: {}", path);
        }
    }
}

void AssetBrowserPanel::DrawGroup(AssetGroup& group) {
    if (!ImGui::CollapsingHeader(group.Label.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    if (group.Files.empty()) {
        ImGui::TextDisabled("(empty)");
        return;
    }

    for (const std::string& path : group.Files) {
        DrawAssetRow(path);
    }
}

void AssetBrowserPanel::DrawPreview() {
    if (m_SelectedPath.empty()) {
        ImGui::TextDisabled("Select an asset to preview.");
        return;
    }
    std::filesystem::path path(m_SelectedPath);
    const std::string name = path.filename().string();
    if (IsTexturePath(m_SelectedPath)) {
        Handle<Texture2D> texture = GetThumbnail(m_SelectedPath);
        if (texture.IsValid() && texture->GetRendererID() != 0) {
            const float maxSize = 92.0f;
            const float scale = std::min(
                maxSize / static_cast<float>(std::max<u32>(1, texture->GetWidth())),
                maxSize / static_cast<float>(std::max<u32>(1, texture->GetHeight())));
            ImGui::Image((ImTextureID)(intptr_t)texture->GetRendererID(),
                         ImVec2(texture->GetWidth() * scale, texture->GetHeight() * scale));
            ImGui::SameLine();
            ImGui::BeginGroup();
            ImGui::TextWrapped("%s", name.c_str());
            ImGui::Text("%u x %u", texture->GetWidth(), texture->GetHeight());
            ImGui::TextDisabled("Drag onto Sprite");
            ImGui::EndGroup();
        }
    } else if (m_SelectedPath.ends_with(".wav")) {
        ImGui::TextWrapped("%s", name.c_str());
        ImGui::TextDisabled("Double-click to play sound");
    } else if (m_SelectedPath.ends_with(".prefab.json")) {
        ImGui::TextWrapped("%s", name.c_str());
        ImGui::TextDisabled("Drag into Scene Viewport to instantiate");
    } else if (m_SelectedPath.ends_with(".lua")) {
        ImGui::TextWrapped("%s", name.c_str());
        ImGui::TextDisabled("Attach via ScriptComponent");
    } else {
        ImGui::TextWrapped("%s", name.c_str());
    }
}

void AssetBrowserPanel::OnImGuiRender() {
    ImGui::SetNextWindowPos(ImVec2(910.0f, 340.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360.0f, 170.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Assets");

    if (ImGui::Button("Refresh") || !m_Scanned) {
        Refresh();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("Drag texture/prefab");

    ImGui::Separator();
    const float previewHeight = 100.0f;
    ImGui::BeginChild("##AssetList", ImVec2(0.0f, -previewHeight), false);
    for (AssetGroup& group : m_Groups) {
        DrawGroup(group);
    }
    ImGui::EndChild();
    ImGui::Separator();
    ImGui::BeginChild("##AssetPreview", ImVec2(0.0f, 0.0f), false);
    DrawPreview();
    ImGui::EndChild();
    ImGui::End();
}

} // namespace engine
