#pragma once

#include <string>

namespace engine {

// 統一的資產/檔案路徑輸入元件:
// - 可直接輸入路徑
// - 可從 Assets 面板拖曳資產到欄位(或 Browse 按鈕)指派
// - 可按 Browse... 開啟內建檔案夾瀏覽器尋找(資產限 assets/ 內,場景/資料夾可瀏覽檔案系統)
enum class AssetPathKind {
    Any,
    Texture,
    Script,
    Audio,
    Font,
    Scene,
    Folder,
};

class AssetPathField {
public:
    // 繪製 [標籤] [路徑輸入框] [Browse...],回傳 true 表示這幀路徑被修改。
    static bool Draw(const char* label, std::string& path, AssetPathKind kind,
                     const char* hint = nullptr);
};

} // namespace engine
