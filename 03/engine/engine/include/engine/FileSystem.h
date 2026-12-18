#pragma once

#include <engine/Types.h>

#include <string>
#include <vector>

namespace engine {

class FileSystem {
public:
    // 依序嘗試 path、assets/path、../assets/path、../../assets/path。
    static std::string ResolveAssetPath(const std::string& path);

    // 讀檔失敗時回傳空字串並記錄錯誤。
    static std::string ReadTextFile(const std::string& path);
    static std::vector<u8> ReadBinaryFile(const std::string& path);

    // 直接寫入指定路徑(不做 assets 路徑解析)。
    static bool WriteTextFile(const std::string& path, const std::string& contents);

    // 目前執行檔所在目錄(供 Runtime 尋找 scene/資產與編輯器找 Runtime)。
    static std::string GetExecutableDirectory();

    // 專案資產根目錄(通常為 assets/)。找不到時回傳空字串。
    static std::string GetAssetsRoot();

    // 在 assets/ 下建立相對目錄(例如 "textures/cats"),回傳標準化相對路徑;
    // 失敗(空路徑、絕對路徑、含 ..)回傳空字串。
    static std::string CreateAssetDirectory(const std::string& relativeDir);

    // 將外部檔案複製進 <assets>/<assetSubdir>/,回傳可存進場景的相對路徑
    // (例如 textures/hero.png)。同名檔案會自動加 _1/_2 後綴,不覆蓋既有資產。
    static std::string ImportAsset(const std::string& sourcePath,
                                   const std::string& assetSubdir);

    // 刪除 assets/ 下的檔案或子資料夾(不可刪除 assets/ 頂層分類資料夾)。
    static bool DeleteAsset(const std::string& relativePath);

    // 在相同資料夾內重新命名;outNewRelative 回傳新的 assets 相對路徑。
    static bool RenameAsset(const std::string& relativePath, const std::string& newName,
                            std::string& outNewRelative);

    // 移動檔案或資料夾到另一個 assets 子資料夾;outNewRelative 回傳新相對路徑。
    static bool MoveAsset(const std::string& relativePath,
                          const std::string& targetDirRelative,
                          std::string& outNewRelative);

    // 在同一資料夾建立副本(檔名加 _copy、_copy2...);outNewRelative 回傳新路徑。
    static bool DuplicateAsset(const std::string& relativePath,
                               std::string& outNewRelative);
};

} // namespace engine
