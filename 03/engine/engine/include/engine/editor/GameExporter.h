#pragma once

#include <engine/Types.h>

#include <string>
#include <vector>

namespace engine {

class Scene;

struct ExportOptions {
    std::string OutputDir;
    std::string RuntimeExecutable; // 留空時自動找執行檔目錄下的 Runtime(.exe)
    std::string Title = "Game";
};

struct ExportResult {
    bool Success = false;
    std::string Message;
    std::vector<std::string> Files;
    u32 AssetCount = 0;
    std::string ScenePath;
    std::string RuntimePath;
};

// 將目前 Scene 與所需資產匯出成可獨立執行的遊戲資料夾:
//   <OutputDir>/Runtime(.exe)、scene.json、assets/、export-info.json
// 匯出後的 Runtime 不開編輯器,直接以 scene.json 執行遊戲。
class GameExporter {
public:
    static std::vector<std::string> CollectAssetPaths(const Scene& scene);
    static ExportResult Export(const Scene& scene, const ExportOptions& options);
};

} // namespace engine
