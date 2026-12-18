#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/scene/systems/PhysicsSystem.h>
#include <engine/scene/systems/ScriptSystem.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <chrono>
#include <thread>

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

bool LogContains(const std::string& needle) {
    for (const engine::LogEntry& entry : engine::Log::GetHistory()) {
        if (entry.Message.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

void ResetPhysics() {
    engine::PhysicsSystem::Shutdown();
    engine::PhysicsSystem::Init({0.0f, -9.81f});
}

void Step(engine::Scene& scene, int frames) {
    for (int i = 0; i < frames; ++i) {
        engine::ScriptSystem::Update(scene, 1.0f / 60.0f);
        engine::PhysicsSystem::Update(scene, 1.0f / 60.0f);
    }
    // 再跑一次腳本更新,讓最後一次物理步進的事件被派發。
    engine::ScriptSystem::Update(scene, 1.0f / 60.0f);
}

entt::entity FindTag(engine::Scene& scene, const std::string& name) {
    for (auto [handle, tag] : scene.GetRegistry().view<engine::Tag>().each()) {
        if (tag.Name == name) {
            return handle;
        }
    }
    return entt::null;
}

const char* kCollisionScriptPath = "collision-script-test.lua";
const char* kCollisionScript = R"(
local T = {}
function T.OnCollisionEnter(self, other)
    Log("TEST_COLLISION_ENTER")
    SetScale(self, 2.0, 2.0)
end
function T.OnCollisionStay(self, other)
    Log("TEST_COLLISION_STAY")
end
function T.OnCollisionExit(self, other)
    Log("TEST_COLLISION_EXIT")
    SetScale(self, 3.0, 3.0)
end
function T.OnTriggerEnter(self, other)
    Log("TEST_TRIGGER_ENTER")
end
function T.OnTriggerStay(self, other)
    Log("TEST_TRIGGER_STAY")
end
function T.OnTriggerExit(self, other)
    Log("TEST_TRIGGER_EXIT")
end
return T
)";

void TestCollisionEnterStay() {
    using namespace engine;
    Log::ClearHistory();
    ResetPhysics();
    Scene scene;

    Entity ground = scene.CreateEntity("Ground");
    ground.AddComponent<Transform>().Position = {0.0f, 0.0f, 0.0f};
    auto& groundBody = ground.AddComponent<Rigidbody2D>();
    groundBody.Type = RigidbodyType::Static;
    auto& groundCollider = ground.AddComponent<BoxCollider2D>();
    groundCollider.Size = {4.0f, 0.5f};
    groundCollider.Friction = 0.6f;

    Entity box = scene.CreateEntity("Box");
    auto& transform = box.AddComponent<Transform>();
    transform.Position = {0.0f, 1.0f, 0.0f};
    auto& body = box.AddComponent<Rigidbody2D>();
    body.Type = RigidbodyType::Dynamic;
    auto& collider = box.AddComponent<BoxCollider2D>();
    collider.Size = {0.5f, 0.5f};
    collider.Restitution = 0.0f;
    auto& script = box.AddComponent<ScriptComponent>();
    script.ScriptPath = kCollisionScriptPath;

    Step(scene, 180);
    Check(LogContains("TEST_COLLISION_ENTER"), "OnCollisionEnter fired");
    Check(LogContains("TEST_COLLISION_STAY"), "OnCollisionStay fired");
    Check(!LogContains("TEST_COLLISION_EXIT"), "resting box has no Exit");
    Check(Near(transform.Scale.x, 2.0f) && Near(transform.Scale.y, 2.0f),
          "OnCollisionEnter callback modified entity");
    Check(transform.Position.y > -0.2f, "box rests on ground");
    PhysicsSystem::Shutdown();
}

void TestCollisionExit() {
    using namespace engine;
    Log::ClearHistory();
    ResetPhysics();
    Scene scene;

    Entity ground = scene.CreateEntity("BouncyGround");
    ground.AddComponent<Transform>().Position = {0.0f, 0.0f, 0.0f};
    auto& groundBody = ground.AddComponent<Rigidbody2D>();
    groundBody.Type = RigidbodyType::Static;
    auto& groundCollider = ground.AddComponent<BoxCollider2D>();
    groundCollider.Size = {4.0f, 0.5f};
    groundCollider.Restitution = 0.95f;

    Entity box = scene.CreateEntity("BouncyBox");
    auto& transform = box.AddComponent<Transform>();
    transform.Position = {0.0f, 2.0f, 0.0f};
    auto& body = box.AddComponent<Rigidbody2D>();
    body.Type = RigidbodyType::Dynamic;
    auto& collider = box.AddComponent<BoxCollider2D>();
    collider.Size = {0.5f, 0.5f};
    collider.Restitution = 0.95f;
    auto& script = box.AddComponent<ScriptComponent>();
    script.ScriptPath = kCollisionScriptPath;

    Step(scene, 300);
    Check(LogContains("TEST_COLLISION_ENTER"), "bouncy box Enter fired");
    Check(LogContains("TEST_COLLISION_EXIT"), "bouncy box Exit fired");
    Check(Near(transform.Scale.x, 3.0f), "OnCollisionExit callback ran");
    PhysicsSystem::Shutdown();
}

void TestTriggerCallbacks() {
    using namespace engine;
    Log::ClearHistory();
    ResetPhysics();
    Scene scene;

    Entity trigger = scene.CreateEntity("Trigger");
    trigger.AddComponent<Transform>().Position = {0.0f, 0.5f, 0.0f};
    auto& triggerBody = trigger.AddComponent<Rigidbody2D>();
    triggerBody.Type = RigidbodyType::Static;
    auto& triggerCollider = trigger.AddComponent<BoxCollider2D>();
    triggerCollider.Size = {2.0f, 0.2f};
    triggerCollider.IsTrigger = true;

    Entity box = scene.CreateEntity("FallingBox");
    box.AddComponent<Transform>().Position = {0.0f, 2.0f, 0.0f};
    auto& body = box.AddComponent<Rigidbody2D>();
    body.Type = RigidbodyType::Dynamic;
    auto& collider = box.AddComponent<BoxCollider2D>();
    collider.Size = {0.3f, 0.3f};
    auto& script = box.AddComponent<ScriptComponent>();
    script.ScriptPath = kCollisionScriptPath;

    Step(scene, 240);
    Check(LogContains("TEST_TRIGGER_ENTER"), "OnTriggerEnter fired for sensor");
    Check(LogContains("TEST_TRIGGER_STAY"), "OnTriggerStay fired for sensor");
    Check(LogContains("TEST_TRIGGER_EXIT"), "OnTriggerExit fired for sensor");
    Check(!LogContains("TEST_COLLISION_ENTER"),
          "sensor contacts use OnTrigger callbacks, not OnCollision");
    Check(box.GetComponent<Transform>().Position.y < 0.2f,
          "sensor does not block the falling box");
    PhysicsSystem::Shutdown();
}

const char* kEntityApiScriptPath = "entity-api-test.lua";
const char* kEntityApiScript = R"(
local Api = {}
function Api.OnCreate(self)
    local target = FindEntity("ToDestroy")
    if target then
        Destroy(target)
    end
    local bullet = Spawn("Bullet", 0.5, 0.25, 2.0)
    SetTag(bullet, "Projectile")
    SetVelocity(bullet, 1.0, 0.0)
    apiBullet = bullet
    apiSelf = self
    Log("TEST_API " .. GetTag(self) .. " " .. GetTag(bullet) .. " " ..
        tostring(HasComponent(bullet, "Transform")) .. " " ..
        tostring(HasComponent(bullet, "Rigidbody2D")) .. " " ..
        tostring(FindEntity("Projectile") == bullet))
end
function Api.OnUpdate(self, dt)
    if not apiChecked then
        apiChecked = true
        -- Destroy 為延遲刪除:下一次 ScriptSystem::Update 前已生效。
        Log("TEST_API_DESTROY " .. tostring(FindEntity("ToDestroy") == nil))
    end
end
return Api
)";

void TestEntityApi() {
    using namespace engine;
    Log::ClearHistory();
    Scene scene;

    Entity target = scene.CreateEntity("ToDestroy");
    target.AddComponent<Transform>();

    Entity controller = scene.CreateEntity("Controller");
    controller.AddComponent<Transform>();
    auto& script = controller.AddComponent<ScriptComponent>();
    script.ScriptPath = kEntityApiScriptPath;

    ScriptSystem::Update(scene, 1.0f / 60.0f);
    ScriptSystem::Update(scene, 1.0f / 60.0f);

    Check(FindTag(scene, "ToDestroy") == entt::null, "Destroy removes entity");
    const entt::entity bullet = FindTag(scene, "Projectile");
    Check(FindTag(scene, "Controller") != entt::null, "controller still exists");
    Check(bullet != entt::null, "Spawn + SetTag creates entity");
    if (bullet != entt::null) {
        Entity bulletEntity{bullet, &scene};
        const auto& transform = bulletEntity.GetComponent<Transform>();
        Check(Near(transform.Position.x, 0.5f) && Near(transform.Position.y, 0.25f) &&
                  Near(transform.Position.z, 2.0f),
              "Spawn positions entity");
    }
    Check(LogContains("TEST_API Controller Projectile true false true"),
          "entity API Lua results");
    Check(LogContains("TEST_API_DESTROY true"), "deferred Destroy visible next update");
}

void TestDemoScript() {
    using namespace engine;
    Log::ClearHistory();
    ResetPhysics();
    Scene scene;

    Entity ground = scene.CreateEntity("Ground");
    auto& groundTransform = ground.AddComponent<Transform>();
    groundTransform.Position = {0.0f, -0.92f, 0.5f};
    auto& groundBody = ground.AddComponent<Rigidbody2D>();
    groundBody.Type = RigidbodyType::Static;
    auto& groundCollider = ground.AddComponent<BoxCollider2D>();
    groundCollider.Size = {3.6f, 0.12f};
    groundCollider.Friction = 0.6f;

    Entity trigger = scene.CreateEntity("GemTrigger");
    auto& triggerTransform = trigger.AddComponent<Transform>();
    triggerTransform.Position = {0.7f, -0.25f, 0.6f};
    auto& triggerBody = trigger.AddComponent<Rigidbody2D>();
    triggerBody.Type = RigidbodyType::Static;
    auto& triggerCollider = trigger.AddComponent<BoxCollider2D>();
    triggerCollider.Size = {0.9f, 1.1f};
    triggerCollider.IsTrigger = true;

    Entity bonus = scene.CreateEntity("Bonus");
    bonus.AddComponent<Transform>().Position = {0.7f, -0.25f, 0.8f};

    auto addCrate = [&scene](const char* name, float x) {
        Entity crate = scene.CreateEntity(name);
        crate.AddComponent<Transform>().Position = {x, 0.95f, 1.0f};
        auto& body = crate.AddComponent<Rigidbody2D>();
        body.Type = RigidbodyType::Dynamic;
        body.FixedRotation = true;
        auto& collider = crate.AddComponent<BoxCollider2D>();
        collider.Size = {0.22f, 0.22f};
        collider.Friction = 0.6f;
        collider.Restitution = 0.0f;
        auto& script = crate.AddComponent<ScriptComponent>();
        script.ScriptPath = "scripts/collision_demo.lua";
    };
    addCrate("CrateA", -0.8f);
    addCrate("CrateB", 0.7f);

    Step(scene, 300);
    Check(LogContains("OnCreate: CrateA has Rigidbody2D=true"),
          "demo script OnCreate ran for CrateA");
    Check(LogContains("OnCollisionEnter: CrateA hit Ground"),
          "demo CrateA lands on Ground with OnCollisionEnter");
    Check(LogContains("OnTriggerEnter: CrateB entered GemTrigger"),
          "demo CrateB enters GemTrigger with OnTriggerEnter");
    Check(LogContains("FindEntity('Bonus') + Destroy queued"),
          "demo FindEntity + Destroy ran");
    Check(LogContains("Spawn + SetTag: SpawnedByLua"),
          "demo Spawn + SetTag ran");
    Check(FindTag(scene, "Bonus") == entt::null, "demo Bonus removed");
    Check(FindTag(scene, "CrateB") == entt::null, "demo CrateB removed");
    Check(FindTag(scene, "SpawnedByLua") != entt::null,
          "demo spawned entity persists in scene");
    PhysicsSystem::Shutdown();
}

const char* kPhysicsApiScriptPath = "physics-api-test.lua";
const char* kPhysicsApiScript = R"(
local Api = {}
function Api.OnCreate(self)
    Listen("Ping", function(value) Log("TEST_EVENT " .. tostring(value)) end)
    Emit("Ping", "ok")
    After(0.01, function() Log("TEST_TIMER") end)
    local enemies = FindEntitiesByTag("Enemy")
    Log("TEST_FIND_TAG " .. tostring(#enemies))
end
function Api.OnUpdate(self, dt)
    if not physicsChecked then
        physicsChecked = true
        local vx, vy = GetVelocity(self)
        Log("TEST_VELOCITY " .. tostring(type(vx)) .. " " .. tostring(type(vy)))
        ApplyImpulse(self, 1.0, 0.0)
        ApplyForce(self, 0.0, 1.0)
        SetGravityScale(self, 0.5)
        local hit = Raycast(-3.0, 0.0, 1.0, 0.0, 10.0)
        Log("TEST_RAYCAST " .. tostring(hit ~= nil and hit.entity ~= nil))
        local overlaps = OverlapCircle(0.0, 0.0, 5.0)
        Log("TEST_OVERLAP " .. tostring(#overlaps >= 1))
        Log("TEST_PHYSICS_API ok")
    end
    if not destroyQueued then
        destroyQueued = true
        Destroy(self)
    end
end
function Api.OnDestroy(self)
    Log("TEST_ONDESTROY")
end
return Api
)";

void TestPhysicsApiTimersEvents() {
    using namespace engine;
    Log::ClearHistory();
    ResetPhysics();
    Scene scene;

    Entity target = scene.CreateEntity("PhysicsTarget");
    target.AddComponent<Transform>();
    target.AddComponent<Rigidbody2D>().Type = RigidbodyType::Static;
    auto& targetCollider = target.AddComponent<BoxCollider2D>();
    targetCollider.Size = {4.0f, 0.1f};

    for (int i = 0; i < 2; ++i) {
        Entity enemy = scene.CreateEntity("Enemy");
        enemy.AddComponent<Transform>();
    }

    Entity actor = scene.CreateEntity("PhysicsActor");
    actor.AddComponent<Transform>().Position = {0.0f, 2.0f, 0.0f};
    actor.AddComponent<Rigidbody2D>().Type = RigidbodyType::Dynamic;
    actor.AddComponent<BoxCollider2D>().Size = {0.5f, 0.5f};
    actor.AddComponent<ScriptComponent>().ScriptPath = kPhysicsApiScriptPath;

    Step(scene, 20);
    Check(LogContains("TEST_EVENT ok"), "Listen/Emit dispatches event");
    Check(LogContains("TEST_TIMER"), "After timer fires");
    Check(LogContains("TEST_FIND_TAG 2"), "FindEntitiesByTag returns all matches");
    Check(LogContains("TEST_VELOCITY number number"), "GetVelocity returns numbers");
    Check(LogContains("TEST_RAYCAST true"), "Raycast hits physics target");
    Check(LogContains("TEST_OVERLAP true"), "OverlapCircle finds entities");
    Check(LogContains("TEST_PHYSICS_API ok"), "impulse/force/gravity APIs run");
    Check(LogContains("TEST_ONDESTROY"), "OnDestroy runs when entity is destroyed");
    Check(!actor.IsValid(), "script can destroy its own entity");
    PhysicsSystem::Shutdown();
}

const char* kHotReloadScriptPath = "hot-reload-test.lua";
const char* kHotReloadScriptV1 = R"(
local Api = {}
function Api.OnCreate(self) Log("TEST_HOT_V1") end
function Api.OnDestroy(self) Log("TEST_HOT_DESTROY") end
function Api.OnUpdate(self, dt) end
return Api
)";
const char* kHotReloadScriptV2 = R"(
local Api = {}
function Api.OnCreate(self) Log("TEST_HOT_V2") end
function Api.OnDestroy(self) Log("TEST_HOT_DESTROY") end
function Api.OnUpdate(self, dt) end
return Api
)";

void TestScriptHotReload() {
    using namespace engine;
    Log::ClearHistory();
    Check(FileSystem::WriteTextFile(kHotReloadScriptPath, kHotReloadScriptV1),
          "hot reload v1 script written");
    Scene scene;
    Entity entity = scene.CreateEntity("HotReload");
    entity.AddComponent<Transform>();
    entity.AddComponent<ScriptComponent>().ScriptPath = kHotReloadScriptPath;

    ScriptSystem::Update(scene, 1.0f / 60.0f);
    Check(LogContains("TEST_HOT_V1"), "initial script version runs");
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    Check(FileSystem::WriteTextFile(kHotReloadScriptPath, kHotReloadScriptV2),
          "hot reload v2 script written");
    ScriptSystem::Update(scene, 1.0f / 60.0f);
    Check(LogContains("TEST_HOT_DESTROY"), "hot reload calls OnDestroy first");
    Check(LogContains("TEST_HOT_V2"), "hot reload runs new OnCreate");
}

void TestTriggerSerialization() {
    using namespace engine;

    Scene source;
    Entity trigger = source.CreateEntity("SerializedTrigger");
    trigger.AddComponent<Transform>().Position = {1.0f, 2.0f, 0.0f};
    auto& body = trigger.AddComponent<Rigidbody2D>();
    body.Type = RigidbodyType::Static;
    auto& collider = trigger.AddComponent<BoxCollider2D>();
    collider.Size = {1.5f, 0.75f};
    collider.IsTrigger = true;

    std::string text;
    SceneSerializer sourceSerializer(source);
    Check(sourceSerializer.SerializeToString(text), "scene with trigger serializes");

    Scene loaded;
    SceneSerializer loadedSerializer(loaded);
    Check(loadedSerializer.DeserializeFromString(text), "scene with trigger deserializes");
    bool found = false;
    for (auto [handle, loadedCollider] :
         loaded.GetRegistry().view<BoxCollider2D>().each()) {
        (void)handle;
        found = loadedCollider.IsTrigger && Near(loadedCollider.Size.x, 1.5f) &&
                Near(loadedCollider.Size.y, 0.75f);
    }
    Check(found, "IsTrigger and collider size survive serialization round-trip");
}

} // namespace

int main() {
    using namespace engine;
    Log::Init();

    Check(FileSystem::WriteTextFile(kCollisionScriptPath, kCollisionScript),
          "collision test script written");
    Check(FileSystem::WriteTextFile(kEntityApiScriptPath, kEntityApiScript),
          "entity API test script written");
    Check(FileSystem::WriteTextFile(kPhysicsApiScriptPath, kPhysicsApiScript),
          "physics API test script written");

    Check(ScriptSystem::Init(), "script system initializes");
    TestCollisionEnterStay();
    TestCollisionExit();
    TestTriggerCallbacks();
    TestEntityApi();
    TestPhysicsApiTimersEvents();
    TestScriptHotReload();
    TestDemoScript();
    TestTriggerSerialization();
    ScriptSystem::Shutdown();

    std::error_code error;
    std::filesystem::remove(kCollisionScriptPath, error);
    std::filesystem::remove(kEntityApiScriptPath, error);
    std::filesystem::remove(kPhysicsApiScriptPath, error);
    std::filesystem::remove(kHotReloadScriptPath, error);

    if (g_Failures == 0) {
        std::printf("CollisionScriptTests: all passed\n");
        return 0;
    }
    std::printf("CollisionScriptTests: %d failure(s)\n", g_Failures);
    return 1;
}
