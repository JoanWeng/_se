#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/editor/UiScale.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

int g_Failures = 0;

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

} // namespace

int main() {
    using namespace engine;
    namespace fs = std::filesystem;
    Log::Init();

    const fs::path source = "import-test-image.png";
    const char* contents = "fake-png-bytes";
    {
        std::ofstream file(source, std::ios::binary);
        file << contents;
    }

    const std::string first = FileSystem::ImportAsset(source.string(), "textures");
    Check(!first.empty(), "image imports into assets/textures");
    Check(first.starts_with("textures/import-test-image"), "relative asset path returned");
    const fs::path imported = fs::path(FileSystem::GetAssetsRoot()) / first;
    Check(fs::is_regular_file(imported), "imported file exists");

    const std::string second = FileSystem::ImportAsset(source.string(), "textures");
    Check(!second.empty() && second != first, "second import keeps existing file");
    Check(second.starts_with("textures/import-test-image_1"),
          "imported duplicate receives suffix");

    std::error_code error;
    const std::string folder = FileSystem::CreateAssetDirectory("textures/import-test-folder/sub");
    Check(folder == "textures/import-test-folder/sub", "asset directory path normalized");
    Check(fs::is_directory(fs::path(FileSystem::GetAssetsRoot()) / folder),
          "nested asset directory created");
    Check(FileSystem::CreateAssetDirectory("../escape").empty() &&
              FileSystem::CreateAssetDirectory("/absolute").empty() &&
              FileSystem::CreateAssetDirectory("").empty(),
          "invalid asset directories rejected");

    const std::string nested = FileSystem::ImportAsset(source.string(),
                                                       "textures/import-test-folder/sub");
    Check(nested == "textures/import-test-folder/sub/import-test-image.png",
          "image imports into chosen asset subfolder");
    fs::remove_all(fs::path(FileSystem::GetAssetsRoot()) / "textures/import-test-folder",
                   error);

    Check(FileSystem::ImportAsset("missing-import-source.png", "textures").empty(),
          "missing source fails safely");
    Check(FileSystem::ImportAsset(source.string(), "../escape").empty(),
          "path traversal rejected");

    fs::remove(source, error);
    fs::remove(imported, error);
    fs::remove(fs::path(FileSystem::GetAssetsRoot()) / second, error);

    Check(ComputeUiScale(1280.0f, 720.0f) == 1.0f, "UI scale base 1280x720 is 1.0");
    Check(ComputeUiScale(1920.0f, 1080.0f) == 1.5f, "UI scale 1920x1080 is 1.5");
    Check(ComputeUiScale(2560.0f, 1440.0f) == 2.0f, "UI scale 2560x1440 is 2.0");
    Check(ComputeUiScale(1920.0f, 1200.0f) == 1.5f,
          "UI scale keeps aspect ratio using smaller axis");
    Check(ComputeUiScale(320.0f, 240.0f) == 0.75f, "UI scale clamps minimum");
    Check(ComputeUiScale(7680.0f, 4320.0f) == 3.0f, "UI scale clamps maximum");
    Check(ComputeUiScale(0.0f, 720.0f) == 1.0f, "invalid window size uses 1.0");

    // 資產重新命名 / 複製 / 移動 / 刪除(路徑安全)。
    {
        std::ofstream opsFile(source, std::ios::binary);
        opsFile << contents;
    }
    const std::string opsAsset = FileSystem::ImportAsset(source.string(), "textures");
    Check(!opsAsset.empty(), "asset ops source imported");

    std::string renamed;
    Check(FileSystem::RenameAsset(opsAsset, "renamed-asset.png", renamed),
          "asset rename succeeds");
    Check(renamed == "textures/renamed-asset.png", "rename returns new relative path");
    Check(!fs::exists(fs::path(FileSystem::GetAssetsRoot()) / opsAsset),
          "old asset path removed after rename");

    std::string duplicated;
    Check(FileSystem::DuplicateAsset(renamed, duplicated), "asset duplicate succeeds");
    Check(duplicated == "textures/renamed-asset_copy.png",
          "duplicate gets _copy suffix");
    Check(fs::is_regular_file(fs::path(FileSystem::GetAssetsRoot()) / duplicated),
          "duplicated asset exists");

    const std::string opsFolder = FileSystem::CreateAssetDirectory("textures/asset-ops");
    std::string moved;
    Check(FileSystem::MoveAsset(duplicated, opsFolder, moved), "asset move succeeds");
    Check(moved == "textures/asset-ops/renamed-asset_copy.png",
          "move returns nested relative path");
    Check(fs::is_regular_file(fs::path(FileSystem::GetAssetsRoot()) / moved),
          "moved asset exists at target");

    Check(FileSystem::DeleteAsset(moved), "asset delete removes file");
    Check(!fs::exists(fs::path(FileSystem::GetAssetsRoot()) / moved),
          "deleted asset no longer exists");
    Check(FileSystem::DeleteAsset(opsFolder), "asset folder delete succeeds");
    Check(!fs::exists(fs::path(FileSystem::GetAssetsRoot()) / opsFolder),
          "deleted asset folder no longer exists");

    std::string rejected;
    Check(!FileSystem::RenameAsset("textures", "bad", rejected),
          "top-level asset folder cannot be renamed");
    Check(!FileSystem::DeleteAsset("textures"), "top-level asset folder cannot be deleted");
    Check(!FileSystem::MoveAsset(renamed, "../escape", rejected),
          "move rejects path traversal");
    Check(!FileSystem::DuplicateAsset("../escape.png", rejected),
          "duplicate rejects path traversal");

    fs::remove(fs::path(FileSystem::GetAssetsRoot()) / renamed, error);
    fs::remove(source, error);

    if (g_Failures == 0) {
        std::printf("ImportTests: all passed\n");
        return 0;
    }
    std::printf("ImportTests: %d failure(s)\n", g_Failures);
    return 1;
}
