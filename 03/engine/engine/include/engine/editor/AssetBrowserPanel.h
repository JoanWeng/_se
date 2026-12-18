#pragma once

#include <engine/resource/Handle.h>

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine {

class Texture2D;

// 掃描 assets/ 與 prefabs/ 目錄(含子資料夾),列出 2D 專案常用資產;
// 支援縮圖、預覽、拖曳、雙擊播放音效,以及圖片/音效/腳本/字型匯入、
// 建立資料夾、搜尋、重新命名、移動與刪除。
class AssetBrowserPanel {
public:
    void Refresh();
    void SetUiScale(float scale);
    void RequestRelayout() { m_Relayout = true; }
    void OpenImportDialog();
    void OpenNewFolderDialog();
    void OnImGuiRender();

    // 資產被重新命名或移動時通知(舊相對路徑、新相對路徑、是否為資料夾)。
    void SetOnAssetMoved(
        std::function<void(const std::string&, const std::string&, bool)> callback) {
        m_OnAssetMoved = std::move(callback);
    }

    static constexpr const char* kAssetPathPayload = "ENGINE_ASSET_PATH";

private:
    struct AssetGroup {
        std::string Label;
        std::string RelativePath;
        std::vector<std::string> Folders;
        std::vector<std::string> Files;
    };

    float S(float value) const { return value * m_UiScale; }
    void DrawGroup(AssetGroup& group);
    void DrawAssetRow(const std::string& path, const std::string& groupRoot);
    void DrawPreview();
    void DrawImportDialog();
    void DrawNewFolderDialog();
    void DrawRenameDialog();
    void DrawMoveDialog();
    void DrawDeleteDialog();
    void RefreshImportSource(const std::string& directory);
    void RebuildDestinationOptions();
    bool CreateFolderIn(const std::string& parent, const std::string& name,
                        std::string& outCreated);
    bool ImportSelectedAsset();
    bool IsTexturePath(const std::string& path) const;
    Handle<Texture2D> GetThumbnail(const std::string& path);

    std::vector<AssetGroup> m_Groups;
    std::unordered_map<std::string, Handle<Texture2D>> m_Thumbnails;
    std::string m_SelectedPath;
    bool m_Scanned = false;
    float m_UiScale = 1.0f;
    bool m_Relayout = false;
    char m_Search[128]{};
    std::string m_AssetStatus;
    std::function<void(const std::string&, const std::string&, bool)> m_OnAssetMoved;

    // Import Asset / New Folder 對話框狀態。
    bool m_OpenImportRequested = false;
    bool m_OpenNewFolderRequested = false;
    bool m_DestinationsDirty = true;
    std::string m_SourceDir;
    char m_SourcePathBuffer[512]{};
    std::vector<std::string> m_SourceFolders;
    std::vector<std::string> m_SourceFiles;
    std::string m_SelectedSourcePath;
    std::string m_ImportStatus;
    std::vector<std::string> m_DestinationOptions;
    std::string m_Destination = "textures";
    char m_NewFolderName[128]{};
    std::string m_NewFolderStatus;

    // Rename / Move / Delete 對話框狀態。
    bool m_OpenRenameRequested = false;
    bool m_OpenMoveRequested = false;
    bool m_OpenDeleteRequested = false;
    bool m_DuplicateRequested = false;
    std::string m_ActionTarget;
    bool m_ActionIsFolder = false;
    char m_RenameName[256]{};
    char m_NewFolderInAction[128]{};
    std::string m_ActionStatus;
    std::string m_MoveDestination = "textures";
};

} // namespace engine
