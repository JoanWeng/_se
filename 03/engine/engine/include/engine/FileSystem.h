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
};

} // namespace engine
