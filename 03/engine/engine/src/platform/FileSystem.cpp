#include <engine/FileSystem.h>

#include <engine/Log.h>

#include <filesystem>
#include <fstream>
#include <iterator>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__linux__)
#include <limits.h>
#include <unistd.h>
#endif

namespace engine {

namespace {

const char* const kAssetPrefixes[] = {"", "assets/", "../assets/", "../../assets/"};

} // namespace

std::string FileSystem::ResolveAssetPath(const std::string& path) {
    namespace fs = std::filesystem;

    std::error_code ec;
    for (const char* prefix : kAssetPrefixes) {
        const fs::path candidate = fs::path(prefix) / path;
        if (fs::exists(candidate, ec)) {
            return candidate.string();
        }
    }

    // 匯出後的獨立 Runtime:從執行檔所在目錄尋找 assets/(與同目錄檔案),
    // 讓遊戲資料夾可從任意工作目錄啟動。
    const std::string exeDir = GetExecutableDirectory();
    if (!exeDir.empty()) {
        for (const char* prefix : {"assets/", ""}) {
            const fs::path candidate = fs::path(exeDir) / prefix / path;
            ec.clear();
            if (fs::exists(candidate, ec)) {
                return candidate.string();
            }
        }
    }

    return path;
}

std::string FileSystem::ReadTextFile(const std::string& path) {
    const std::string resolved = ResolveAssetPath(path);
    std::ifstream file(resolved, std::ios::in | std::ios::binary);
    if (!file) {
        ENGINE_CORE_ERROR("Failed to open file '{}'", path);
        return {};
    }

    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

std::vector<u8> FileSystem::ReadBinaryFile(const std::string& path) {    const std::string resolved = ResolveAssetPath(path);
    std::ifstream file(resolved, std::ios::in | std::ios::binary | std::ios::ate);
    if (!file) {
        ENGINE_CORE_ERROR("Failed to open file '{}'", path);
        return {};
    }

    const std::streamsize size = file.tellg();
    if (size <= 0) {
        ENGINE_CORE_ERROR("File is empty '{}'", path);
        return {};
    }

    std::vector<u8> buffer(static_cast<std::size_t>(size));
    file.seekg(0, std::ios::beg);
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        ENGINE_CORE_ERROR("Failed to read file '{}'", path);
        return {};
    }

    return buffer;
}

std::string FileSystem::GetExecutableDirectory() {
    namespace fs = std::filesystem;
#if defined(_WIN32)
    wchar_t buffer[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (length > 0) {
        return fs::path(buffer).parent_path().string();
    }
#elif defined(__linux__)
    char buffer[PATH_MAX]{};
    const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length > 0) {
        buffer[length] = '\0';
        return fs::path(buffer).parent_path().string();
    }
#endif
    std::error_code error;
    const fs::path fallback = fs::current_path(error);
    return error ? std::string{} : fallback.string();
}

bool FileSystem::WriteTextFile(const std::string& path, const std::string& contents) {
    std::ofstream file(path, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!file) {
        ENGINE_CORE_ERROR("Failed to write file '{}'", path);
        return false;
    }

    file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    if (!file) {
        ENGINE_CORE_ERROR("Failed while writing file '{}'", path);
        return false;
    }

    return true;
}

} // namespace engine
