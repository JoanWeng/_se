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
};

} // namespace engine
