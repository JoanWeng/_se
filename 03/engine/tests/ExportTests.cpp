#include <engine/CommandLine.h>
#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/editor/GameExporter.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

int g_Failures = 0;

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

bool ReadFile(const std::filesystem::path& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return true;
}

void TestCommandLine() {
    using namespace engine;
    std::vector<std::string> args = {"Runtime", "--scene", "levels/a.json",
                                     "--frames=90", "--title", "Demo Game", "--debug"};
    std::vector<char*> argv;
    argv.reserve(args.size());
    for (std::string& arg : args) {
        argv.push_back(arg.data());
    }
    CommandLine::Init(static_cast<int>(argv.size()), argv.data());
    Check(CommandLine::GetOption("--scene") == "levels/a.json",
          "separate option value parsed");
    Check(CommandLine::GetIntOption("--frames", 0) == 90,
          "--key=value integer option parsed");
    Check(CommandLine::GetOption("--title") == "Demo Game", "title option parsed");
    Check(CommandLine::HasFlag("--debug"), "flag detected");
    Check(!CommandLine::HasFlag("--missing"), "missing flag not detected");
    Check(CommandLine::GetIntOption("--frames-x", 7) == 7,
          "missing integer option uses fallback");
    Check(CommandLine::GetOption("--missing", "fallback") == "fallback",
          "missing option uses fallback");
    CommandLine::Reset();
    Check(CommandLine::GetArguments().empty(), "Reset clears arguments");
}

void TestExportGame() {
    using namespace engine;
    namespace fs = std::filesystem;
    const fs::path outDir = "export-test-out";
    std::error_code error;
    fs::remove_all(outDir, error);

    // 假的 Runtime 執行檔(匯出器只負責複製)。
    const fs::path dummyRuntime = "export-test-runtime";
    FileSystem::WriteTextFile(dummyRuntime.string(), "dummy-runtime-binary");

    Scene scene;
    Entity root = scene.CreateEntity("GameRoot");
    root.AddComponent<Transform>().Position = {1.0f, 2.0f, 0.0f};
    auto& tilemap = root.AddComponent<Tilemap>();
    tilemap.Width = 2;
    tilemap.Height = 1;
    tilemap.TileSize = 0.5f;
    tilemap.TexturePath = "textures/tileset.png";
    tilemap.Columns = 4;
    tilemap.Rows = 1;
    tilemap.Tiles = {0, -1};

    auto& audio = root.AddComponent<AudioSource>();
    audio.ClipPath = "sounds/click.wav";
    audio.Volume = 0.75f;

    auto& script = root.AddComponent<ScriptComponent>();
    script.ScriptPath = "scripts/spinner.lua";

    const std::vector<std::string> assets = GameExporter::CollectAssetPaths(scene);
    Check(assets.size() == 3, "collects tilemap, audio and script assets");
    Check(std::find(assets.begin(), assets.end(), "textures/tileset.png") !=
              assets.end(),
          "tilemap texture collected");
    Check(std::find(assets.begin(), assets.end(), "sounds/click.wav") != assets.end(),
          "audio clip collected");
    Check(std::find(assets.begin(), assets.end(), "scripts/spinner.lua") !=
              assets.end(),
          "script collected");

    ExportOptions options;
    options.OutputDir = outDir.string();
    options.RuntimeExecutable = dummyRuntime.string();
    options.Title = "Export Test Game";
    ExportResult result = GameExporter::Export(scene, options);
    if (!result.Success) {
        std::printf("Export message: %s\n", result.Message.c_str());
    }
    Check(result.Success, "export succeeds with runtime executable");
    Check(result.AssetCount > 0, "export copies assets");
    Check(fs::is_regular_file(outDir / "export-test-runtime"),
          "runtime executable copied");
    Check(fs::is_regular_file(outDir / "scene.json"), "scene.json written");
    Check(fs::is_regular_file(outDir / "export-info.json"),
          "export-info.json written");
    Check(fs::is_regular_file(outDir / "assets" / "textures" / "tileset.png"),
          "tileset asset copied");
    Check(fs::is_regular_file(outDir / "assets" / "sounds" / "click.wav"),
          "audio asset copied");
    Check(fs::is_regular_file(outDir / "assets" / "scripts" / "spinner.lua"),
          "script asset copied");
    Check(fs::is_regular_file(outDir / "assets" / "shaders" / "quad.vert"),
          "shader asset copied");
    Check(fs::is_regular_file(outDir / "assets" / "fonts" / "DejaVuSans.ttf"),
          "font asset copied");

    std::string infoText;
    Check(ReadFile(outDir / "export-info.json", infoText), "read export-info.json");
    Check(infoText.find("\"Export Test Game\"") != std::string::npos,
          "export info contains title");
    Check(infoText.find("export-test-runtime") != std::string::npos,
          "export info contains runtime name");
    Check(infoText.find("textures/tileset.png") != std::string::npos,
          "export info lists referenced assets");

    // 匯出的 scene.json 必須能還原,且內容與目前場景一致。
    Scene restoredScene;
    SceneSerializer serializer(restoredScene);
    Check(serializer.Deserialize((outDir / "scene.json").string()),
          "exported scene deserializes");
    bool found = false;
    for (auto [handle, restoredRoot] : restoredScene.GetRegistry().view<Tag>().each()) {
        if (restoredRoot.Name != "GameRoot") {
            continue;
        }
        Entity entity{handle, &restoredScene};
        found = true;
        Check(entity.GetComponent<Tilemap>().Tiles == std::vector<int>({0, -1}),
              "exported tilemap data round-trips");
        Check(entity.GetComponent<AudioSource>().ClipPath == "sounds/click.wav",
              "exported audio source round-trips");
        Check(entity.GetComponent<ScriptComponent>().ScriptPath ==
                  "scripts/spinner.lua",
              "exported script round-trips");
    }
    Check(found, "exported scene contains GameRoot");

    // 缺少 Runtime 時應清楚失敗。
    ExportOptions badOptions;
    badOptions.OutputDir = (outDir / "bad").string();
    badOptions.RuntimeExecutable = "missing-runtime-executable";
    ExportResult badResult = GameExporter::Export(scene, badOptions);
    Check(!badResult.Success, "export fails when Runtime executable is missing");
    Check(!badResult.Message.empty(), "failed export has message");

    fs::remove_all(outDir, error);
    fs::remove(dummyRuntime, error);
}

} // namespace

int main() {
    engine::Log::Init();
    TestCommandLine();
    TestExportGame();

    if (g_Failures == 0) {
        std::printf("ExportTests: all passed\n");
        return 0;
    }
    std::printf("ExportTests: %d failure(s)\n", g_Failures);
    return 1;
}
