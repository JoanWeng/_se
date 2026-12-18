#include <engine/FileSystem.h>

#include <engine/Log.h>

#include <algorithm>
#include <cctype>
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

std::string FileSystem::GetAssetsRoot() {
    namespace fs = std::filesystem;
    const std::string shaderPath = ResolveAssetPath("shaders/quad.vert");
    if (!shaderPath.empty()) {
        const fs::path path = fs::path(shaderPath).lexically_normal();
        if (path.has_parent_path() && path.parent_path().filename() == "shaders") {
            const fs::path root = path.parent_path().parent_path();
            std::error_code error;
            if (fs::is_directory(root, error)) {
                return root.string();
            }
        }
    }
    std::error_code error;
    if (fs::is_directory("assets", error)) {
        return "assets";
    }
    return {};
}

std::string FileSystem::CreateAssetDirectory(const std::string& relativeDir) {
    namespace fs = std::filesystem;
    const fs::path relative(relativeDir);
    if (relativeDir.empty() || relative.is_absolute() ||
        relativeDir.find("..") != std::string::npos ||
        relativeDir.find('\\') != std::string::npos) {
        ENGINE_CORE_ERROR("CreateAssetDirectory: invalid directory '{}'", relativeDir);
        return {};
    }

    const std::string root = GetAssetsRoot();
    if (root.empty()) {
        ENGINE_CORE_ERROR("CreateAssetDirectory: assets root not found");
        return {};
    }

    std::error_code error;
    const fs::path full = fs::path(root) / relative;
    fs::create_directories(full, error);
    if (error) {
        ENGINE_CORE_ERROR("CreateAssetDirectory: could not create '{}'", full.string());
        return {};
    }
    const std::string normalized = relative.lexically_normal().generic_string();
    ENGINE_CORE_INFO("Asset directory ready: assets/{}", normalized);
    return normalized;
}

std::string FileSystem::ImportAsset(const std::string& sourcePath,
                                    const std::string& assetSubdir) {
    namespace fs = std::filesystem;
    std::error_code error;
    const fs::path source(sourcePath);
    if (source.empty() || !fs::is_regular_file(source, error)) {
        ENGINE_CORE_ERROR("ImportAsset: source file not found '{}'", sourcePath);
        return {};
    }
    if (assetSubdir.empty() ||
        assetSubdir.find("..") != std::string::npos ||
        fs::path(assetSubdir).is_absolute()) {
        ENGINE_CORE_ERROR("ImportAsset: invalid asset subdirectory '{}'", assetSubdir);
        return {};
    }

    const std::string root = GetAssetsRoot();
    if (root.empty()) {
        ENGINE_CORE_ERROR("ImportAsset: assets root not found");
        return {};
    }

    const fs::path destinationDir = fs::path(root) / assetSubdir;
    fs::create_directories(destinationDir, error);
    if (error) {
        ENGINE_CORE_ERROR("ImportAsset: could not create '{}'", destinationDir.string());
        return {};
    }

    const std::string stem = source.stem().string();
    std::string extension = source.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const fs::path destinationName = stem + extension;
    fs::path destination = destinationDir / destinationName;
    for (int suffix = 1; fs::exists(destination, error) && suffix < 1000; ++suffix) {
        destination = destinationDir /
                      (stem + "_" + std::to_string(suffix) + extension);
    }
    if (fs::exists(destination, error)) {
        ENGINE_CORE_ERROR("ImportAsset: no free filename for '{}'", source.filename().string());
        return {};
    }

    fs::copy_file(source, destination, fs::copy_options::none, error);
    if (error) {
        ENGINE_CORE_ERROR("ImportAsset: copy failed '{}' -> '{}'", source.string(),
                          destination.string());
        return {};
    }

    const std::string relative = (fs::path(assetSubdir) / destination.filename()).generic_string();
    ENGINE_CORE_INFO("Imported asset: {} -> {}", source.string(), relative);
    return relative;
}


namespace {

bool IsSafeAssetRelative(const std::string& value) {
    if (value.empty()) {
        return false;
    }
    const std::filesystem::path path(value);
    if (path.is_absolute() || value.find("..") != std::string::npos ||
        value.find('\\') != std::string::npos) {
        return false;
    }
    return !path.lexically_normal().empty();
}

bool IsSafeAssetName(const std::string& name) {
    return !name.empty() && name != "." && name != ".." &&
           name.find('/') == std::string::npos &&
           name.find('\\') == std::string::npos;
}

} // namespace

bool FileSystem::DeleteAsset(const std::string& relativePath) {
    namespace fs = std::filesystem;
    if (!IsSafeAssetRelative(relativePath)) {
        ENGINE_CORE_ERROR("DeleteAsset: invalid path '{}'", relativePath);
        return false;
    }
    const fs::path normalized = fs::path(relativePath).lexically_normal();
    // 必須位於分類資料夾內(不可刪除 textures/scripts 等頂層目錄)。
    auto it = normalized.begin();
    ++it;
    if (it == normalized.end()) {
        ENGINE_CORE_ERROR("DeleteAsset: refusing to delete top-level asset '{}'",
                          relativePath);
        return false;
    }
    const std::string root = GetAssetsRoot();
    if (root.empty()) {
        ENGINE_CORE_ERROR("DeleteAsset: assets root not found");
        return false;
    }
    std::error_code error;
    const fs::path full = fs::path(root) / normalized;
    if (!fs::exists(full, error)) {
        ENGINE_CORE_ERROR("DeleteAsset: '{}' not found", relativePath);
        return false;
    }
    fs::remove_all(full, error);
    if (error) {
        ENGINE_CORE_ERROR("DeleteAsset: could not delete '{}'", relativePath);
        return false;
    }
    ENGINE_CORE_INFO("Asset deleted: assets/{}", normalized.generic_string());
    return true;
}

bool FileSystem::RenameAsset(const std::string& relativePath,
                             const std::string& newName,
                             std::string& outNewRelative) {
    namespace fs = std::filesystem;
    outNewRelative.clear();
    if (!IsSafeAssetRelative(relativePath) || !IsSafeAssetName(newName)) {
        ENGINE_CORE_ERROR("RenameAsset: invalid path '{}' or name '{}'", relativePath,
                          newName);
        return false;
    }
    const fs::path normalized = fs::path(relativePath).lexically_normal();
    auto it = normalized.begin();
    ++it;
    if (it == normalized.end()) {
        ENGINE_CORE_ERROR("RenameAsset: refusing to rename top-level asset '{}'",
                          relativePath);
        return false;
    }
    const std::string root = GetAssetsRoot();
    if (root.empty()) {
        ENGINE_CORE_ERROR("RenameAsset: assets root not found");
        return false;
    }
    std::error_code error;
    const fs::path source = fs::path(root) / normalized;
    const fs::path target = source.parent_path() / newName;
    if (!fs::exists(source, error)) {
        ENGINE_CORE_ERROR("RenameAsset: '{}' not found", relativePath);
        return false;
    }
    if (fs::exists(target, error)) {
        ENGINE_CORE_ERROR("RenameAsset: '{}' already exists", newName);
        return false;
    }
    fs::rename(source, target, error);
    if (error) {
        ENGINE_CORE_ERROR("RenameAsset: rename failed '{}'", relativePath);
        return false;
    }
    outNewRelative = normalized.parent_path().generic_string();
    if (!outNewRelative.empty()) {
        outNewRelative += "/";
    }
    outNewRelative += newName;
    ENGINE_CORE_INFO("Asset renamed: assets/{} -> assets/{}", normalized.generic_string(),
                     outNewRelative);
    return true;
}

bool FileSystem::MoveAsset(const std::string& relativePath,
                           const std::string& targetDirRelative,
                           std::string& outNewRelative) {
    namespace fs = std::filesystem;
    outNewRelative.clear();
    if (!IsSafeAssetRelative(relativePath) || !IsSafeAssetRelative(targetDirRelative)) {
        ENGINE_CORE_ERROR("MoveAsset: invalid path '{}' or target '{}'", relativePath,
                          targetDirRelative);
        return false;
    }
    const fs::path normalized = fs::path(relativePath).lexically_normal();
    auto it = normalized.begin();
    ++it;
    if (it == normalized.end()) {
        ENGINE_CORE_ERROR("MoveAsset: refusing to move top-level asset '{}'", relativePath);
        return false;
    }
    const std::string root = GetAssetsRoot();
    if (root.empty()) {
        ENGINE_CORE_ERROR("MoveAsset: assets root not found");
        return false;
    }
    std::error_code error;
    const fs::path source = fs::path(root) / normalized;
    const fs::path targetDir = (fs::path(root) / targetDirRelative).lexically_normal();
    if (!fs::exists(source, error)) {
        ENGINE_CORE_ERROR("MoveAsset: '{}' not found", relativePath);
        return false;
    }
    if (!fs::is_directory(targetDir, error)) {
        ENGINE_CORE_ERROR("MoveAsset: target folder '{}' not found", targetDirRelative);
        return false;
    }
    const fs::path target = targetDir / source.filename();
    if (source.lexically_normal() == target.lexically_normal()) {
        ENGINE_CORE_ERROR("MoveAsset: source and target are the same");
        return false;
    }
    // 防止把資料夾搬進自己的子目錄。
    const std::string sourceStr = source.lexically_normal().generic_string();
    const std::string targetDirStr = targetDir.generic_string();
    if (targetDirStr.rfind(sourceStr + "/", 0) == 0) {
        ENGINE_CORE_ERROR("MoveAsset: cannot move folder into itself");
        return false;
    }
    if (fs::exists(target, error)) {
        ENGINE_CORE_ERROR("MoveAsset: target '{}' already exists",
                          fs::path(targetDirRelative).generic_string());
        return false;
    }
    fs::rename(source, target, error);
    if (error) {
        ENGINE_CORE_ERROR("MoveAsset: move failed '{}'", relativePath);
        return false;
    }
    outNewRelative = (fs::path(targetDirRelative) / source.filename()).lexically_normal().generic_string();
    ENGINE_CORE_INFO("Asset moved: assets/{} -> assets/{}", normalized.generic_string(),
                     outNewRelative);
    return true;
}

bool FileSystem::DuplicateAsset(const std::string& relativePath,
                                std::string& outNewRelative) {
    namespace fs = std::filesystem;
    outNewRelative.clear();
    if (!IsSafeAssetRelative(relativePath)) {
        ENGINE_CORE_ERROR("DuplicateAsset: invalid path '{}'", relativePath);
        return false;
    }
    const fs::path normalized = fs::path(relativePath).lexically_normal();
    auto it = normalized.begin();
    ++it;
    if (it == normalized.end()) {
        ENGINE_CORE_ERROR("DuplicateAsset: refusing to duplicate top-level asset '{}'",
                          relativePath);
        return false;
    }
    const std::string root = GetAssetsRoot();
    if (root.empty()) {
        ENGINE_CORE_ERROR("DuplicateAsset: assets root not found");
        return false;
    }
    std::error_code error;
    const fs::path source = fs::path(root) / normalized;
    if (!fs::exists(source, error)) {
        ENGINE_CORE_ERROR("DuplicateAsset: '{}' not found", relativePath);
        return false;
    }
    const bool isDir = fs::is_directory(source, error);
    const std::string stem = isDir ? source.filename().string()
                                   : source.stem().string();
    const std::string extension = isDir ? std::string{} : source.extension().string();
    fs::path target;
    for (int attempt = 0; attempt < 1000; ++attempt) {
        std::string suffix = "_copy";
        if (attempt > 0) {
            suffix += std::to_string(attempt + 1);
        }
        target = source.parent_path() / (stem + suffix + extension);
        if (!fs::exists(target, error)) {
            break;
        }
    }
    if (fs::exists(target, error)) {
        ENGINE_CORE_ERROR("DuplicateAsset: could not find a free name for '{}'",
                          relativePath);
        return false;
    }
    if (isDir) {
        fs::copy(source, target,
                 fs::copy_options::recursive | fs::copy_options::copy_symlinks,
                 error);
    } else {
        fs::copy_file(source, target, fs::copy_options::none, error);
    }
    if (error) {
        ENGINE_CORE_ERROR("DuplicateAsset: copy failed for '{}'", relativePath);
        return false;
    }
    outNewRelative = (normalized.parent_path() / target.filename())
                         .lexically_normal()
                         .generic_string();
    ENGINE_CORE_INFO("Asset duplicated: assets/{} -> assets/{}",
                     normalized.generic_string(), outNewRelative);
    return true;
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
