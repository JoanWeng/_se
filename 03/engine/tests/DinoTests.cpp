#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/scene/systems/AnimationSystem.h>
#include <engine/scene/systems/ScriptSystem.h>
#include <engine/scene/systems/UISystem.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {

int g_Failures = 0;

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

bool Near(float a, float b, float epsilon = 1e-3f) {
    return std::fabs(a - b) <= epsilon;
}

engine::Entity FindTag(engine::Scene& scene, const std::string& name) {
    for (auto [handle, tag] : scene.GetRegistry().view<engine::Tag>().each()) {
        if (tag.Name == name) {
            return engine::Entity{handle, &scene};
        }
    }
    return {};
}

bool Contains(const std::string& text, const char* needle) {
    return text.find(needle) != std::string::npos;
}

void Step(engine::Scene& scene, float dt = 1.0f / 60.0f) {
    engine::ScriptSystem::Update(scene, dt);
    engine::AnimationSystem::Update(scene, dt);
}

void TestDinoSceneAndGameplay() {
    using namespace engine;
    Scene scene;
    SceneSerializer serializer(scene);
    Check(serializer.Deserialize("scenes/dino_runner.json"),
          "Dino sample scene deserializes");
    Check(scene.GetEntityCount() == 15, "Dino scene has expected entities");

    Entity dino = FindTag(scene, "Dino");
    Entity scoreText = FindTag(scene, "ScoreText");
    Entity messageText = FindTag(scene, "MessageText");
    Entity hintText = FindTag(scene, "HintText");
    Entity hud = FindTag(scene, "DinoHud");
    Entity restartButton = FindTag(scene, "RestartButton");
    Check(dino.IsValid() && dino.HasComponent<ScriptComponent>() &&
              dino.HasComponent<Animator>() &&
              dino.GetComponent<ScriptComponent>().ScriptPath ==
                  "scripts/dino_runner.lua",
          "Dino script/animator components present");
    Check(hud.IsValid() && hud.HasComponent<Canvas>() &&
              Near(hud.GetComponent<Canvas>().ReferenceWidth, 1280.0f) &&
              Near(hud.GetComponent<Canvas>().ReferenceHeight, 720.0f),
          "Dino Canvas HUD configured");
    Check(scoreText.IsValid() && scoreText.HasComponent<TextComponent>() &&
              messageText.IsValid() && hintText.IsValid(),
          "Dino HUD texts present");
    Check(restartButton.IsValid() && restartButton.HasComponent<UIButton>(),
          "Dino Restart button present");

    // 範例專案資料夾與主 assets 的素材存在。
    for (const char* asset :
         {"textures/dino_bg.png", "textures/dino_ground.png",
          "textures/dino_sheet.png", "textures/cactus_small.png",
          "textures/cactus_large.png", "textures/bird_sheet.png",
          "scripts/dino_runner.lua", "sounds/jump.wav", "sounds/point.wav",
          "sounds/hit.wav", "fonts/DejaVuSans.ttf"}) {
        const std::string resolved = FileSystem::ResolveAssetPath(asset);
        std::error_code error;
        if (!std::filesystem::is_regular_file(resolved, error)) {
            std::printf("FAIL: missing Dino asset %s\n", asset);
            ++g_Failures;
        }
    }
    std::error_code error;
    Check(std::filesystem::is_regular_file("examples/dino_runner/scenes/dino_runner.json",
                                           error) &&
              std::filesystem::is_regular_file(
                  "examples/dino_runner/assets/scripts/dino_runner.lua", error),
          "standalone Dino example project exists");

    Check(ScriptSystem::Init(), "ScriptSystem initializes for Dino");
    Log::ClearHistory();

    // 開場 1 秒後分數應增加、提示訊息淡出、播放 Run 動畫。
    for (int i = 0; i < 70; ++i) {
        Step(scene);
    }
    const std::string openingScore = scoreText.GetComponent<TextComponent>().Text;
    Check(Contains(openingScore, "SCORE ") &&
              !Contains(openingScore, "SCORE 00000   BEST 00000"),
          "Dino score rises while running");
    Check(messageText.GetComponent<TextComponent>().Text.empty(),
          "Dino intro message clears after start");
    Check(AnimationSystem::GetCurrentClipName(dino.GetComponent<Animator>()) == "Run",
          "Dino plays Run animation on ground");

    // 不跳躍時,第一個障礙物應撞到恐龍並進入 Game Over。
    bool gameOver = false;
    for (int i = 0; i < 900; ++i) {
        Step(scene);
        if (messageText.GetComponent<TextComponent>().Text.rfind("GAME OVER", 0) == 0) {
            gameOver = true;
            break;
        }
    }
    Check(gameOver, "Dino eventually collides and shows Game Over");
    Check(AnimationSystem::GetCurrentClipName(dino.GetComponent<Animator>()) == "Hit",
          "Dino switches to Hit animation on Game Over");
    const std::string finalScore = scoreText.GetComponent<TextComponent>().Text;
    Check(Contains(finalScore, "BEST ") && !Contains(finalScore, "BEST 00000"),
          "Dino Game Over records best score");
    Check(!Log::GetHistory().empty(), "Dino logs gameplay messages");

    // 以 Canvas 按鈕重新開始:指標以 Canvas 參考解析度換算。
    glm::vec2 topLeft;
    glm::vec2 scale;
    Entity resolvedCanvas;
    Check(UISystem::ResolveCanvasRect(scene, restartButton, topLeft, scale,
                                      &resolvedCanvas) &&
              Near(topLeft.x, 1050.0f) && Near(topLeft.y, 18.0f) &&
              Near(scale.x, 1.0f) && resolvedCanvas == hud,
          "Restart button layout resolves in Canvas pixels");

    const UIButton& button = restartButton.GetComponent<UIButton>();
    const glm::vec2 buttonCenter{
        topLeft.x + button.Size.x * scale.x * 0.5f,
        topLeft.y + button.Size.y * scale.y * 0.5f};
    UIInputState input;
    input.Pointer = {buttonCenter.x / 1280.0f, buttonCenter.y / 720.0f};
    input.PointerDown = true;
    input.PointerPressed = true;
    UISystem::Update(scene, input);
    Check(button.Hovered && button.Pressed,
          "Restart button hover/press works with Canvas coordinates");
    input.PointerDown = false;
    input.PointerPressed = false;
    input.PointerReleased = true;
    UISystem::Update(scene, input);
    Check(button.Clicked, "Restart button clicks on release");
    input.PointerReleased = false;
    Step(scene);

    const std::string restartedScore = scoreText.GetComponent<TextComponent>().Text;
    Check(restartedScore.rfind("SCORE 00000", 0) == 0,
          "Restart button resets score");
    Check(messageText.GetComponent<TextComponent>().Text.empty(),
          "Restart button clears Game Over message");
    Check(AnimationSystem::GetCurrentClipName(dino.GetComponent<Animator>()) == "Run",
          "Restart button resumes Run animation");
    const glm::vec3 position = dino.GetComponent<Transform>().Position;
    Check(Near(position.x, -1.05f) && Near(position.y, -0.47f),
          "Restart button resets Dino position");
    Check(Near(dino.GetComponent<Transform>().Scale.x, 0.42f) &&
              Near(dino.GetComponent<Transform>().Scale.y, 0.42f),
          "Restart button resets Dino scale");

    ScriptSystem::Shutdown();
}

} // namespace

int main() {
    engine::Log::Init();
    TestDinoSceneAndGameplay();
    if (g_Failures == 0) {
        std::printf("DinoTests: all passed\n");
        return 0;
    }
    std::printf("DinoTests: %d failure(s)\n", g_Failures);
    return 1;
}
