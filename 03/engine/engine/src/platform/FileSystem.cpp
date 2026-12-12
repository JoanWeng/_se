#include <engine/FileSystem.h>

#include <engine/Log.h>

#include <filesystem>
#include <fstream>
#include <iterator>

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
