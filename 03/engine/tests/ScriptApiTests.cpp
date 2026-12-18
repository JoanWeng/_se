#include <engine/FileSystem.h>
#include <engine/Input.h>
#include <engine/KeyCodes.h>
#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/systems/AnimationSystem.h>
#include <engine/scene/systems/ScriptSystem.h>

#include <cmath>
#include <cstdio>
#include <filesystem>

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

const char* kScriptPath = "script-api-test.lua";

const char* kScriptSource = R"(
local result = {}
function result.OnCreate(entity)
    local sound = PlaySound("sounds/click.wav", 0.25, false)
    PauseSound(sound)
    ResumeSound(sound)
    SetSoundVolume(sound, 0.5)
    StopSound(sound)
    PlayAnimation(entity, "Walk")
    SetAnimationTrigger(entity, "walk")
    PlayAudio(entity)
    StopAudio(entity)
    SetAudioVolume(entity, 0.75)
    local hudText = FindEntity("HudText")
    if hudText then
        SetText(hudText, "Score: 7")
        if GetText(hudText) ~= "Score: 7" then
            SetText(hudText, "text-api-failed")
        end
    end
    WasButtonClicked("Heal +10")
    IsSoundPlaying(sound)
    IsAudioPlaying(entity)
end
function result.OnUpdate(entity, dt)
    if Input.IsKeyDown("D") then
        local x, y, z = GetPosition(entity)
        SetPosition(entity, x + 1.0, y, z)
    end
end
return result
)";

} // namespace

int main() {
    using namespace engine;
    Log::Init();

    Check(Input::KeyFromName("A") == KeyCode::A, "KeyFromName A");
    Check(Input::KeyFromName("d") == KeyCode::D, "KeyFromName lowercase");
    Check(Input::KeyFromName("Space") == KeyCode::Space, "KeyFromName Space");
    Check(Input::KeyFromName("Left") == KeyCode::Left, "KeyFromName Left");
    Check(Input::KeyFromName("F5") == KeyCode::F5, "KeyFromName F5");
    Check(Input::KeyFromName("1") == KeyCode::D1, "KeyFromName digit");
    Check(Input::KeyFromName("Shift") == KeyCode::LeftShift, "KeyFromName Shift");
    Check(Input::KeyFromName("not-a-key") == KeyCode::Unknown,
          "KeyFromName unknown returns Unknown");
    Check(!Input::IsKeyDown(KeyCode::A), "Input.IsKeyDown safe without window");
    Check(!Input::IsMouseButtonDown(MouseButton::Left),
          "Input.IsMouseButtonDown safe without window");

    Check(FileSystem::WriteTextFile(kScriptPath, kScriptSource), "test script written");
    Check(ScriptSystem::Init(), "script system initializes");

    Scene scene;
    Entity entity = scene.CreateEntity("LuaApiEntity");
    auto& transform = entity.AddComponent<Transform>();
    transform.Position = {0.0f, 0.0f, 0.0f};
    auto& sprite = entity.AddComponent<SpriteRenderer>();
    sprite.Columns = 4;
    sprite.Rows = 2;
    auto& animator = entity.AddComponent<Animator>();
    animator.Clips.clear();
    animator.Clips.push_back(AnimationClip{
        .Name = "Idle", .FirstFrame = 0, .FrameCount = 2, .FramesPerSecond = 4.0f,
        .Loop = true, .Events = {}});
    animator.Clips.push_back(AnimationClip{
        .Name = "Walk", .FirstFrame = 2, .FrameCount = 2, .FramesPerSecond = 8.0f,
        .Loop = true, .Events = {}});
    animator.CurrentClip = 0;
    auto& script = entity.AddComponent<ScriptComponent>();
    script.ScriptPath = kScriptPath;

    Entity hudText = scene.CreateEntity("HudText");
    hudText.AddComponent<Transform>();
    hudText.AddComponent<TextComponent>().Text = "Score: 0";
    ScriptSystem::Update(scene, 0.016f);
    Check(script.Started, "script started");
    Check(hudText.GetComponent<TextComponent>().Text == "Score: 7",
          "Lua SetText/GetText updates TextComponent");
    Check(animator.QueuedTriggers.size() == 1 &&
              animator.QueuedTriggers[0] == "walk",
          "Lua SetAnimationTrigger queues trigger");
    Check(ScriptSystem::GetActiveScriptCount() == 1, "one active script");
    Check(animator.CurrentClip == 1, "PlayAnimation selects named clip");
    Check(animator.CurrentFrame == 2, "PlayAnimation resets to clip first frame");
    Check(animator.Playing, "PlayAnimation enables playback");
    const glm::vec4 expected = AnimationSystem::GetFrameUV(2, 4, 2);
    Check(Near(sprite.TexCoords.x, expected.x) && Near(sprite.TexCoords.y, expected.y),
          "PlayAnimation applies sprite UV immediately");

    // PlaySound 在未初始化音訊裝置時必須安全 no-op;Input 在無視窗時為 false。
    ScriptSystem::Update(scene, 0.016f);
    Check(Near(transform.Position.x, 0.0f),
          "script does not move when key is not down");

    // 對沒有 Animator 的 Entity 呼叫 PlayAnimation 不應崩潰或改變腳本狀態。
    Entity plain = scene.CreateEntity("Plain");
    plain.AddComponent<Transform>();
    auto& plainScript = plain.AddComponent<ScriptComponent>();
    plainScript.ScriptPath = kScriptPath;
    ScriptSystem::Update(scene, 0.016f);
    Check(plainScript.Started, "PlayAnimation on entity without Animator is safe");
    Check(ScriptSystem::GetActiveScriptCount() == 2, "both scripts stay active");
    Check(animator.CurrentClip == 1, "missing clip call did not disturb animator");

    ScriptSystem::Shutdown();

    std::error_code error;
    std::filesystem::remove(kScriptPath, error);

    if (g_Failures == 0) {
        std::printf("ScriptApiTests: all passed\n");
        return 0;
    }
    std::printf("ScriptApiTests: %d failure(s)\n", g_Failures);
    return 1;
}
