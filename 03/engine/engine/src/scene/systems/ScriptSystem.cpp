#include <engine/scene/systems/ScriptSystem.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <string>
#include <unordered_map>

namespace engine {

namespace {

lua_State* s_Lua = nullptr;
Scene* s_Scene = nullptr;
std::unordered_map<entt::entity, int> s_EntityRefs;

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

void RegisterApi(lua_State* L) {
    lua_register(L, "Log", LuaLog);
    lua_register(L, "GetPosition", LuaGetPosition);
    lua_register(L, "SetPosition", LuaSetPosition);
    lua_register(L, "GetRotation", LuaGetRotation);
    lua_register(L, "SetRotation", LuaSetRotation);
    lua_register(L, "SetScale", LuaSetScale);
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

    for (auto [handle, script] : registry.view<ScriptComponent>().each()) {
        if (!script.Started) {
            StartScript(handle, script);
            continue;
        }

        UpdateScript(handle, script, dt);
    }

    s_Scene = nullptr;
}

u32 ScriptSystem::GetActiveScriptCount() {
    return static_cast<u32>(s_EntityRefs.size());
}

} // namespace engine
