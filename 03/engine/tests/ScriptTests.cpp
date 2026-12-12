#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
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

const char* kScriptPath = "script-test.lua";

const char* kScriptSource = R"(
local time = 0.0
local result = {}

function result.OnCreate(entity)
    Log("script-test OnCreate")
end

function result.OnUpdate(entity, dt)
    time = time + dt
    local x, y, z = GetPosition(entity)
    SetPosition(entity, x + 1.0, y + 2.0, z)
    SetRotation(entity, time)
    SetScale(entity, 2.0, 3.0)
end

return result
)";

} // namespace

int main() {
    using namespace engine;

    Log::Init();

    Check(FileSystem::WriteTextFile(kScriptPath, kScriptSource), "test script written");

    Check(ScriptSystem::Init(), "script system initializes");
    Check(ScriptSystem::IsInitialized(), "script system reports initialized");

    Scene scene;
    Entity entity = scene.CreateEntity("Scripted");
    auto& transform = entity.AddComponent<Transform>();
    transform.Position = {0.5f, -0.5f, 0.0f};

    auto& script = entity.AddComponent<ScriptComponent>();
    script.ScriptPath = kScriptPath;

    ScriptSystem::Update(scene, 0.25f);
    Check(script.Started, "script started");
    Check(script.RuntimeRef >= 0, "script reference stored");
    Check(ScriptSystem::GetActiveScriptCount() == 1, "one active script");

    ScriptSystem::Update(scene, 0.25f);
    Check(Near(transform.Position.x, 1.5f), "OnUpdate adjusts X");
    Check(Near(transform.Position.y, 1.5f), "OnUpdate adjusts Y");
    Check(Near(transform.Rotation, 0.25f), "OnUpdate receives dt");
    Check(Near(transform.Scale.x, 2.0f) && Near(transform.Scale.y, 3.0f),
          "OnUpdate sets scale");

    scene.DestroyEntity(entity);
    ScriptSystem::Update(scene, 0.25f);
    Check(ScriptSystem::GetActiveScriptCount() == 0, "destroyed script is released");

    ScriptSystem::Shutdown();
    Check(!ScriptSystem::IsInitialized(), "script system shuts down");

    std::error_code ec;
    std::filesystem::remove(kScriptPath, ec);

    if (g_Failures == 0) {
        std::printf("ScriptTests: all passed\n");
        return 0;
    }

    std::printf("ScriptTests: %d failure(s)\n", g_Failures);
    return 1;
}
