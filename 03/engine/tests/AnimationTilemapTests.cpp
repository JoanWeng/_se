#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/scene/systems/AnimationSystem.h>
#include <engine/scene/systems/PhysicsSystem.h>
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

bool Near(float a, float b, float epsilon = 0.001f) {
    return std::fabs(a - b) <= epsilon;
}

void TestFrameUV() {
    using namespace engine;
    const glm::vec4 frame0 = AnimationSystem::GetFrameUV(0, 4, 2);
    Check(Near(frame0.x, 0.0f) && Near(frame0.y, 0.0f) &&
              Near(frame0.z, 0.25f) && Near(frame0.w, 0.5f),
          "frame 0 UV");
    const glm::vec4 frame3 = AnimationSystem::GetFrameUV(3, 4, 2);
    Check(Near(frame3.x, 0.75f) && Near(frame3.z, 1.0f), "frame 3 UV");
    const glm::vec4 frame4 = AnimationSystem::GetFrameUV(4, 4, 2);
    Check(Near(frame4.x, 0.0f) && Near(frame4.y, 0.5f) &&
              Near(frame4.w, 1.0f),
          "frame 4 UV starts second row");
    const glm::vec4 clamped = AnimationSystem::GetFrameUV(99, 4, 2);
    Check(Near(clamped.x, 0.75f) && Near(clamped.y, 0.5f), "frame UV clamps");
    const glm::vec4 invalid = AnimationSystem::GetFrameUV(2, 0, 0);
    Check(Near(invalid.z, 1.0f) && Near(invalid.w, 1.0f), "invalid grid uses full UV");
}

void TestAnimationPlayback() {
    using namespace engine;
    Scene scene;
    Entity entity = scene.CreateEntity("Hero");
    auto& sprite = entity.AddComponent<SpriteRenderer>();
    sprite.Columns = 4;
    sprite.Rows = 2;
    auto& animator = entity.AddComponent<Animator>();
    animator.Clips.clear();
    animator.Clips.push_back(AnimationClip{
        .Name = "Walk", .FirstFrame = 0, .FrameCount = 4, .FramesPerSecond = 10.0f,
        .Loop = true, .Events = {}});

    AnimationSystem::Update(scene, 0.1f);
    Check(animator.CurrentFrame == 1, "animation advances one frame");
    Check(Near(sprite.TexCoords.x, 0.25f), "sprite UV follows animation");

    AnimationSystem::Update(scene, 0.25f);
    Check(animator.CurrentFrame == 3, "animation advances multiple frames");

    AnimationSystem::Update(scene, 0.1f);
    Check(animator.CurrentFrame == 0, "looping clip wraps to first frame");

    animator.CurrentClip = 0;
    animator.Clips[0].Loop = false;
    animator.CurrentFrame = 2;
    animator.Time = 0.0f;
    AnimationSystem::Update(scene, 1.0f);
    Check(animator.CurrentFrame == 3, "non-loop clip stops on last frame");
    AnimationSystem::Update(scene, 1.0f);
    Check(animator.CurrentFrame == 3, "non-loop clip stays on last frame");

    animator.Playing = false;
    animator.CurrentFrame = 1;
    AnimationSystem::Update(scene, 1.0f);
    Check(animator.CurrentFrame == 1, "paused animation does not advance");
}

void TestSceneSerialization() {
    using namespace engine;
    Scene scene;
    Entity entity = scene.CreateEntity("AnimatedTilemap");
    auto& sprite = entity.AddComponent<SpriteRenderer>();
    sprite.Columns = 4;
    sprite.Rows = 2;
    auto& animator = entity.AddComponent<Animator>();
    animator.Clips.clear();
    animator.Clips.push_back(AnimationClip{
        .Name = "Idle", .FirstFrame = 0, .FrameCount = 2, .FramesPerSecond = 4.0f,
        .Loop = true, .Events = {}});
    animator.Clips.push_back(AnimationClip{
        .Name = "Attack", .FirstFrame = 4, .FrameCount = 4, .FramesPerSecond = 12.0f,
        .Loop = false, .Events = {}});
    animator.Clips[1].Events = {{1, "hit"}, {2, "swing"}};
    animator.Transitions = {{"Idle", "Attack", "attack"}, {"Attack", "Idle", ""}};
    animator.CurrentClip = 1;
    animator.CurrentFrame = 5;
    animator.Playing = false;

    auto& canvas = entity.AddComponent<Canvas>();
    canvas.ReferenceWidth = 1024.0f;
    canvas.ReferenceHeight = 576.0f;
    auto& uiRect = entity.AddComponent<UIRect>();
    uiRect.Size = {300.0f, 40.0f};
    uiRect.Color = {0.1f, 0.2f, 0.3f, 0.9f};
    auto& text = entity.AddComponent<TextComponent>();
    text.Text = "Score: 42";
    text.FontPath = "fonts/DejaVuSans.ttf";
    text.FontSize = 30.0f;
    text.Alignment = 1;
    auto& button = entity.AddComponent<UIButton>();
    button.Label = "Start";
    button.Size = {220.0f, 64.0f};
    button.Interactable = false;
    button.Hovered = true;
    button.ClickCount = 9;

    auto& tilemap = entity.AddComponent<Tilemap>();
    tilemap.Width = 3;
    tilemap.Height = 2;
    tilemap.TileSize = 0.25f;
    tilemap.TexturePath = "textures/tileset.png";
    tilemap.Columns = 4;
    tilemap.Rows = 1;
    tilemap.Color = {0.8f, 0.9f, 1.0f, 1.0f};
    tilemap.Tiles = {0, 1, -1, 3, 2, 0};

    SceneSerializer serializer(scene);
    std::string snapshot;
    Check(serializer.SerializeToString(snapshot), "scene with animation/tilemap serializes");
    Check(snapshot.find("\"animator\"") != std::string::npos, "snapshot has animator");
    Check(snapshot.find("\"tilemap\"") != std::string::npos, "snapshot has tilemap");
    Check(serializer.DeserializeFromString(snapshot), "scene snapshot restores");

    bool found = false;
    for (auto [handle, restoredSprite] :
         scene.GetRegistry().view<SpriteRenderer>().each()) {
        Entity restored{handle, &scene};
        if (!restored.HasComponent<Animator>()) {
            continue;
        }
        found = true;
        const auto& restoredAnimator = restored.GetComponent<Animator>();
        Check(restoredSprite.Columns == 4 && restoredSprite.Rows == 2,
              "sprite sheet grid round-trips");
        Check(restoredAnimator.Clips.size() == 2, "animation clips round-trip");
        Check(restoredAnimator.Clips[1].Name == "Attack" &&
                  restoredAnimator.Clips[1].FirstFrame == 4 &&
                  restoredAnimator.Clips[1].FrameCount == 4 &&
                  !restoredAnimator.Clips[1].Loop,
              "clip fields round-trip");
        Check(restoredAnimator.CurrentClip == 1 && restoredAnimator.CurrentFrame == 5 &&
                  !restoredAnimator.Playing,
              "animator runtime selection round-trips");
        Check(restoredSprite.Columns == 4 && restoredAnimator.Clips.size() == 2,
              "sprite/animator still present for M30 assertions");
        Check(restoredAnimator.Clips[1].Events.size() == 2 &&
                  restoredAnimator.Clips[1].Events[0].Frame == 1 &&
                  restoredAnimator.Clips[1].Events[0].Name == "hit" &&
                  restoredAnimator.Clips[1].Events[1].Name == "swing",
              "animation clip events round-trip");
        Check(restoredAnimator.Transitions.size() == 2 &&
                  restoredAnimator.Transitions[0].FromClip == "Idle" &&
                  restoredAnimator.Transitions[0].ToClip == "Attack" &&
                  restoredAnimator.Transitions[0].Trigger == "attack" &&
                  restoredAnimator.Transitions[1].Trigger.empty(),
              "animation state machine transitions round-trip");
        Check(Near(restoredSprite.TexCoords.x, 0.25f) &&
                  Near(restoredSprite.TexCoords.y, 0.5f),
              "restored sprite shows animator frame");

        const auto& restoredTilemap = restored.GetComponent<Tilemap>();
        Check(restoredTilemap.Width == 3 && restoredTilemap.Height == 2 &&
                  Near(restoredTilemap.TileSize, 0.25f),
              "tilemap size round-trips");
        Check(restoredTilemap.TexturePath == "textures/tileset.png" &&
                  restoredTilemap.Columns == 4 && restoredTilemap.Rows == 1,
              "tilemap atlas round-trips");
        Check(restoredTilemap.Tiles == std::vector<int>({0, 1, -1, 3, 2, 0}),
              "tilemap cells round-trip");

        Check(restored.HasComponent<Canvas>() &&
                  Near(restored.GetComponent<Canvas>().ReferenceWidth, 1024.0f) &&
                  Near(restored.GetComponent<Canvas>().ReferenceHeight, 576.0f),
              "canvas reference resolution round-trips");
        Check(restored.HasComponent<UIRect>() &&
                  Near(restored.GetComponent<UIRect>().Size.x, 300.0f) &&
                  Near(restored.GetComponent<UIRect>().Color.w, 0.9f),
              "ui rect round-trips");
        const auto& restoredText = restored.GetComponent<TextComponent>();
        Check(restoredText.Text == "Score: 42" && restoredText.Alignment == 1 &&
                  Near(restoredText.FontSize, 30.0f),
              "text component round-trips");
        const auto& restoredButton = restored.GetComponent<UIButton>();
        Check(restoredButton.Label == "Start" && !restoredButton.Interactable &&
                  Near(restoredButton.Size.x, 220.0f) && !restoredButton.Hovered &&
                  restoredButton.ClickCount == 0,
              "ui button fields round-trip and runtime state resets");
    }
    Check(found, "restored animated tilemap entity exists");
}

void TestM29UISystemInput() {
    using namespace engine;
    Scene scene;
    Entity canvas = scene.CreateEntity("Canvas");
    auto& canvasData = canvas.AddComponent<Canvas>();
    canvasData.ReferenceWidth = 1280.0f;
    canvasData.ReferenceHeight = 720.0f;

    Entity buttonEntity = scene.CreateEntity("HealButton");
    auto& buttonTransform = buttonEntity.AddComponent<Transform>();
    buttonTransform.Position = {100.0f, 100.0f, 0.0f};
    auto& button = buttonEntity.AddComponent<UIButton>();
    button.Label = "Heal";
    button.Size = {200.0f, 50.0f};
    Check(scene.SetParent(buttonEntity, canvas), "button parented to canvas");

    glm::vec2 topLeft;
    glm::vec2 scale;
    Entity resolvedCanvas;
    Check(UISystem::ResolveCanvasRect(scene, buttonEntity, topLeft, scale, &resolvedCanvas),
          "canvas child resolves layout");
    Check(Near(topLeft.x, 100.0f) && Near(topLeft.y, 100.0f) &&
              Near(scale.x, 1.0f) && resolvedCanvas == canvas,
          "direct child uses top-left pixel offset");

    UIInputState input;
    input.Pointer = {150.0f / 1280.0f, 120.0f / 720.0f};
    input.PointerDown = true;
    input.PointerPressed = true;
    UISystem::Update(scene, input);
    Check(button.Hovered && button.Pressed && !button.Clicked,
          "pointer press hovers and presses button");

    input.PointerPressed = false;
    input.PointerDown = false;
    input.PointerReleased = true;
    UISystem::Update(scene, input);
    Check(button.Clicked && button.ClickCount == 1 && !button.Pressed,
          "release inside button clicks once");

    input.PointerReleased = false;
    UISystem::Update(scene, input);
    Check(!button.Clicked && button.ClickCount == 1,
          "click flag clears on next update");

    input.Pointer = {10.0f / 1280.0f, 10.0f / 720.0f};
    input.PointerDown = true;
    input.PointerPressed = true;
    input.PointerReleased = true;
    UISystem::Update(scene, input);
    Check(!button.Hovered && button.ClickCount == 1, "outside pointer does not click");

    button.Interactable = false;
    input.Pointer = {150.0f / 1280.0f, 120.0f / 720.0f};
    input.PointerDown = true;
    input.PointerPressed = true;
    input.PointerReleased = true;
    UISystem::Update(scene, input);
    Check(!button.Hovered && button.ClickCount == 1,
          "non-interactable button ignores clicks");
    button.Interactable = true;

    // 巢狀 UI:父層位置與縮放會影響子孫版面。
    Entity panel = scene.CreateEntity("Panel");
    auto& panelTransform = panel.AddComponent<Transform>();
    panelTransform.Position = {100.0f, 100.0f, 0.0f};
    panelTransform.Scale = {2.0f, 2.0f};
    Check(scene.SetParent(panel, canvas), "panel parented to canvas");
    Entity child = scene.CreateEntity("Child");
    child.AddComponent<Transform>().Position = {10.0f, 20.0f, 0.0f};
    Check(scene.SetParent(child, panel), "child parented to panel");
    Check(UISystem::ResolveCanvasRect(scene, child, topLeft, scale),
          "nested canvas child resolves");
    Check(Near(topLeft.x, 120.0f) && Near(topLeft.y, 140.0f) &&
              Near(scale.x, 2.0f) && Near(scale.y, 2.0f),
          "nested layout accumulates position and scale");
}

void TestM30AnimationEventsAndStateMachine() {
    using namespace engine;
    const char* scriptPath = "animation-event-test.lua";
    const char* scriptSource = R"(
local Api = {}
function Api.OnCreate(self) end
function Api.OnUpdate(self, dt) end
function Api.OnAnimationEvent(self, clip, eventName)
    local textEntity = FindEntity("EventText")
    if textEntity then
        SetText(textEntity, clip .. ":" .. eventName)
    end
end
return Api
)";
    Check(FileSystem::WriteTextFile(scriptPath, scriptSource), "event script written");
    Check(ScriptSystem::Init(), "script system initializes for animation events");

    Scene scene;
    Entity hero = scene.CreateEntity("Hero");
    auto& sprite = hero.AddComponent<SpriteRenderer>();
    sprite.Columns = 4;
    sprite.Rows = 2;
    auto& animator = hero.AddComponent<Animator>();
    animator.Clips.clear();
    animator.Clips.push_back(AnimationClip{
        .Name = "Idle", .FirstFrame = 0, .FrameCount = 2, .FramesPerSecond = 4.0f,
        .Loop = true, .Events = {}});
    animator.Clips.push_back(AnimationClip{
        .Name = "Walk", .FirstFrame = 0, .FrameCount = 4, .FramesPerSecond = 8.0f,
        .Loop = true, .Events = {{1, "step"}}});
    animator.Clips.push_back(AnimationClip{
        .Name = "Attack", .FirstFrame = 4, .FrameCount = 4, .FramesPerSecond = 10.0f,
        .Loop = false, .Events = {{1, "hit"}}});
    animator.Transitions = {
        {"Idle", "Walk", "walk"},
        {"Walk", "Idle", "stop"},
        {"*", "Attack", "attack"},
        {"Attack", "Idle", ""},
    };
    hero.AddComponent<ScriptComponent>().ScriptPath = scriptPath;
    AnimationSystem::ApplyFrame(sprite, animator);

    Entity eventText = scene.CreateEntity("EventText");
    eventText.AddComponent<Transform>();
    eventText.AddComponent<TextComponent>().Text = "";

    ScriptSystem::Update(scene, 0.001f);
    AnimationSystem::Update(scene, 0.01f);
    Check(eventText.GetComponent<TextComponent>().Text.empty(),
          "no animation event before event frame");

    Check(AnimationSystem::Trigger(scene, hero, "walk"), "queue walk trigger");
    AnimationSystem::Update(scene, 0.01f);
    Check(AnimationSystem::GetCurrentClipName(animator) == "Walk" &&
              animator.CurrentFrame == 0,
          "trigger transitions Idle -> Walk");
    AnimationSystem::Update(scene, 0.3f);
    Check(eventText.GetComponent<TextComponent>().Text == "Walk:step",
          "Walk frame event reaches Lua OnAnimationEvent");

    Check(AnimationSystem::Trigger(scene, hero, "attack"), "queue attack trigger");
    AnimationSystem::Update(scene, 0.001f);
    Check(AnimationSystem::GetCurrentClipName(animator) == "Attack",
          "wildcard trigger transitions to Attack");
    AnimationSystem::Update(scene, 0.15f);
    Check(eventText.GetComponent<TextComponent>().Text == "Attack:hit",
          "Attack frame event reaches Lua OnAnimationEvent");

    AnimationSystem::Update(scene, 0.6f);
    Check(AnimationSystem::GetCurrentClipName(animator) == "Idle" &&
              animator.CurrentFrame == 0,
          "non-loop Attack auto transitions to Idle on finish");

    Check(AnimationSystem::PlayClip(scene, hero, "Walk"), "PlayClip switches immediately");
    ScriptSystem::Shutdown();
    std::error_code error;
    std::filesystem::remove(scriptPath, error);
}

void TestTilemapCollision() {
    using namespace engine;
    Scene scene;
    PhysicsSystem::Init({0.0f, -9.81f});

    Entity tilemapEntity = scene.CreateEntity("GroundTiles");
    auto& transform = tilemapEntity.AddComponent<Transform>();
    transform.Position = {0.0f, -1.0f, 0.0f};
    auto& tilemap = tilemapEntity.AddComponent<Tilemap>();
    tilemap.Width = 8;
    tilemap.Height = 1;
    tilemap.TileSize = 1.0f;
    tilemap.Tiles.assign(8, 0);

    Entity box = scene.CreateEntity("Box");
    auto& boxTransform = box.AddComponent<Transform>();
    boxTransform.Position = {0.0f, 3.0f, 0.0f};
    auto& rigidbody = box.AddComponent<Rigidbody2D>();
    rigidbody.Type = RigidbodyType::Dynamic;
    auto& collider = box.AddComponent<BoxCollider2D>();
    collider.Size = {0.5f, 0.5f};

    for (int i = 0; i < 180; ++i) {
        PhysicsSystem::Update(scene, 1.0f / 60.0f);
    }

    Check(tilemap.RuntimeBody != nullptr, "tilemap collision body is created");
    Check(boxTransform.Position.y > -0.6f, "box rests on tilemap, not through it");
    Check(boxTransform.Position.y < 1.0f, "box falls onto tilemap");

    PhysicsSystem::Shutdown();
}

} // namespace

int main() {
    engine::Log::Init();
    TestFrameUV();
    TestAnimationPlayback();
    TestSceneSerialization();
    TestTilemapCollision();
    TestM29UISystemInput();
    TestM30AnimationEventsAndStateMachine();

    if (g_Failures == 0) {
        std::printf("AnimationTilemapTests: all passed\n");
        return 0;
    }
    std::printf("AnimationTilemapTests: %d failure(s)\n", g_Failures);
    return 1;
}
