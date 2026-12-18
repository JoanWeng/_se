#include <engine/editor/AssetBrowserPanel.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/audio/AudioEngine.h>
#include <engine/resource/ResourceManager.h>
#include <engine/renderer/Texture2D.h>

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace engine {

namespace {

namespace fs = std::filesystem;

std::string Lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::string LowerExtension(const std::string& path) {
    return Lower(fs::path(path).extension().string());
}

bool HasExtension(const std::string& path, std::initializer_list<const char*> extensions) {
    const std::string ext = LowerExtension(path);
    for (const char* candidate : extensions) {
        if (ext == candidate) {
            return true;
        }
    }
    return false;
}

bool IsImageFile(const std::string& path) {
    return HasExtension(path, {".png", ".jpg", ".jpeg", ".bmp"});
}

bool IsSupportedImportFile(const std::string& path) {
    if (IsImageFile(path) || HasExtension(path, {".wav", ".lua", ".ttf", ".otf"})) {
        return true;
    }
    return Lower(path).ends_with(".prefab.json");
}

const char* DefaultDestinationFor(const std::string& path) {
    if (IsImageFile(path)) {
        return "textures";
    }
    if (HasExtension(path, {".wav"})) {
        return "sounds";
    }
    if (HasExtension(path, {".lua"})) {
        return "scripts";
    }
    if (HasExtension(path, {".ttf", ".otf"})) {
        return "fonts";
    }
    if (Lower(path).ends_with(".prefab.json")) {
        return "prefabs";
    }
    return "textures";
}

std::string Trim(const std::string& value) {
    const auto begin = std::find_if_not(value.begin(), value.end(), [](unsigned char c) {
        return std::isspace(c) != 0;
    });
    const auto end = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char c) {
        return std::isspace(c) != 0;
    }).base();
    if (begin >= end) {
        return {};
    }
    return std::string(begin, end);
}

fs::path DefaultSourceDirectory() {
    std::error_code error;
    const char* home = std::getenv("USERPROFILE");
    if (home == nullptr || home[0] == '\0') {
        home = std::getenv("HOME");
    }
    if (home != nullptr && home[0] != '\0') {
        const fs::path homePath(home);
        for (const char* child : {"Pictures", "Desktop"}) {
            const fs::path candidate = homePath / child;
            if (fs::is_directory(candidate, error)) {
                return candidate;
            }
        }
        if (fs::is_directory(homePath, error)) {
            return homePath;
        }
    }
    const fs::path current = fs::current_path(error);
    return error ? fs::path(".") : current;
}

std::string ParentDir(const std::string& relativePath) {
    const std::string normalized = fs::path(relativePath).lexically_normal().generic_string();
    return fs::path(normalized).parent_path().generic_string();
}

bool PathMatchesOrInside(const std::string& candidate, const std::string& base) {
    return candidate == base || candidate.starts_with(base + "/");
}

} // namespace

bool AssetBrowserPanel::IsTexturePath(const std::string& path) const {
    return IsImageFile(path);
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
        const fs::path resolvedPath = fs::path(resolved);
        const fs::recursive_directory_iterator end;
        for (fs::recursive_directory_iterator it(
                 resolvedPath, fs::directory_options::skip_permission_denied, error);
             !error && it != end; it.increment(error)) {
            const fs::directory_entry& entry = *it;
            const fs::path relative = fs::relative(entry.path(), resolvedPath, error);
            if (error) {
                error.clear();
                continue;
            }
            const std::string relativeName = relative.generic_string();
            if (relativeName.empty()) {
                continue;
            }
            if (entry.is_directory(error)) {
                group.Folders.push_back(std::string(path) + "/" + relativeName);
                continue;
            }
            if (!entry.is_regular_file(error)) {
                continue;
            }
            const std::string filename = entry.path().filename().string();
            if (std::string(label) == "Prefabs" &&
                !filename.ends_with(".prefab.json")) {
                continue;
            }
            group.Files.push_back(std::string(path) + "/" + relativeName);
        }
        std::sort(group.Folders.begin(), group.Folders.end());
        std::sort(group.Files.begin(), group.Files.end());
        m_Groups.push_back(std::move(group));
    }

    m_Scanned = true;
}

void AssetBrowserPanel::SetUiScale(float scale) {
    if (scale <= 0.0f || scale == m_UiScale) {
        return;
    }
    m_UiScale = scale;
    m_Relayout = true;
}

void AssetBrowserPanel::OpenImportDialog() {
    if (m_SourceDir.empty()) {
        m_SourceDir = DefaultSourceDirectory().string();
    }
    m_DestinationsDirty = true;
    RebuildDestinationOptions();
    RefreshImportSource(m_SourceDir);
    m_SelectedSourcePath.clear();
    m_ImportStatus.clear();
    m_OpenImportRequested = true;
}

void AssetBrowserPanel::OpenNewFolderDialog() {
    m_DestinationsDirty = true;
    RebuildDestinationOptions();
    m_NewFolderName[0] = '\0';
    m_NewFolderStatus.clear();
    m_OpenNewFolderRequested = true;
}

void AssetBrowserPanel::RebuildDestinationOptions() {
    if (!m_DestinationsDirty && !m_DestinationOptions.empty()) {
        return;
    }
    m_DestinationsDirty = false;
    m_DestinationOptions.clear();
    for (const char* top : {"textures", "sounds", "scripts", "fonts", "shaders",
                            "prefabs"}) {
        m_DestinationOptions.emplace_back(top);
    }

    const std::string root = FileSystem::GetAssetsRoot();
    if (root.empty()) {
        if (std::find(m_DestinationOptions.begin(), m_DestinationOptions.end(),
                      m_Destination) == m_DestinationOptions.end()) {
            m_Destination = "textures";
        }
        return;
    }
    std::error_code error;
    for (const char* top : {"textures", "sounds", "scripts", "fonts", "shaders",
                            "prefabs"}) {
        const fs::path topPath = fs::path(root) / top;
        if (!fs::is_directory(topPath, error)) {
            continue;
        }
        const fs::recursive_directory_iterator end;
        for (fs::recursive_directory_iterator it(
                 topPath, fs::directory_options::skip_permission_denied, error);
             !error && it != end; it.increment(error)) {
            if (!it->is_directory(error)) {
                continue;
            }
            const fs::path relative = fs::relative(it->path(), fs::path(root), error);
            if (error) {
                error.clear();
                continue;
            }
            m_DestinationOptions.push_back(relative.generic_string());
        }
    }
    std::sort(m_DestinationOptions.begin(), m_DestinationOptions.end());
    m_DestinationOptions.erase(
        std::unique(m_DestinationOptions.begin(), m_DestinationOptions.end()),
        m_DestinationOptions.end());

    if (std::find(m_DestinationOptions.begin(), m_DestinationOptions.end(),
                  m_Destination) == m_DestinationOptions.end()) {
        m_Destination = "textures";
    }
}

void AssetBrowserPanel::RefreshImportSource(const std::string& directory) {
    std::error_code error;
    const fs::path path = fs::path(Trim(directory));
    if (path.empty() || !fs::is_directory(path, error)) {
        m_ImportStatus = "Folder not found: " + directory;
        return;
    }

    fs::path absolute = fs::absolute(path, error);
    if (error) {
        absolute = path;
        error.clear();
    }
    absolute = absolute.lexically_normal();

    std::vector<std::string> folders;
    std::vector<std::string> files;
    for (fs::directory_iterator it(absolute,
                                   fs::directory_options::skip_permission_denied, error),
         end;
         !error && it != end; it.increment(error)) {
        const fs::directory_entry& entry = *it;
        if (entry.is_directory(error)) {
            folders.push_back(entry.path().filename().string());
        } else if (entry.is_regular_file(error) &&
                   IsSupportedImportFile(entry.path().string())) {
            files.push_back(entry.path().filename().string());
        }
    }
    if (error) {
        m_ImportStatus = "Cannot read folder: " + absolute.string();
        return;
    }

    std::sort(folders.begin(), folders.end());
    std::sort(files.begin(), files.end());
    m_SourceDir = absolute.string();
    m_SourceFolders = std::move(folders);
    m_SourceFiles = std::move(files);
    m_SelectedSourcePath.clear();
    m_ImportStatus.clear();
    std::snprintf(m_SourcePathBuffer, sizeof(m_SourcePathBuffer), "%s",
                  m_SourceDir.c_str());
}

bool AssetBrowserPanel::CreateFolderIn(const std::string& parent,
                                       const std::string& name,
                                       std::string& outCreated) {
    const std::string trimmed = Trim(name);
    if (trimmed.empty() || trimmed.find('/') != std::string::npos ||
        trimmed.find('\\') != std::string::npos || trimmed == "." || trimmed == "..") {
        return false;
    }
    const std::string relative = parent.empty() ? trimmed : parent + "/" + trimmed;
    const std::string created = FileSystem::CreateAssetDirectory(relative);
    if (created.empty()) {
        return false;
    }
    outCreated = created;
    m_DestinationsDirty = true;
    RebuildDestinationOptions();
    m_Destination = created;
    return true;
}

bool AssetBrowserPanel::ImportSelectedAsset() {
    if (m_SelectedSourcePath.empty()) {
        m_ImportStatus = "Select a file first.";
        return false;
    }
    RebuildDestinationOptions();
    const std::string imported =
        FileSystem::ImportAsset(m_SelectedSourcePath, m_Destination);
    if (imported.empty()) {
        m_ImportStatus = "Import failed. Check Console for details.";
        return false;
    }
    m_ImportStatus = "Imported to assets/" + imported + " (available in Assets)";
    m_AssetStatus = m_ImportStatus;
    Refresh();
    m_SelectedPath = imported;
    return true;
}

void AssetBrowserPanel::DrawAssetRow(const std::string& path,
                                     const std::string& groupRoot) {
    const std::string relativeLabel =
        fs::path(path).lexically_relative(groupRoot).generic_string();
    const std::string label = relativeLabel.empty() ? path : relativeLabel;
    if (m_Search[0] != '\0' && Lower(path).find(Lower(m_Search)) == std::string::npos) {
        return;
    }
    const float thumbSize = S(22.0f);

    if (IsTexturePath(path)) {
        Handle<Texture2D> texture = GetThumbnail(path);
        const u32 rendererID = texture.IsValid() ? texture->GetRendererID() : 0;
        if (rendererID != 0) {
            ImGui::Image((ImTextureID)(intptr_t)rendererID, ImVec2(thumbSize, thumbSize));
            if (ImGui::IsItemHovered() && ImGui::BeginTooltip()) {
                const float maxSize = S(180.0f);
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

    ImGui::PushID(path.c_str());
    if (ImGui::BeginPopupContextItem("##AssetContext")) {
        m_ActionTarget = path;
        m_ActionIsFolder = false;
        if (ImGui::MenuItem("Rename...")) {
            m_OpenRenameRequested = true;
        }
        if (ImGui::MenuItem("Move to...")) {
            m_OpenMoveRequested = true;
        }
        if (ImGui::MenuItem("Duplicate")) {
            m_DuplicateRequested = true;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Delete")) {
            m_OpenDeleteRequested = true;
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();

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
    const bool filtering = m_Search[0] != '\0';
    if (filtering) {
        bool any = false;
        for (const std::string& folder : group.Folders) {
            if (Lower(folder).find(Lower(m_Search)) != std::string::npos) {
                any = true;
                break;
            }
        }
        if (!any) {
            for (const std::string& path : group.Files) {
                if (Lower(path).find(Lower(m_Search)) != std::string::npos) {
                    any = true;
                    break;
                }
            }
        }
        if (!any) {
            return;
        }
    }

    if (!ImGui::CollapsingHeader(group.Label.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    for (const std::string& folder : group.Folders) {
        const std::string label =
            fs::path(folder).lexically_relative(group.RelativePath).generic_string();
        if (filtering && Lower(folder).find(Lower(m_Search)) == std::string::npos) {
            continue;
        }
        ImGui::TextDisabled("[Dir] %s", label.c_str());
        ImGui::PushID(folder.c_str());
        ImGui::OpenPopupOnItemClick("##FolderContext", ImGuiPopupFlags_MouseButtonRight);
        if (ImGui::BeginPopup("##FolderContext")) {
            m_ActionTarget = folder;
            m_ActionIsFolder = true;
            if (ImGui::MenuItem("Rename...")) {
                m_OpenRenameRequested = true;
            }
            if (ImGui::MenuItem("Move to...")) {
                m_OpenMoveRequested = true;
            }
            if (ImGui::MenuItem("Duplicate")) {
                m_DuplicateRequested = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete")) {
                m_OpenDeleteRequested = true;
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (group.Folders.empty() && group.Files.empty()) {
        ImGui::TextDisabled("(empty)");
        return;
    }
    for (const std::string& path : group.Files) {
        DrawAssetRow(path, group.RelativePath);
    }
}

void AssetBrowserPanel::DrawPreview() {
    if (m_SelectedPath.empty()) {
        ImGui::TextDisabled("Select an asset to preview.");
        return;
    }
    const std::filesystem::path path(m_SelectedPath);
    const std::string name = path.filename().string();
    if (IsTexturePath(m_SelectedPath)) {
        Handle<Texture2D> texture = GetThumbnail(m_SelectedPath);
        if (texture.IsValid() && texture->GetRendererID() != 0) {
            const float maxSize = S(92.0f);
            const float scale = std::min(
                maxSize / static_cast<float>(std::max<u32>(1, texture->GetWidth())),
                maxSize / static_cast<float>(std::max<u32>(1, texture->GetHeight())));
            ImGui::Image((ImTextureID)(intptr_t)texture->GetRendererID(),
                         ImVec2(texture->GetWidth() * scale, texture->GetHeight() * scale));
            ImGui::SameLine();
            ImGui::BeginGroup();
            ImGui::TextWrapped("%s", m_SelectedPath.c_str());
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

void AssetBrowserPanel::DrawImportDialog() {
    if (!ImGui::BeginPopupModal("Import Asset", nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }

    const float dialogWidth = S(640.0f);
    ImGui::Text("1. Browse to a folder and select an asset");
    ImGui::TextDisabled("Supported: images (.png/.jpg/.bmp), .wav, .lua, .ttf/.otf, .prefab.json");
    if (ImGui::Button("Up")) {
        const fs::path parent = fs::path(m_SourceDir).parent_path();
        if (!parent.empty()) {
            RefreshImportSource(parent.string());
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Home")) {
        RefreshImportSource(DefaultSourceDirectory().string());
    }
    ImGui::SameLine();
    if (ImGui::Button("Project")) {
        std::error_code error;
        RefreshImportSource(fs::current_path(error).string());
    }
    std::error_code shortcutError;
    if (fs::is_directory("/mnt/c", shortcutError)) {
        ImGui::SameLine();
        if (ImGui::Button("C: Drive")) {
            RefreshImportSource("/mnt/c");
        }
    }

    ImGui::SetNextItemWidth(dialogWidth - S(70.0f));
    const bool enterPath = ImGui::InputText("##SourcePath", m_SourcePathBuffer,
                                            sizeof(m_SourcePathBuffer),
                                            ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Go") || enterPath) {
        RefreshImportSource(m_SourcePathBuffer);
    }
    ImGui::TextDisabled("Current: %s", m_SourceDir.c_str());

    ImGui::BeginChild("##SourceList", ImVec2(dialogWidth, S(230.0f)), true);
    if (m_SourceFolders.empty() && m_SourceFiles.empty()) {
        ImGui::TextDisabled("(no subfolders or supported files)");
    }
    std::string pendingDirectory;
    for (const std::string& folder : m_SourceFolders) {
        const std::string label = "[Dir] " + folder;
        if (ImGui::Selectable(label.c_str())) {
            pendingDirectory = (fs::path(m_SourceDir) / folder).string();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Open folder");
        }
    }
    if (pendingDirectory.empty()) {
        for (const std::string& file : m_SourceFiles) {
            const bool selected =
                (fs::path(m_SourceDir) / file).string() == m_SelectedSourcePath;
            if (ImGui::Selectable(file.c_str(), selected,
                                  ImGuiSelectableFlags_AllowDoubleClick)) {
                m_SelectedSourcePath = (fs::path(m_SourceDir) / file).string();
                m_Destination = DefaultDestinationFor(m_SelectedSourcePath);
                m_ImportStatus.clear();
            }
            if (ImGui::IsItemHovered() &&
                ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                m_SelectedSourcePath = (fs::path(m_SourceDir) / file).string();
                m_Destination = DefaultDestinationFor(m_SelectedSourcePath);
                ImportSelectedAsset();
            }
        }
    }
    ImGui::EndChild();
    if (!pendingDirectory.empty()) {
        RefreshImportSource(pendingDirectory);
    }

    if (m_SelectedSourcePath.empty()) {
        ImGui::TextDisabled("Selected asset: (none)");
    } else {
        ImGui::Text("Selected asset: %s",
                    fs::path(m_SelectedSourcePath).filename().string().c_str());
    }

    ImGui::Separator();
    ImGui::Text("2. Choose destination folder under assets/");
    RebuildDestinationOptions();
    if (ImGui::BeginCombo("##Destination", m_Destination.c_str())) {
        for (const std::string& option : m_DestinationOptions) {
            if (ImGui::Selectable(option.c_str(), option == m_Destination)) {
                m_Destination = option;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetNextItemWidth(S(260.0f));
    ImGui::InputTextWithHint("##NewFolderName", "New folder name",
                             m_NewFolderName, sizeof(m_NewFolderName));
    ImGui::SameLine();
    if (ImGui::Button("Create Folder")) {
        std::string created;
        if (CreateFolderIn(m_Destination, m_NewFolderName, created)) {
            m_ImportStatus = "Created assets/" + created;
            m_NewFolderName[0] = '\0';
            Refresh();
        } else {
            m_ImportStatus = "Could not create folder (empty or invalid name?)";
        }
    }
    ImGui::TextDisabled("New folder is created inside current destination.");

    ImGui::Separator();
    const bool canImport = !m_SelectedSourcePath.empty();
    if (!canImport) {
        ImGui::BeginDisabled();
    }
    if (ImGui::Button("Import")) {
        ImportSelectedAsset();
    }
    if (!canImport) {
        ImGui::EndDisabled();
    }
    ImGui::SameLine();
    if (ImGui::Button("Close")) {
        ImGui::CloseCurrentPopup();
    }
    if (!m_ImportStatus.empty()) {
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_ImportStatus.c_str());
    }
    ImGui::EndPopup();
}

void AssetBrowserPanel::DrawNewFolderDialog() {
    if (!ImGui::BeginPopupModal("New Asset Folder", nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    ImGui::Text("Create a folder under assets/ for organizing assets.");
    RebuildDestinationOptions();
    ImGui::Text("Parent folder");
    ImGui::SetNextItemWidth(S(320.0f));
    if (ImGui::BeginCombo("##NewFolderParent", m_Destination.c_str())) {
        for (const std::string& option : m_DestinationOptions) {
            if (ImGui::Selectable(option.c_str(), option == m_Destination)) {
                m_Destination = option;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Text("Folder name");
    ImGui::SetNextItemWidth(S(320.0f));
    const bool enter = ImGui::InputText("##NewFolderOnlyName", m_NewFolderName,
                                        sizeof(m_NewFolderName),
                                        ImGuiInputTextFlags_EnterReturnsTrue);
    if (ImGui::Button("Create") || enter) {
        std::string created;
        if (CreateFolderIn(m_Destination, m_NewFolderName, created)) {
            m_NewFolderStatus = "Created assets/" + created;
            m_NewFolderName[0] = '\0';
            Refresh();
        } else {
            m_NewFolderStatus = "Could not create folder (empty or invalid name?)";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Close")) {
        ImGui::CloseCurrentPopup();
    }
    if (!m_NewFolderStatus.empty()) {
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_NewFolderStatus.c_str());
    }
    ImGui::EndPopup();
}

void AssetBrowserPanel::DrawRenameDialog() {
    if (!ImGui::BeginPopupModal("Rename Asset", nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    ImGui::Text("Current: assets/%s", m_ActionTarget.c_str());
    ImGui::SetNextItemWidth(S(360.0f));
    ImGui::InputText("New name", m_RenameName, sizeof(m_RenameName));
    if (ImGui::Button("Rename")) {
        std::string newRelative;
        const std::string oldPath = m_ActionTarget;
        const bool isDir = m_ActionIsFolder;
        if (FileSystem::RenameAsset(oldPath, Trim(m_RenameName), newRelative)) {
            if (m_OnAssetMoved) {
                m_OnAssetMoved(oldPath, newRelative, isDir);
            }
            if (PathMatchesOrInside(m_SelectedPath, oldPath)) {
                const std::string suffix = m_SelectedPath.substr(oldPath.size());
                m_SelectedPath = newRelative + suffix;
            }
            m_AssetStatus = "Renamed to assets/" + newRelative;
            Refresh();
            ImGui::CloseCurrentPopup();
        } else {
            m_ActionStatus = "Rename failed (name empty or already exists).";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
    if (!m_ActionStatus.empty()) {
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_ActionStatus.c_str());
    }
    ImGui::EndPopup();
}

void AssetBrowserPanel::DrawMoveDialog() {
    if (!ImGui::BeginPopupModal("Move Asset", nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    ImGui::Text("Move assets/%s", m_ActionTarget.c_str());
    RebuildDestinationOptions();
    const std::string currentParent = ParentDir(m_ActionTarget);
    if (ImGui::BeginCombo("##MoveDestination", m_MoveDestination.c_str())) {
        for (const std::string& option : m_DestinationOptions) {
            if (option == currentParent) {
                continue;
            }
            if (m_ActionIsFolder &&
                PathMatchesOrInside(option, m_ActionTarget)) {
                continue;
            }
            if (ImGui::Selectable(option.c_str(), option == m_MoveDestination)) {
                m_MoveDestination = option;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetNextItemWidth(S(260.0f));
    ImGui::InputTextWithHint("##MoveNewFolder", "New folder name",
                             m_NewFolderInAction, sizeof(m_NewFolderInAction));
    ImGui::SameLine();
    if (ImGui::Button("Create Folder")) {
        std::string created;
        if (CreateFolderIn(currentParent, m_NewFolderInAction, created)) {
            m_MoveDestination = created;
            m_NewFolderInAction[0] = '\0';
            m_ActionStatus = "Created assets/" + created;
            Refresh();
        } else {
            m_ActionStatus = "Could not create folder.";
        }
    }
    if (ImGui::Button("Move")) {
        std::string newRelative;
        const std::string oldPath = m_ActionTarget;
        const bool isDir = m_ActionIsFolder;
        if (oldPath != m_MoveDestination &&
            FileSystem::MoveAsset(oldPath, m_MoveDestination, newRelative)) {
            if (m_OnAssetMoved) {
                m_OnAssetMoved(oldPath, newRelative, isDir);
            }
            if (PathMatchesOrInside(m_SelectedPath, oldPath)) {
                const std::string suffix = m_SelectedPath.substr(oldPath.size());
                m_SelectedPath = newRelative + suffix;
            }
            m_AssetStatus = "Moved to assets/" + newRelative;
            Refresh();
            ImGui::CloseCurrentPopup();
        } else {
            m_ActionStatus = "Move failed (target exists or is invalid).";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
    if (!m_ActionStatus.empty()) {
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_ActionStatus.c_str());
    }
    ImGui::EndPopup();
}

void AssetBrowserPanel::DrawDeleteDialog() {
    if (!ImGui::BeginPopupModal("Delete Asset", nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    ImGui::TextWrapped("Delete assets/%s?", m_ActionTarget.c_str());
    if (m_ActionIsFolder) {
        ImGui::TextDisabled("The folder and everything inside it will be removed.");
    }
    ImGui::TextDisabled("Scene references to this asset are not updated automatically.");
    if (ImGui::Button("Delete")) {
        const std::string target = m_ActionTarget;
        if (FileSystem::DeleteAsset(target)) {
            if (PathMatchesOrInside(m_SelectedPath, target)) {
                m_SelectedPath.clear();
            }
            m_AssetStatus = "Deleted assets/" + target;
            m_Thumbnails.clear();
            Refresh();
            ImGui::CloseCurrentPopup();
        } else {
            m_ActionStatus = "Delete failed. See Console for details.";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
    if (!m_ActionStatus.empty()) {
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_ActionStatus.c_str());
    }
    ImGui::EndPopup();
}

void AssetBrowserPanel::OnImGuiRender() {
    const ImGuiCond layout = m_Relayout ? ImGuiCond_Always : ImGuiCond_FirstUseEver;
    ImGui::SetNextWindowPos(ImVec2(S(910.0f), S(340.0f)), layout);
    ImGui::SetNextWindowSize(ImVec2(S(360.0f), S(170.0f)), layout);
    m_Relayout = false;
    ImGui::Begin("Assets");

    if (ImGui::Button("Refresh") || !m_Scanned) {
        Refresh();
    }
    ImGui::SameLine();
    if (ImGui::Button("Import...")) {
        OpenImportDialog();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Browse folders and import images, audio, scripts or fonts");
    }
    ImGui::SameLine();
    if (ImGui::Button("New Folder...")) {
        OpenNewFolderDialog();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Create a folder under assets/ for organizing files");
    }
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##AssetSearch", "Search assets...", m_Search,
                             sizeof(m_Search));
    if (!m_AssetStatus.empty()) {
        ImGui::TextWrapped("%s", m_AssetStatus.c_str());
    }

    ImGui::Separator();
    const float previewHeight = S(100.0f);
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

    if (m_OpenImportRequested) {
        m_OpenImportRequested = false;
        ImGui::OpenPopup("Import Asset");
    }
    if (m_OpenNewFolderRequested) {
        m_OpenNewFolderRequested = false;
        ImGui::OpenPopup("New Asset Folder");
    }
    if (m_OpenRenameRequested) {
        m_OpenRenameRequested = false;
        m_ActionStatus.clear();
        const std::string name = fs::path(m_ActionTarget).filename().string();
        std::snprintf(m_RenameName, sizeof(m_RenameName), "%s", name.c_str());
        ImGui::OpenPopup("Rename Asset");
    }
    if (m_OpenMoveRequested) {
        m_OpenMoveRequested = false;
        m_ActionStatus.clear();
        m_NewFolderInAction[0] = '\0';
        RebuildDestinationOptions();
        const std::string currentParent = ParentDir(m_ActionTarget);
        m_MoveDestination = currentParent == "textures" ? "textures" : "textures";
        if (currentParent == "textures") {
            m_MoveDestination = "sounds";
        }
        if (m_ActionIsFolder && PathMatchesOrInside(m_MoveDestination, m_ActionTarget)) {
            m_MoveDestination = "textures";
        }
        ImGui::OpenPopup("Move Asset");
    }
    if (m_OpenDeleteRequested) {
        m_OpenDeleteRequested = false;
        m_ActionStatus.clear();
        ImGui::OpenPopup("Delete Asset");
    }
    if (m_DuplicateRequested) {
        m_DuplicateRequested = false;
        std::string newRelative;
        const std::string target = m_ActionTarget;
        if (FileSystem::DuplicateAsset(target, newRelative)) {
            m_AssetStatus = "Duplicated to assets/" + newRelative;
            m_SelectedPath = newRelative;
            Refresh();
        } else {
            m_AssetStatus = "Duplicate failed (top-level assets cannot be copied).";
        }
    }
    DrawImportDialog();
    DrawNewFolderDialog();
    DrawRenameDialog();
    DrawMoveDialog();
    DrawDeleteDialog();
}

} // namespace engine
