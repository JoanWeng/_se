#include <engine/editor/GameExporter.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/resource/ResourceManager.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace engine {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

void AddAsset(std::vector<std::string>& assets, const std::string& path) {
    if (path.empty()) {
        return;
    }
    if (std::find(assets.begin(), assets.end(), path) == assets.end()) {
        assets.push_back(path);
    }
}

std::string FindRuntimeExecutable(const std::string& explicitPath) {
    if (!explicitPath.empty()) {
        return explicitPath;
    }
    const std::string exeDir = FileSystem::GetExecutableDirectory();
    if (exeDir.empty()) {
        return {};
    }
    for (const char* name : {"Runtime", "Runtime.exe"}) {
        const fs::path candidate = fs::path(exeDir) / name;
        std::error_code error;
        if (fs::is_regular_file(candidate, error)) {
            return candidate.string();
        }
    }
    return (fs::path(exeDir) / "Runtime").string();
}

fs::path FindAssetsRoot() {
    const std::string shaderPath = FileSystem::ResolveAssetPath("shaders/quad.vert");
    if (!shaderPath.empty()) {
        const fs::path path = fs::path(shaderPath).lexically_normal();
        if (path.has_parent_path() && path.parent_path().filename() == "shaders") {
            const fs::path root = path.parent_path().parent_path();
            std::error_code error;
            if (fs::is_directory(root, error)) {
                return root;
            }
        }
    }
    std::error_code error;
    if (fs::is_directory("assets", error)) {
        return fs::path("assets");
    }
    return {};
}

bool IsInside(const fs::path& child, const fs::path& parent) {
    if (parent.empty()) {
        return false;
    }
    std::error_code error;
    const fs::path normalizedChild = fs::weakly_canonical(child, error);
    if (error) {
        return false;
    }
    error.clear();
    const fs::path normalizedParent = fs::weakly_canonical(parent, error);
    if (error) {
        return false;
    }
    auto childIt = normalizedChild.begin();
    for (auto parentIt = normalizedParent.begin(); parentIt != normalizedParent.end();
         ++parentIt, ++childIt) {
        if (childIt == normalizedChild.end() || *childIt != *parentIt) {
            return false;
        }
    }
    return true;
}

} // namespace

std::vector<std::string> GameExporter::CollectAssetPaths(const Scene& scene) {
    std::vector<std::string> assets;
    auto& registry = const_cast<Scene&>(scene).GetRegistry();

    for (auto [handle, sprite] : registry.view<SpriteRenderer>().each()) {
        (void)handle;
        AddAsset(assets, ResourceManager::GetTexturePath(sprite.Texture));
    }
    for (auto [handle, tilemap] : registry.view<Tilemap>().each()) {
        (void)handle;
        const std::string path = tilemap.Texture.IsValid()
                                     ? ResourceManager::GetTexturePath(tilemap.Texture)
                                     : tilemap.TexturePath;
        AddAsset(assets, path);
    }
    for (auto [handle, audio] : registry.view<AudioSource>().each()) {
        (void)handle;
        AddAsset(assets, audio.ClipPath);
    }
    for (auto [handle, script] : registry.view<ScriptComponent>().each()) {
        (void)handle;
        AddAsset(assets, script.ScriptPath);
    }
    return assets;
}

ExportResult GameExporter::Export(const Scene& scene, const ExportOptions& options) {
    ExportResult result;
    const std::string outputDir = options.OutputDir.empty() ? "export/Game"
                                                            : options.OutputDir;
    std::error_code error;
    fs::create_directories(outputDir, error);
    if (error) {
        result.Message = "Failed to create output directory '" + outputDir + "': " +
                         error.message();
        return result;
    }
    const fs::path outPath = fs::path(outputDir);

    // 1. 複製 Runtime 執行檔。
    const fs::path runtimeSource = fs::path(FindRuntimeExecutable(options.RuntimeExecutable));
    if (runtimeSource.empty() || !fs::is_regular_file(runtimeSource, error)) {
        result.Message = "Runtime executable not found: '" + runtimeSource.string() +
                         "' (build the Runtime target first)";
        return result;
    }
    const fs::path runtimeDest = outPath / runtimeSource.filename();
    fs::copy_file(runtimeSource, runtimeDest, fs::copy_options::overwrite_existing, error);
    if (error) {
        result.Message = "Failed to copy Runtime executable: " + error.message();
        return result;
    }
    result.RuntimePath = runtimeDest.string();
    result.Files.push_back(runtimeDest.filename().string());

    // 2. 將目前 Scene 序列化成匯出場景(預設 scene.json)。
    const fs::path sceneDest = outPath / "scene.json";
    SceneSerializer serializer(const_cast<Scene&>(scene));
    if (!serializer.Serialize(sceneDest.string())) {
        result.Message = "Failed to serialize scene to '" + sceneDest.string() + "'";
        return result;
    }
    result.ScenePath = sceneDest.string();
    result.Files.push_back("scene.json");

    // 3. 複製整個 assets/ 目錄(貼圖、音效、腳本、shader、字型)。
    const fs::path assetsRoot = FindAssetsRoot();
    if (!assetsRoot.empty()) {
        const fs::path assetsDest = outPath / "assets";
        fs::copy(assetsRoot, assetsDest,
                 fs::copy_options::recursive | fs::copy_options::overwrite_existing,
                 error);
        if (error) {
            result.Message = "Failed to copy assets: " + error.message();
            return result;
        }
        for (const fs::directory_entry& entry :
             fs::recursive_directory_iterator(assetsDest, error)) {
            if (entry.is_regular_file()) {
                ++result.AssetCount;
                result.Files.push_back(
                    (fs::path("assets") / fs::relative(entry.path(), assetsDest, error))
                        .generic_string());
            }
        }
    }

    // 4. 補齊不在 assets/ 內但仍被場景引用的檔案。
    const std::vector<std::string> referenced = CollectAssetPaths(scene);
    for (const std::string& asset : referenced) {
        const std::string resolved = FileSystem::ResolveAssetPath(asset);
        const fs::path source(resolved);
        if (source.empty() || !fs::is_regular_file(source, error)) {
            ENGINE_APP_WARN("Export: referenced asset not found '{}'", asset);
            continue;
        }
        if (IsInside(source, assetsRoot)) {
            continue;
        }
        const fs::path dest = outPath / source.lexically_normal();
        if (!IsInside(dest, outPath)) {
            continue;
        }
        fs::create_directories(dest.parent_path(), error);
        fs::copy_file(source, dest, fs::copy_options::overwrite_existing, error);
        if (error) {
            result.Message = "Failed to copy referenced asset '" + asset + "': " +
                             error.message();
            return result;
        }
        ++result.AssetCount;
        result.Files.push_back(source.lexically_normal().generic_string());
    }

    // 5. 寫出匯出資訊(執行檔可用來顯示標題、版本與資產清單)。
    json info;
    info["version"] = 1;
    info["title"] = options.Title;
    info["scene"] = "scene.json";
    info["runtime"] = runtimeDest.filename().string();
    info["assets"] = referenced;
    info["files"] = result.Files;
    if (!FileSystem::WriteTextFile((outPath / "export-info.json").string(),
                                   info.dump(2))) {
        result.Message = "Failed to write export-info.json";
        return result;
    }
    result.Files.push_back("export-info.json");

    result.Success = true;
    result.Message = "Exported " + std::to_string(result.Files.size()) + " file(s)";
    return result;
}

} // namespace engine
