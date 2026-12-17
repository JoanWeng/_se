#include <engine/scene/systems/ScriptSystem.h>

#include <engine/FileSystem.h>
#include <engine/Input.h>
#include <engine/audio/AudioEngine.h>
#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>
#include <engine/scene/systems/AnimationSystem.h>
#include <engine/scene/systems/PhysicsSystem.h>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include <box2d/box2d.h>

namespace engine {

namespace {

lua_State* s_Lua = nullptr;
Scene* s_Scene = nullptr;
std::unordered_map<entt::entity, int> s_EntityRefs;
std::vector<entt::entity> s_PendingDestroy;

entt::entity ToEntity(lua_State* L, int index) {
    const lua_Integer value = luaL_checkinteger(L, index);
    return static_cast<entt::entity>(static_cast<entt::id_type>(value));
}

Transform* GetTransform(lua_State* L, int index) {
    if (!s_Scene) {
        return nullptr;
    }

    const entt::entity handle = ToEntity(L, index);
    if (!s_Scene->GetRegistry().valid(handle)) {
        return nullptr;
    }

    return s_Scene->GetRegistry().try_get<Transform>(handle);
}

int LuaLog(lua_State* L) {
    const char* message = luaL_checkstring(L, 1);
    ENGINE_CORE_INFO("[Lua] {}", message);
    return 0;
}

int LuaGetPosition(lua_State* L) {
    Transform* transform = GetTransform(L, 1);
    const glm::vec3 position = transform ? transform->Position : glm::vec3{0.0f};
    lua_pushnumber(L, position.x);
    lua_pushnumber(L, position.y);
    lua_pushnumber(L, position.z);
    return 3;
}

int LuaSetPosition(lua_State* L) {
    Transform* transform = GetTransform(L, 1);
    if (transform) {
        transform->Position = {static_cast<float>(luaL_checknumber(L, 2)),
                               static_cast<float>(luaL_checknumber(L, 3)),
                               static_cast<float>(luaL_optnumber(L, 4, transform->Position.z))};
    }
    return 0;
}

int LuaGetRotation(lua_State* L) {
    Transform* transform = GetTransform(L, 1);
    lua_pushnumber(L, transform ? transform->Rotation : 0.0);
    return 1;
}

int LuaSetRotation(lua_State* L) {
    Transform* transform = GetTransform(L, 1);
    if (transform) {
        transform->Rotation = static_cast<float>(luaL_checknumber(L, 2));
    }
    return 0;
}

int LuaSetScale(lua_State* L) {
    Transform* transform = GetTransform(L, 1);
    if (transform) {
        transform->Scale = {static_cast<float>(luaL_checknumber(L, 2)),
                            static_cast<float>(luaL_checknumber(L, 3))};
    }
    return 0;
}

int LuaInputIsKeyDown(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    lua_pushboolean(L, Input::IsKeyDown(Input::KeyFromName(name)) ? 1 : 0);
    return 1;
}

int LuaInputIsMouseButtonDown(lua_State* L) {
    int button = 0;
    if (lua_isnumber(L, 1)) {
        button = static_cast<int>(luaL_checkinteger(L, 1));
    } else {
        std::string name = luaL_checkstring(L, 1);
        std::transform(name.begin(), name.end(), name.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (name == "left") {
            button = static_cast<int>(MouseButton::Left);
        } else if (name == "right") {
            button = static_cast<int>(MouseButton::Right);
        } else if (name == "middle") {
            button = static_cast<int>(MouseButton::Middle);
        } else {
            button = -1;
        }
    }
    const bool down =
        button >= 0 && Input::IsMouseButtonDown(static_cast<MouseButton>(button));
    lua_pushboolean(L, down ? 1 : 0);
    return 1;
}

int LuaInputMouseX(lua_State* L) {
    lua_pushnumber(L, Input::MouseX());
    return 1;
}

int LuaInputMouseY(lua_State* L) {
    lua_pushnumber(L, Input::MouseY());
    return 1;
}

int LuaPlaySound(lua_State* L) {
    const char* path = luaL_checkstring(L, 1);
    const float volume = static_cast<float>(luaL_optnumber(L, 2, 1.0));
    const bool loop = lua_toboolean(L, 3) != 0;
    if (AudioEngine::IsInitialized()) {
        AudioEngine::PlaySound(path, volume, loop);
    }
    return 0;
}

int PushEntityOrNil(lua_State* L, entt::entity handle) {
    if (handle == entt::null) {
        lua_pushnil(L);
    } else {
        lua_pushinteger(L, static_cast<lua_Integer>(entt::to_integral(handle)));
    }
    return 1;
}

bool IsValidEntity(entt::entity handle) {
    return s_Scene != nullptr && s_Scene->GetRegistry().valid(handle);
}

int LuaFindEntity(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    if (!s_Scene) {
        lua_pushnil(L);
        return 1;
    }
    for (auto [handle, tag] : s_Scene->GetRegistry().view<Tag>().each()) {
        if (tag.Name == name) {
            return PushEntityOrNil(L, handle);
        }
    }
    lua_pushnil(L);
    return 1;
}

int LuaSpawn(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    if (!s_Scene) {
        lua_pushnil(L);
        return 1;
    }
    const float x = static_cast<float>(luaL_optnumber(L, 2, 0.0));
    const float y = static_cast<float>(luaL_optnumber(L, 3, 0.0));
    const float z = static_cast<float>(luaL_optnumber(L, 4, 0.0));

    Entity entity = s_Scene->CreateEntity(name);
    auto& transform = entity.AddComponent<Transform>();
    transform.Position = {x, y, z};
    return PushEntityOrNil(L, entity.GetHandle());
}

int LuaDestroy(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    if (IsValidEntity(handle)) {
        s_PendingDestroy.push_back(handle);
    }
    return 0;
}

int LuaGetTag(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    const auto* tag = IsValidEntity(handle)
                          ? s_Scene->GetRegistry().try_get<Tag>(handle)
                          : nullptr;
    lua_pushstring(L, tag != nullptr ? tag->Name.c_str() : "");
    return 1;
}

int LuaSetTag(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    const char* name = luaL_checkstring(L, 2);
    if (IsValidEntity(handle)) {
        s_Scene->GetRegistry().emplace_or_replace<Tag>(handle, Tag{name});
    }
    return 0;
}

int LuaHasComponent(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    std::string name = luaL_checkstring(L, 2);
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    bool has = false;
    if (IsValidEntity(handle)) {
        auto& registry = s_Scene->GetRegistry();
        if (name == "transform") {
            has = registry.all_of<Transform>(handle);
        } else if (name == "spriterenderer") {
            has = registry.all_of<SpriteRenderer>(handle);
        } else if (name == "animator") {
            has = registry.all_of<Animator>(handle);
        } else if (name == "rigidbody2d") {
            has = registry.all_of<Rigidbody2D>(handle);
        } else if (name == "boxcollider2d") {
            has = registry.all_of<BoxCollider2D>(handle);
        } else if (name == "audiosource") {
            has = registry.all_of<AudioSource>(handle);
        } else if (name == "audiolistener") {
            has = registry.all_of<AudioListener>(handle);
        } else if (name == "tilemap") {
            has = registry.all_of<Tilemap>(handle);
        } else if (name == "scriptcomponent") {
            has = registry.all_of<ScriptComponent>(handle);
        } else if (name == "cameracomponent") {
            has = registry.all_of<CameraComponent>(handle);
        }
    }
    lua_pushboolean(L, has ? 1 : 0);
    return 1;
}

int LuaGetScale(lua_State* L) {
    Transform* transform = GetTransform(L, 1);
    const glm::vec2 scale = transform ? transform->Scale : glm::vec2{1.0f};
    lua_pushnumber(L, scale.x);
    lua_pushnumber(L, scale.y);
    return 2;
}

int LuaSetVelocity(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    if (!IsValidEntity(handle)) {
        return 0;
    }
    auto* rigidbody = s_Scene->GetRegistry().try_get<Rigidbody2D>(handle);
    if (rigidbody == nullptr || rigidbody->RuntimeBody == nullptr) {
        return 0;
    }
    auto* body = static_cast<b2Body*>(rigidbody->RuntimeBody);
    body->SetLinearVelocity(b2Vec2(static_cast<float>(luaL_checknumber(L, 2)),
                                   static_cast<float>(luaL_checknumber(L, 3))));
    return 0;
}

int LuaPlayAnimation(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    const char* name = luaL_checkstring(L, 2);
    if (!s_Scene || !s_Scene->GetRegistry().valid(handle)) {
        return 0;
    }
    auto& registry = s_Scene->GetRegistry();
    auto* animator = registry.try_get<Animator>(handle);
    if (!animator) {
        return 0;
    }
    for (std::size_t i = 0; i < animator->Clips.size(); ++i) {
        if (animator->Clips[i].Name == name) {
            animator->CurrentClip = static_cast<int>(i);
            animator->CurrentFrame = animator->Clips[i].FirstFrame;
            animator->Time = 0.0f;
            animator->Playing = true;
            if (const auto* sprite = registry.try_get<SpriteRenderer>(handle)) {
                AnimationSystem::ApplyFrame(*sprite, *animator);
            }
            return 0;
        }
    }
    ENGINE_CORE_WARN("[Lua] Animation clip '{}' not found", name);
    return 0;
}

void RegisterApi(lua_State* L) {
    lua_register(L, "Log", LuaLog);
    lua_register(L, "GetPosition", LuaGetPosition);
    lua_register(L, "SetPosition", LuaSetPosition);
    lua_register(L, "GetRotation", LuaGetRotation);
    lua_register(L, "SetRotation", LuaSetRotation);
    lua_register(L, "SetScale", LuaSetScale);
    lua_register(L, "PlaySound", LuaPlaySound);
    lua_register(L, "PlayAnimation", LuaPlayAnimation);
    lua_register(L, "FindEntity", LuaFindEntity);
    lua_register(L, "Spawn", LuaSpawn);
    lua_register(L, "Destroy", LuaDestroy);
    lua_register(L, "GetTag", LuaGetTag);
    lua_register(L, "SetTag", LuaSetTag);
    lua_register(L, "HasComponent", LuaHasComponent);
    lua_register(L, "GetScale", LuaGetScale);
    lua_register(L, "SetVelocity", LuaSetVelocity);

    lua_newtable(L);
    lua_pushcfunction(L, LuaInputIsKeyDown);
    lua_setfield(L, -2, "IsKeyDown");
    lua_pushcfunction(L, LuaInputIsMouseButtonDown);
    lua_setfield(L, -2, "IsMouseButtonDown");
    lua_pushcfunction(L, LuaInputMouseX);
    lua_setfield(L, -2, "MouseX");
    lua_pushcfunction(L, LuaInputMouseY);
    lua_setfield(L, -2, "MouseY");
    lua_setglobal(L, "Input");
}

void ReportError(const std::string& context) {
    ENGINE_CORE_ERROR("Script error ({}): {}", context, lua_tostring(s_Lua, -1));
    lua_pop(s_Lua, 1);
}

bool StartScript(entt::entity handle, ScriptComponent& script) {
    const std::string path = FileSystem::ResolveAssetPath(script.ScriptPath);
    if (luaL_loadfile(s_Lua, path.c_str()) != LUA_OK) {
        ReportError(path);
        script.Started = true;
        return false;
    }

    if (lua_pcall(s_Lua, 0, 1, 0) != LUA_OK) {
        ReportError(path);
        script.Started = true;
        return false;
    }

    if (!lua_istable(s_Lua, -1)) {
        ENGINE_CORE_ERROR("Script '{}' must return a table", path);
        lua_pop(s_Lua, 1);
        script.Started = true;
        return false;
    }

    script.RuntimeRef = luaL_ref(s_Lua, LUA_REGISTRYINDEX);
    script.Started = true;
    s_EntityRefs[handle] = script.RuntimeRef;

    lua_rawgeti(s_Lua, LUA_REGISTRYINDEX, script.RuntimeRef);
    lua_getfield(s_Lua, -1, "OnCreate");
    if (lua_isfunction(s_Lua, -1)) {
        lua_pushinteger(s_Lua, static_cast<lua_Integer>(handle));
        if (lua_pcall(s_Lua, 1, 0, 0) != LUA_OK) {
            ReportError(path + " OnCreate");
        }
    } else {
        lua_pop(s_Lua, 1);
    }
    lua_pop(s_Lua, 1);

    ENGINE_CORE_INFO("Script loaded: {}", script.ScriptPath);
    return true;
}

void PurgeDestroyedEntities(Scene& scene) {
    auto& registry = scene.GetRegistry();
    for (auto it = s_EntityRefs.begin(); it != s_EntityRefs.end();) {
        if (registry.valid(it->first)) {
            ++it;
            continue;
        }

        luaL_unref(s_Lua, LUA_REGISTRYINDEX, it->second);
        it = s_EntityRefs.erase(it);
    }
}

const char* CollisionCallbackName(bool trigger, CollisionPhase phase) {
    if (trigger) {
        switch (phase) {
        case CollisionPhase::Enter:
            return "OnTriggerEnter";
        case CollisionPhase::Stay:
            return "OnTriggerStay";
        case CollisionPhase::Exit:
            return "OnTriggerExit";
        }
    }
    switch (phase) {
    case CollisionPhase::Enter:
        return "OnCollisionEnter";
    case CollisionPhase::Stay:
        return "OnCollisionStay";
    case CollisionPhase::Exit:
        return "OnCollisionExit";
    }
    return "OnCollisionEnter";
}

void DispatchCollision(entt::entity self, entt::entity other, CollisionPhase phase,
                       bool trigger) {
    if (!s_Lua || !s_Scene) {
        return;
    }
    auto* script = s_Scene->GetRegistry().try_get<ScriptComponent>(self);
    if (script == nullptr || !script->Started || script->RuntimeRef < 0) {
        return;
    }

    const char* callback = CollisionCallbackName(trigger, phase);
    lua_rawgeti(s_Lua, LUA_REGISTRYINDEX, script->RuntimeRef);
    lua_getfield(s_Lua, -1, callback);
    if (lua_isfunction(s_Lua, -1)) {
        lua_pushinteger(s_Lua, static_cast<lua_Integer>(entt::to_integral(self)));
        lua_pushinteger(s_Lua, static_cast<lua_Integer>(entt::to_integral(other)));
        if (lua_pcall(s_Lua, 2, 0, 0) != LUA_OK) {
            ReportError(script->ScriptPath + " " + callback);
        }
    } else {
        lua_pop(s_Lua, 1);
    }
    lua_pop(s_Lua, 1);
}

void ProcessPendingDestroy(Scene& scene) {
    auto& registry = scene.GetRegistry();
    for (const entt::entity handle : s_PendingDestroy) {
        if (!registry.valid(handle)) {
            continue;
        }
        if (auto* audio = registry.try_get<AudioSource>(handle)) {
            AudioEngine::StopSound(SoundHandle{audio->RuntimeSoundID});
        }
        if (auto* rigidbody = registry.try_get<Rigidbody2D>(handle)) {
            PhysicsSystem::DestroyBody(rigidbody->RuntimeBody);
        }
        if (auto* tilemap = registry.try_get<Tilemap>(handle)) {
            PhysicsSystem::DestroyBody(tilemap->RuntimeBody);
        }
        scene.DestroyEntity(Entity{handle, &scene});
    }
    s_PendingDestroy.clear();
}

void UpdateScript(entt::entity handle, ScriptComponent& script, float dt) {
    if (script.RuntimeRef < 0) {
        return;
    }

    lua_rawgeti(s_Lua, LUA_REGISTRYINDEX, script.RuntimeRef);
    lua_getfield(s_Lua, -1, "OnUpdate");
    if (!lua_isfunction(s_Lua, -1)) {
        lua_pop(s_Lua, 2);
        return;
    }

    lua_pushinteger(s_Lua, static_cast<lua_Integer>(handle));
    lua_pushnumber(s_Lua, dt);
    if (lua_pcall(s_Lua, 2, 0, 0) != LUA_OK) {
        ReportError(script.ScriptPath + " OnUpdate");
    }
    lua_pop(s_Lua, 1);
}

} // namespace

bool ScriptSystem::Init() {
    if (s_Lua) {
        return true;
    }

    s_Lua = luaL_newstate();
    if (!s_Lua) {
        ENGINE_CORE_ERROR("Failed to create Lua state");
        return false;
    }

    luaL_openlibs(s_Lua);
    RegisterApi(s_Lua);
    ENGINE_CORE_INFO("ScriptSystem initialized ({})", LUA_VERSION);
    return true;
}

void ScriptSystem::Shutdown() {
    if (!s_Lua) {
        return;
    }

    s_EntityRefs.clear();
    s_PendingDestroy.clear();
    lua_close(s_Lua);
    s_Lua = nullptr;
    s_Scene = nullptr;
    ENGINE_CORE_INFO("ScriptSystem shutdown");
}

bool ScriptSystem::IsInitialized() {
    return s_Lua != nullptr;
}

void ScriptSystem::Update(Scene& scene, float dt) {
    if (!s_Lua) {
        return;
    }

    s_Scene = &scene;
    auto& registry = scene.GetRegistry();

    PurgeDestroyedEntities(scene);

    std::vector<entt::entity> newlyStarted;
    for (auto [handle, script] : registry.view<ScriptComponent>().each()) {
        if (!script.Started) {
            StartScript(handle, script);
            newlyStarted.push_back(handle);
        }
    }

    std::vector<CollisionEvent> collisions;
    PhysicsSystem::ConsumeCollisionEvents(collisions);
    for (const CollisionEvent& event : collisions) {
        if (!registry.valid(event.EntityA) || !registry.valid(event.EntityB)) {
            continue;
        }
        DispatchCollision(event.EntityA, event.EntityB, event.Phase, event.Trigger);
        DispatchCollision(event.EntityB, event.EntityA, event.Phase, event.Trigger);
    }

    for (auto [handle, script] : registry.view<ScriptComponent>().each()) {
        if (!script.Started ||
            std::find(newlyStarted.begin(), newlyStarted.end(), handle) !=
                newlyStarted.end()) {
            continue;
        }

        UpdateScript(handle, script, dt);
    }

    ProcessPendingDestroy(scene);

    s_Scene = nullptr;
}

u32 ScriptSystem::GetActiveScriptCount() {
    return static_cast<u32>(s_EntityRefs.size());
}

} // namespace engine
