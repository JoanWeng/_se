#include <engine/editor/AssetPathField.h>

#include <engine/FileSystem.h>
#include <engine/editor/AssetBrowserPanel.h>
#include <engine/resource/ResourceManager.h>
#include <engine/renderer/Texture2D.h>

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace engine {

namespace {

namespace fs = std::filesystem;

struct BrowserState {
    bool active = false;
    bool openRequested = false;
    ImGuiID owner = 0;
    AssetPathKind kind = AssetPathKind::Any;
    std::string browseDir;
    std::string rootDir;
    char pathBuffer[512]{};
    std::string selected;
    std::vector<std::string> folders;
    std::vector<std::string> files;
    std::string status;
};

BrowserState s_State;

std::string NormalizeSlashes(std::string value) {
    std::replace(value.begin(), value.end(), '\\', '/');
    return value;
}

std::string LowerExtension(const std::string& path) {
    std::string extension = fs::path(path).extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

bool IsAssetKind(AssetPathKind kind) {
    return kind == AssetPathKind::Any || kind == AssetPathKind::Texture ||
           kind == AssetPathKind::Script || kind == AssetPathKind::Audio ||
           kind == AssetPathKind::Font;
}

bool IsAllowedFile(AssetPathKind kind, const std::string& path) {
    const std::string ext = LowerExtension(path);
    switch (kind) {
    case AssetPathKind::Texture:
        return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp";
    case AssetPathKind::Script:
        return ext == ".lua";
    case AssetPathKind::Audio:
        return ext == ".wav";
    case AssetPathKind::Font:
        return ext == ".ttf" || ext == ".otf";
    case AssetPathKind::Scene:
        return ext == ".json";
    case AssetPathKind::Folder:
        return false;
    case AssetPathKind::Any:
    default:
        return true;
    }
}

std::string KindTitle(AssetPathKind kind) {
    switch (kind) {
    case AssetPathKind::Texture:
        return "Browse Texture (assets/)";
    case AssetPathKind::Script:
        return "Browse Script (assets/)";
    case AssetPathKind::Audio:
        return "Browse Sound (assets/)";
    case AssetPathKind::Font:
        return "Browse Font (assets/)";
    case AssetPathKind::Scene:
        return "Browse Scene File";
    case AssetPathKind::Folder:
        return "Browse Folder";
    case AssetPathKind::Any:
    default:
        return "Browse Asset (assets/)";
    }
}

fs::path AssetsRoot() {
    const std::string root = FileSystem::GetAssetsRoot();
    std::error_code error;
    if (!root.empty()) {
        const fs::path canonical = fs::weakly_canonical(fs::path(root), error);
        if (!error) {
            return canonical;
        }
        return fs::absolute(fs::path(root), error);
    }
    const fs::path fallback = fs::current_path(error) / "assets";
    return fallback;
}

fs::path WorkingRoot() {
    std::error_code error;
    const fs::path current = fs::current_path(error);
    return error ? fs::path(".") : current;
}

fs::path ResolveForKind(AssetPathKind kind, const std::string& value) {
    if (value.empty()) {
        return {};
    }
    fs::path path(value);
    if (path.is_absolute()) {
        return path;
    }
    if (IsAssetKind(kind)) {
        return AssetsRoot() / path;
    }
    return WorkingRoot() / path;
}

fs::path StartDirectory(AssetPathKind kind, const std::string& currentValue) {
    std::error_code error;
    const fs::path resolved = ResolveForKind(kind, currentValue);
    if (!resolved.empty()) {
        fs::path probe = resolved;
        if (fs::is_regular_file(probe, error)) {
            probe = probe.parent_path();
        }
        error.clear();
        if (fs::is_directory(probe, error)) {
            return fs::weakly_canonical(probe, error);
        }
    }
    if (IsAssetKind(kind)) {
        fs::path root = AssetsRoot();
        if (fs::is_directory(root, error)) {
            return fs::weakly_canonical(root, error);
        }
        return root;
    }
    if (kind == AssetPathKind::Scene) {
        const fs::path scenes = WorkingRoot() / "scenes";
        if (fs::is_directory(scenes, error)) {
            return fs::weakly_canonical(scenes, error);
        }
    }
    return WorkingRoot();
}

std::string ToOutputPath(AssetPathKind kind, const fs::path& absolutePath) {
    std::error_code error;
    fs::path normalized = absolutePath.lexically_normal();
    const fs::path base = IsAssetKind(kind) ? AssetsRoot() : WorkingRoot();
    const fs::path relative = normalized.lexically_relative(base);
    const std::string relativeText = relative.generic_string();
    if (!relativeText.empty() && relativeText != "." &&
        relativeText.rfind("..", 0) != 0) {
        return relativeText;
    }
    return NormalizeSlashes(normalized.generic_string());
}

void RefreshList() {
    s_State.folders.clear();
    s_State.files.clear();
    s_State.status.clear();
    std::error_code error;
    const fs::directory_iterator end;
    for (fs::directory_iterator it(s_State.browseDir,
                                  fs::directory_options::skip_permission_denied, error);
         !error && it != end; it.increment(error)) {
        const fs::directory_entry& entry = *it;
        std::error_code entryError;
        const std::string name = entry.path().filename().string();
        if (name.empty()) {
            continue;
        }
        if (entry.is_directory(entryError)) {
            s_State.folders.push_back(name);
        } else if (entry.is_regular_file(entryError) &&
                   IsAllowedFile(s_State.kind, entry.path().string())) {
            s_State.files.push_back(name);
        }
    }
    if (error) {
        s_State.status = "Cannot read folder: " + error.message();
    }
    std::sort(s_State.folders.begin(), s_State.folders.end());
    std::sort(s_State.files.begin(), s_State.files.end());
}

void SetBrowseDirectory(const fs::path& directory) {
    std::error_code error;
    if (!fs::is_directory(directory, error)) {
        s_State.status = "Folder not found: " + directory.generic_string();
        return;
    }
    const fs::path canonical = fs::weakly_canonical(directory, error);
    s_State.browseDir = error ? directory.lexically_normal().generic_string()
                              : canonical.generic_string();
    std::snprintf(s_State.pathBuffer, sizeof(s_State.pathBuffer), "%s",
                  s_State.browseDir.c_str());
    s_State.selected.clear();
    RefreshList();
}

void BeginBrowse(const std::string& currentValue, AssetPathKind kind, ImGuiID owner) {
    s_State.active = true;
    s_State.openRequested = true;
    s_State.owner = owner;
    s_State.kind = kind;
    s_State.rootDir = (IsAssetKind(kind) ? AssetsRoot() : WorkingRoot()).generic_string();
    SetBrowseDirectory(StartDirectory(kind, currentValue));
    // 若目前值指向資產,先選取該檔。
    if (IsAssetKind(kind) && !currentValue.empty()) {
        const std::string normalized = NormalizeSlashes(currentValue);
        const fs::path dir = fs::path(s_State.browseDir);
        if (fs::path(normalized).parent_path().generic_string() ==
            dir.lexically_relative(AssetsRoot()).generic_string()) {
            s_State.selected = (dir / fs::path(normalized).filename()).generic_string();
        }
    }
}

std::string PayloadString(const ImGuiPayload* payload) {
    if (payload == nullptr || payload->Data == nullptr || payload->DataSize <= 0) {
        return {};
    }
    const char* data = static_cast<const char*>(payload->Data);
    std::size_t length = 0;
    while (length < static_cast<std::size_t>(payload->DataSize) && data[length] != '\0') {
        ++length;
    }
    return std::string(data, length);
}

bool DrawBrowserPopup(std::string& target) {
    bool changed = false;
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 42.0f,
                                   ImGui::GetFontSize() * 34.0f),
                             ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Browse", nullptr,
                                ImGuiWindowFlags_NoSavedSettings)) {
        return false;
    }

    const std::string title = KindTitle(s_State.kind);
    ImGui::TextUnformatted(title.c_str());
    if (IsAssetKind(s_State.kind)) {
        ImGui::SameLine();
        ImGui::TextDisabled("(also supports drag from Assets panel)");
    }

    if (ImGui::Button("Up")) {
        const fs::path parent = fs::path(s_State.browseDir).parent_path();
        if (!parent.empty()) {
            std::error_code error;
            const fs::path root = fs::weakly_canonical(fs::path(s_State.rootDir), error);
            const fs::path canonicalParent = fs::weakly_canonical(parent, error);
            if (!IsAssetKind(s_State.kind) || canonicalParent.generic_string().rfind(
                                                  root.generic_string(), 0) == 0) {
                SetBrowseDirectory(parent);
            }
        }
    }
    ImGui::SameLine();
    if (ImGui::Button(IsAssetKind(s_State.kind) ? "Assets Root" : "Project Root")) {
        SetBrowseDirectory(IsAssetKind(s_State.kind) ? AssetsRoot() : WorkingRoot());
    }
    const std::string rootText = IsAssetKind(s_State.kind) ? "assets/" : "project/";
    ImGui::SameLine();
    ImGui::TextDisabled("%s%s", rootText.c_str(),
                        ToOutputPath(s_State.kind, fs::path(s_State.browseDir)).c_str());

    const float goWidth = ImGui::CalcTextSize("Go").x + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - goWidth -
                            ImGui::GetStyle().ItemSpacing.x);
    const bool enterPath = ImGui::InputText("##BrowseDir", s_State.pathBuffer,
                                            sizeof(s_State.pathBuffer),
                                            ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Go") || enterPath) {
        fs::path candidate(s_State.pathBuffer);
        if (!candidate.is_absolute()) {
            candidate = (IsAssetKind(s_State.kind) ? AssetsRoot() : WorkingRoot()) / candidate;
        }
        SetBrowseDirectory(candidate);
    }

    const ImVec2 listSize(ImGui::GetContentRegionAvail().x,
                          ImGui::GetFontSize() * 13.0f);
    ImGui::BeginChild("##BrowserList", listSize, true);
    if (s_State.folders.empty() && s_State.files.empty()) {
        ImGui::TextDisabled("(no supported files or subfolders)");
    }
    std::string pendingDirectory;
    for (const std::string& folder : s_State.folders) {
        const std::string label = "[Dir] " + folder;
        if (ImGui::Selectable(label.c_str())) {
            pendingDirectory = (fs::path(s_State.browseDir) / folder).generic_string();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Open folder");
        }
    }
    if (pendingDirectory.empty()) {
        for (const std::string& file : s_State.files) {
            const fs::path fullPath = fs::path(s_State.browseDir) / file;
            const std::string fullText = fullPath.generic_string();
            const bool selected = fullText == s_State.selected;
            if (ImGui::Selectable(file.c_str(), selected,
                                  ImGuiSelectableFlags_AllowDoubleClick)) {
                s_State.selected = fullText;
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    target = ToOutputPath(s_State.kind, fullPath);
                    changed = true;
                    s_State.active = false;
                    ImGui::CloseCurrentPopup();
                }
            }
        }
    }
    ImGui::EndChild();
    if (!pendingDirectory.empty()) {
        SetBrowseDirectory(pendingDirectory);
    }

    if (!s_State.status.empty()) {
        ImGui::TextWrapped("%s", s_State.status.c_str());
    }

    if (s_State.kind != AssetPathKind::Folder && !s_State.selected.empty()) {
        ImGui::TextDisabled("Selected: %s",
                            ToOutputPath(s_State.kind, fs::path(s_State.selected)).c_str());
    }
    if (s_State.kind == AssetPathKind::Texture && !s_State.selected.empty() &&
        ResourceManager::IsInitialized()) {
        const std::string relative = ToOutputPath(s_State.kind, fs::path(s_State.selected));
        Handle<Texture2D> texture = ResourceManager::LoadTexture(relative);
        if (texture.IsValid() && texture->GetRendererID() != 0) {
            const float maxSize = ImGui::GetFontSize() * 5.0f;
            const float width = static_cast<float>(std::max<u32>(1, texture->GetWidth()));
            const float height = static_cast<float>(std::max<u32>(1, texture->GetHeight()));
            const float scale = std::min(maxSize / width, maxSize / height);
            ImGui::Image((ImTextureID)(intptr_t)texture->GetRendererID(),
                         ImVec2(width * scale, height * scale));
            ImGui::SameLine();
            ImGui::TextDisabled("%u x %u", texture->GetWidth(), texture->GetHeight());
        }
    }

    ImGui::Separator();
    bool confirm = false;
    if (s_State.kind == AssetPathKind::Folder) {
        confirm = ImGui::Button("Select This Folder");
    } else {
        if (s_State.selected.empty()) {
            ImGui::BeginDisabled();
        }
        confirm = ImGui::Button("Select");
        if (s_State.selected.empty()) {
            ImGui::EndDisabled();
        }
    }
    if (confirm) {
        const fs::path chosen = s_State.kind == AssetPathKind::Folder
                                    ? fs::path(s_State.browseDir)
                                    : fs::path(s_State.selected);
        target = ToOutputPath(s_State.kind, chosen);
        changed = true;
        s_State.active = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        s_State.active = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    return changed;
}

} // namespace

bool AssetPathField::Draw(const char* label, std::string& path, AssetPathKind kind,
                          const char* hint) {
    bool changed = false;
    ImGui::PushID(label);
    const ImGuiID owner = ImGui::GetID("##asset_path_field");

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine();

    const float browseWidth =
        ImGui::CalcTextSize("Browse...").x + ImGui::GetStyle().FramePadding.x * 2.0f;
    const float inputWidth = std::max(
        ImGui::GetFontSize() * 4.0f,
        ImGui::GetContentRegionAvail().x - browseWidth - ImGui::GetStyle().ItemSpacing.x);

    char buffer[512];
    std::snprintf(buffer, sizeof(buffer), "%s", path.c_str());
    ImGui::SetNextItemWidth(inputWidth);
    const bool edited = ImGui::InputTextWithHint(
        "##AssetPathValue", hint != nullptr ? hint : "drag asset or type path...",
        buffer, sizeof(buffer));
    if (edited) {
        path = buffer;
        changed = true;
    }

    const bool inputHovered = ImGui::IsItemHovered();
    bool dropAccepted = false;
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload =
                ImGui::AcceptDragDropPayload(AssetBrowserPanel::kAssetPathPayload)) {
            const std::string dropped = PayloadString(payload);
            if (!dropped.empty() &&
                (kind == AssetPathKind::Folder || IsAllowedFile(kind, dropped))) {
                path = dropped;
                changed = true;
                dropAccepted = true;
            }
        }
        ImGui::EndDragDropTarget();
    }
    if (dropAccepted) {
        std::snprintf(buffer, sizeof(buffer), "%s", path.c_str());
    }

    ImGui::SameLine();
    const bool browseClicked = ImGui::Button("Browse...");
    const bool browseHovered = ImGui::IsItemHovered();
    if (inputHovered || browseHovered) {
        ImGui::SetTooltip(
            "Drag an asset from the Assets panel here, type a path, or click Browse... to pick a file/folder.");
    }

    if (browseClicked) {
        BeginBrowse(path, kind, owner);
    }

    // 只有正在瀏覽的欄位才繪製模態視窗(popup ID 在 PushID(label) 之下)。
    if (s_State.active && s_State.owner == owner) {
        if (s_State.openRequested) {
            s_State.openRequested = false;
            ImGui::OpenPopup("Browse");
        }
        if (DrawBrowserPopup(path)) {
            changed = true;
        }
    }

    ImGui::PopID();
    return changed;
}

} // namespace engine
