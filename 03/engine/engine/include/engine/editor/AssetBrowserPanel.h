#pragma once

#include <engine/resource/Handle.h>

#include <string>
#include <unordered_map>
#include <vector>

namespace engine {

class Texture2D;

// 掃描 assets/ 與 prefabs/ 目錄,列出 2D 專案常用資產;支援縮圖、預覽、拖曳與雙擊播放音效。
class AssetBrowserPanel {
public:
    void Refresh();
    void OnImGuiRender();

    static constexpr const char* kAssetPathPayload = "ENGINE_ASSET_PATH";

private:
    struct AssetGroup {
        std::string Label;
        std::string RelativePath;
        std::vector<std::string> Files;
    };

    void DrawGroup(AssetGroup& group);
    void DrawAssetRow(const std::string& path);
    void DrawPreview();
    bool IsTexturePath(const std::string& path) const;
    Handle<Texture2D> GetThumbnail(const std::string& path);

    std::vector<AssetGroup> m_Groups;
    std::unordered_map<std::string, Handle<Texture2D>> m_Thumbnails;
    std::string m_SelectedPath;
    bool m_Scanned = false;
};

} // namespace engine
