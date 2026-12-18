#include <engine/scene/systems/ScriptSystem.h>

#include <engine/FileSystem.h>
#include <engine/Input.h>
#include <engine/audio/AudioEngine.h>
#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>
#include <engine/scene/systems/AnimationSystem.h>
#include <engine/scene/systems/AudioSystem.h>
#include <engine/scene/systems/PhysicsSystem.h>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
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

// Lua Listen/Emit 與 After 計時器;Owner 用於腳本重載/Entity 銷毀時清理。
struct LuaListener {
    std::string Name;
    entt::entity Owner = entt::null;
    int Ref = -1;
};
std::vector<LuaListener> s_Listeners;

struct LuaTimer {
    float Remaining = 0.0f;
    entt::entity Owner = entt::null;
    int Ref = -1;
};
std::vector<LuaTimer> s_Timers;
entt::entity s_CurrentOwner = entt::null;

struct OwnerScope {
    explicit OwnerScope(entt::entity owner) : Previous(s_CurrentOwner) {
        s_CurrentOwner = owner;
    }
    ~OwnerScope() { s_CurrentOwner = Previous; }
    entt::entity Previous = entt::null;
};

bool IsValidEntity(entt::entity handle);

b2Body* GetRuntimeBody(entt::entity handle) {
    if (!IsValidEntity(handle)) {
        return nullptr;
    }
    auto* rigidbody = s_Scene->GetRegistry().try_get<Rigidbody2D>(handle);
    if (rigidbody == nullptr || rigidbody->RuntimeBody == nullptr) {
        return nullptr;
    }
    return static_cast<b2Body*>(rigidbody->RuntimeBody);
}

// 移除指定 Entity 擁有的 Listen 回呼與計時器(呼叫端需確保 s_Lua 存在)。
void CleanupOwnerResources(entt::entity owner) {
    if (!s_Lua) {
        s_Listeners.clear();
        s_Timers.clear();
        return;
    }
    for (auto it = s_Listeners.begin(); it != s_Listeners.end();) {
        if (it->Owner == owner) {
            luaL_unref(s_Lua, LUA_REGISTRYINDEX, it->Ref);
            it = s_Listeners.erase(it);
        } else {
            ++it;
        }
    }
    for (auto it = s_Timers.begin(); it != s_Timers.end();) {
        if (it->Owner == owner) {
            luaL_unref(s_Lua, LUA_REGISTRYINDEX, it->Ref);
            it = s_Timers.erase(it);
        } else {
            ++it;
        }
    }
}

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
        if (b2Body* body = GetRuntimeBody(ToEntity(L, 1))) {
            body->SetTransform(b2Vec2(transform->Position.x, transform->Position.y),
                               transform->Rotation);
        }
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
        if (b2Body* body = GetRuntimeBody(ToEntity(L, 1))) {
            body->SetTransform(body->GetPosition(), transform->Rotation);
        }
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
    SoundHandle handle;
    if (AudioEngine::IsInitialized()) {
        handle = AudioEngine::PlaySound(path, volume, loop);
    }
    lua_pushinteger(L, static_cast<lua_Integer>(handle.ID));
    return 1;
}

int LuaStopSound(lua_State* L) {
    const u32 id = static_cast<u32>(luaL_optinteger(L, 1, 0));
    AudioEngine::StopSound(SoundHandle{id});
    return 0;
}

int LuaPauseSound(lua_State* L) {
    const u32 id = static_cast<u32>(luaL_optinteger(L, 1, 0));
    lua_pushboolean(L, AudioEngine::PauseSound(SoundHandle{id}) ? 1 : 0);
    return 1;
}

int LuaResumeSound(lua_State* L) {
    const u32 id = static_cast<u32>(luaL_optinteger(L, 1, 0));
    lua_pushboolean(L, AudioEngine::ResumeSound(SoundHandle{id}) ? 1 : 0);
    return 1;
}

int LuaSetSoundVolume(lua_State* L) {
    const u32 id = static_cast<u32>(luaL_optinteger(L, 1, 0));
    const float volume = static_cast<float>(luaL_optnumber(L, 2, 1.0));
    lua_pushboolean(L, AudioEngine::SetSoundVolume(SoundHandle{id}, volume) ? 1 : 0);
    return 1;
}

int LuaIsSoundPlaying(lua_State* L) {
    const u32 id = static_cast<u32>(luaL_optinteger(L, 1, 0));
    lua_pushboolean(L, AudioEngine::IsSoundPlaying(SoundHandle{id}) ? 1 : 0);
    return 1;
}

int LuaPlayAudio(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    if (!s_Scene || !IsValidEntity(handle)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    const bool played = AudioSystem::PlaySource(*s_Scene, Entity{handle, s_Scene});
    lua_pushboolean(L, played ? 1 : 0);
    return 1;
}

int LuaStopAudio(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    if (s_Scene && IsValidEntity(handle)) {
        AudioSystem::StopSource(*s_Scene, Entity{handle, s_Scene});
    }
    return 0;
}

int LuaSetAudioVolume(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    const float volume = static_cast<float>(luaL_optnumber(L, 2, 1.0));
    bool result = false;
    if (s_Scene && IsValidEntity(handle)) {
        result = AudioSystem::SetSourceVolume(*s_Scene, Entity{handle, s_Scene}, volume);
    }
    lua_pushboolean(L, result ? 1 : 0);
    return 1;
}

int LuaIsAudioPlaying(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    bool playing = false;
    if (s_Scene && IsValidEntity(handle)) {
        playing = AudioSystem::IsSourcePlaying(*s_Scene, Entity{handle, s_Scene});
    }
    lua_pushboolean(L, playing ? 1 : 0);
    return 1;
}

int LuaSetText(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    const char* text = luaL_checkstring(L, 2);
    if (IsValidEntity(handle)) {
        auto& registry = s_Scene->GetRegistry();
        if (auto* component = registry.try_get<TextComponent>(handle)) {
            component->Text = text;
        } else if (auto* button = registry.try_get<UIButton>(handle)) {
            button->Label = text;
        }
    }
    return 0;
}

int LuaGetText(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    std::string text;
    if (IsValidEntity(handle)) {
        auto& registry = s_Scene->GetRegistry();
        if (const auto* component = registry.try_get<TextComponent>(handle)) {
            text = component->Text;
        } else if (const auto* button = registry.try_get<UIButton>(handle)) {
            text = button->Label;
        }
    }
    lua_pushstring(L, text.c_str());
    return 1;
}

int LuaButtonClicked(lua_State* L) {
    const char* label = luaL_checkstring(L, 1);
    bool clicked = false;
    if (s_Scene) {
        for (auto [handle, button] : s_Scene->GetRegistry().view<UIButton>().each()) {
            (void)handle;
            if (button.Clicked && button.Label == label) {
                clicked = true;
                break;
            }
        }
    }
    lua_pushboolean(L, clicked ? 1 : 0);
    return 1;
}

int LuaSetAnimationTrigger(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    const char* trigger = luaL_checkstring(L, 2);
    bool result = false;
    if (s_Scene && IsValidEntity(handle)) {
        result = AnimationSystem::Trigger(*s_Scene, Entity{handle, s_Scene}, trigger);
    }
    lua_pushboolean(L, result ? 1 : 0);
    return 1;
}

int LuaGetAnimationClip(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    std::string name;
    if (s_Scene && IsValidEntity(handle)) {
        if (const auto* animator = s_Scene->GetRegistry().try_get<Animator>(handle)) {
            name = AnimationSystem::GetCurrentClipName(*animator);
        }
    }
    lua_pushstring(L, name.c_str());
    return 1;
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
        } else if (name == "circlecollider2d") {
            has = registry.all_of<CircleCollider2D>(handle);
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
        } else if (name == "canvas") {
            has = registry.all_of<Canvas>(handle);
        } else if (name == "uirecite" || name == "uirect") {
            has = registry.all_of<UIRect>(handle);
        } else if (name == "textcomponent" || name == "uitext") {
            has = registry.all_of<TextComponent>(handle);
        } else if (name == "uibutton") {
            has = registry.all_of<UIButton>(handle);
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

int LuaFindEntitiesByTag(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    lua_newtable(L);
    if (!s_Scene) {
        return 1;
    }
    int index = 1;
    for (auto [handle, tag] : s_Scene->GetRegistry().view<Tag>().each()) {
        if (tag.Name == name) {
            lua_pushinteger(L, static_cast<lua_Integer>(entt::to_integral(handle)));
            lua_rawseti(L, -2, index++);
        }
    }
    return 1;
}

int LuaGetVelocity(lua_State* L) {
    b2Body* body = GetRuntimeBody(ToEntity(L, 1));
    const b2Vec2 velocity = body != nullptr ? body->GetLinearVelocity() : b2Vec2(0.0f, 0.0f);
    lua_pushnumber(L, velocity.x);
    lua_pushnumber(L, velocity.y);
    return 2;
}

int LuaApplyImpulse(lua_State* L) {
    b2Body* body = GetRuntimeBody(ToEntity(L, 1));
    if (body != nullptr) {
        const float ix = static_cast<float>(luaL_checknumber(L, 2));
        const float iy = static_cast<float>(luaL_checknumber(L, 3));
        body->ApplyLinearImpulse(b2Vec2(ix, iy), body->GetWorldCenter(), true);
    }
    return 0;
}

int LuaApplyForce(lua_State* L) {
    b2Body* body = GetRuntimeBody(ToEntity(L, 1));
    if (body != nullptr) {
        const float fx = static_cast<float>(luaL_checknumber(L, 2));
        const float fy = static_cast<float>(luaL_checknumber(L, 3));
        body->ApplyForceToCenter(b2Vec2(fx, fy), true);
    }
    return 0;
}

int LuaSetGravityScale(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    const float scale = static_cast<float>(luaL_checknumber(L, 2));
    if (!IsValidEntity(handle)) {
        return 0;
    }
    if (auto* rigidbody = s_Scene->GetRegistry().try_get<Rigidbody2D>(handle)) {
        rigidbody->GravityScale = scale;
    }
    if (b2Body* body = GetRuntimeBody(handle)) {
        body->SetGravityScale(scale);
    }
    return 0;
}

int LuaRaycast(lua_State* L) {
    const glm::vec2 origin{static_cast<float>(luaL_checknumber(L, 1)),
                           static_cast<float>(luaL_checknumber(L, 2))};
    const glm::vec2 direction{static_cast<float>(luaL_checknumber(L, 3)),
                              static_cast<float>(luaL_checknumber(L, 4))};
    const float maxDistance = static_cast<float>(luaL_checknumber(L, 5));
    entt::entity ignore = entt::null;
    if (!lua_isnoneornil(L, 6)) {
        ignore = ToEntity(L, 6);
    }
    const bool includeTriggers = lua_toboolean(L, 7) != 0;

    RaycastHit hit;
    if (!PhysicsSystem::Raycast(origin, direction, maxDistance, hit, ignore,
                                includeTriggers)) {
        lua_pushnil(L);
        return 1;
    }
    lua_newtable(L);
    lua_pushinteger(L, static_cast<lua_Integer>(entt::to_integral(hit.Entity)));
    lua_setfield(L, -2, "entity");
    lua_pushnumber(L, hit.Point.x);
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, hit.Point.y);
    lua_setfield(L, -2, "y");
    lua_pushnumber(L, hit.Normal.x);
    lua_setfield(L, -2, "nx");
    lua_pushnumber(L, hit.Normal.y);
    lua_setfield(L, -2, "ny");
    lua_pushnumber(L, hit.Distance);
    lua_setfield(L, -2, "distance");
    lua_pushboolean(L, hit.Trigger ? 1 : 0);
    lua_setfield(L, -2, "trigger");
    return 1;
}

int LuaOverlapCircle(lua_State* L) {
    const glm::vec2 center{static_cast<float>(luaL_checknumber(L, 1)),
                           static_cast<float>(luaL_checknumber(L, 2))};
    const float radius = static_cast<float>(luaL_checknumber(L, 3));
    const bool includeTriggers = lua_toboolean(L, 4) != 0;
    const std::vector<entt::entity> entities =
        PhysicsSystem::OverlapCircle(center, radius, includeTriggers);
    lua_newtable(L);
    int index = 1;
    for (const entt::entity entity : entities) {
        lua_pushinteger(L, static_cast<lua_Integer>(entt::to_integral(entity)));
        lua_rawseti(L, -2, index++);
    }
    return 1;
}

void ReportError(const std::string& context);

int LuaListen(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_pushvalue(L, 2);
    const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    s_Listeners.push_back(LuaListener{name, s_CurrentOwner, ref});
    return 0;
}

int LuaEmit(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    const int argCount = lua_gettop(L) - 1;
    // 先快照符合的 listener ref,避免回呼中 Listen/重載造成迭代失效。
    std::vector<std::pair<entt::entity, int>> targets;
    for (const LuaListener& listener : s_Listeners) {
        if (listener.Name == name) {
            targets.emplace_back(listener.Owner, listener.Ref);
        }
    }
    for (const auto& [owner, ref] : targets) {
        (void)owner;
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        if (!lua_isfunction(L, -1)) {
            lua_pop(L, 1);
            continue;
        }
        for (int arg = 0; arg < argCount; ++arg) {
            lua_pushvalue(L, 2 + arg);
        }
        const OwnerScope scope(owner);
        if (lua_pcall(L, argCount, 0, 0) != LUA_OK) {
            ReportError(std::string("Emit ") + name);
        }
    }
    return 0;
}

int LuaAfter(lua_State* L) {
    const float seconds = static_cast<float>(luaL_checknumber(L, 1));
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_pushvalue(L, 2);
    const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    s_Timers.push_back(LuaTimer{std::max(0.0f, seconds), s_CurrentOwner, ref});
    return 0;
}

int LuaPlayAnimation(lua_State* L) {
    const entt::entity handle = ToEntity(L, 1);
    const char* name = luaL_checkstring(L, 2);
    if (!s_Scene || !s_Scene->GetRegistry().valid(handle)) {
        return 0;
    }
    if (!AnimationSystem::PlayClip(*s_Scene, Entity{handle, s_Scene}, name)) {
        ENGINE_CORE_WARN("[Lua] Animation clip '{}' not found", name);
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
    lua_register(L, "PlaySound", LuaPlaySound);
    lua_register(L, "StopSound", LuaStopSound);
    lua_register(L, "PauseSound", LuaPauseSound);
    lua_register(L, "ResumeSound", LuaResumeSound);
    lua_register(L, "SetSoundVolume", LuaSetSoundVolume);
    lua_register(L, "IsSoundPlaying", LuaIsSoundPlaying);
    lua_register(L, "PlayAudio", LuaPlayAudio);
    lua_register(L, "StopAudio", LuaStopAudio);
    lua_register(L, "SetAudioVolume", LuaSetAudioVolume);
    lua_register(L, "IsAudioPlaying", LuaIsAudioPlaying);
    lua_register(L, "SetText", LuaSetText);
    lua_register(L, "GetText", LuaGetText);
    lua_register(L, "WasButtonClicked", LuaButtonClicked);
    lua_register(L, "PlayAnimation", LuaPlayAnimation);
    lua_register(L, "SetAnimationTrigger", LuaSetAnimationTrigger);
    lua_register(L, "GetAnimationClip", LuaGetAnimationClip);
    lua_register(L, "FindEntity", LuaFindEntity);
    lua_register(L, "Spawn", LuaSpawn);
    lua_register(L, "Destroy", LuaDestroy);
    lua_register(L, "GetTag", LuaGetTag);
    lua_register(L, "SetTag", LuaSetTag);
    lua_register(L, "HasComponent", LuaHasComponent);
    lua_register(L, "GetScale", LuaGetScale);
    lua_register(L, "SetVelocity", LuaSetVelocity);
    lua_register(L, "GetVelocity", LuaGetVelocity);
    lua_register(L, "ApplyImpulse", LuaApplyImpulse);
    lua_register(L, "ApplyForce", LuaApplyForce);
    lua_register(L, "SetGravityScale", LuaSetGravityScale);
    lua_register(L, "Raycast", LuaRaycast);
    lua_register(L, "OverlapCircle", LuaOverlapCircle);
    lua_register(L, "FindEntitiesByTag", LuaFindEntitiesByTag);
    lua_register(L, "Listen", LuaListen);
    lua_register(L, "Emit", LuaEmit);
    lua_register(L, "After", LuaAfter);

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
    {
        std::error_code error;
        const auto writeTime = std::filesystem::last_write_time(path, error);
        script.LastModifiedTime =
            error ? 0.0 : static_cast<double>(writeTime.time_since_epoch().count());
        error.clear();
        const auto size = std::filesystem::file_size(path, error);
        script.LastFileSize = error ? 0 : static_cast<std::size_t>(size);
    }

    lua_rawgeti(s_Lua, LUA_REGISTRYINDEX, script.RuntimeRef);
    lua_getfield(s_Lua, -1, "OnCreate");
    if (lua_isfunction(s_Lua, -1)) {
        lua_pushinteger(s_Lua, static_cast<lua_Integer>(handle));
        const OwnerScope scope(handle);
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

void CallScriptLifecycle(ScriptComponent& script, entt::entity handle,
                         const char* callbackName) {
    if (!s_Lua || script.RuntimeRef < 0) {
        return;
    }
    lua_rawgeti(s_Lua, LUA_REGISTRYINDEX, script.RuntimeRef);
    lua_getfield(s_Lua, -1, callbackName);
    if (lua_isfunction(s_Lua, -1)) {
        lua_pushinteger(s_Lua, static_cast<lua_Integer>(entt::to_integral(handle)));
        const OwnerScope scope(handle);
        if (lua_pcall(s_Lua, 1, 0, 0) != LUA_OK) {
            ReportError(script.ScriptPath + " " + callbackName);
        }
    } else {
        lua_pop(s_Lua, 1);
    }
    lua_pop(s_Lua, 1);
}

void StopScriptInstance(ScriptComponent& script, entt::entity handle,
                        bool callOnDestroy) {
    if (!s_Lua) {
        return;
    }
    if (script.RuntimeRef >= 0) {
        if (callOnDestroy) {
            CallScriptLifecycle(script, handle, "OnDestroy");
        }
        CleanupOwnerResources(handle);
        const auto entityRef = s_EntityRefs.find(handle);
        if (entityRef != s_EntityRefs.end() && entityRef->second == script.RuntimeRef) {
            s_EntityRefs.erase(entityRef);
        }
        luaL_unref(s_Lua, LUA_REGISTRYINDEX, script.RuntimeRef);
        script.RuntimeRef = -1;
    }
    script.Started = false;
    script.LastModifiedTime = 0.0;
    script.LastFileSize = 0;
}

void RefreshScriptFileTime(ScriptComponent& script, entt::entity handle) {
    if (!s_Lua || !script.Started) {
        return;
    }
    const std::string path = FileSystem::ResolveAssetPath(script.ScriptPath);
    std::error_code error;
    const auto writeTime = std::filesystem::last_write_time(path, error);
    const double current =
        error ? 0.0 : static_cast<double>(writeTime.time_since_epoch().count());
    error.clear();
    const auto size = std::filesystem::file_size(path, error);
    if (error) {
        return;
    }
    const std::size_t currentSize = static_cast<std::size_t>(size);
    if (current == script.LastModifiedTime && currentSize == script.LastFileSize) {
        return;
    }
    StopScriptInstance(script, handle, true);
    ENGINE_CORE_INFO("Script hot reloaded: {}", script.ScriptPath);
    StartScript(handle, script);
}

void PurgeDestroyedEntities(Scene& scene) {
    auto& registry = scene.GetRegistry();
    for (auto it = s_EntityRefs.begin(); it != s_EntityRefs.end();) {
        if (registry.valid(it->first)) {
            ++it;
            continue;
        }

        CleanupOwnerResources(it->first);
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
        const OwnerScope scope(self);
        if (lua_pcall(s_Lua, 2, 0, 0) != LUA_OK) {
            ReportError(script->ScriptPath + " " + callback);
        }
    } else {
        lua_pop(s_Lua, 1);
    }
    lua_pop(s_Lua, 1);
}

void DispatchAnimationEventImpl(Scene& scene, entt::entity handle,
                                const std::string& clipName,
                                const std::string& eventName) {
    if (!s_Lua || !scene.GetRegistry().valid(handle)) {
        return;
    }
    auto* script = scene.GetRegistry().try_get<ScriptComponent>(handle);
    if (script == nullptr || !script->Started || script->RuntimeRef < 0) {
        return;
    }
    Scene* previousScene = s_Scene;
    s_Scene = &scene;
    lua_rawgeti(s_Lua, LUA_REGISTRYINDEX, script->RuntimeRef);
    lua_getfield(s_Lua, -1, "OnAnimationEvent");
    if (lua_isfunction(s_Lua, -1)) {
        lua_pushinteger(s_Lua, static_cast<lua_Integer>(entt::to_integral(handle)));
        lua_pushstring(s_Lua, clipName.c_str());
        lua_pushstring(s_Lua, eventName.c_str());
        const OwnerScope scope(handle);
        if (lua_pcall(s_Lua, 3, 0, 0) != LUA_OK) {
            ReportError(script->ScriptPath + " OnAnimationEvent");
        }
    } else {
        lua_pop(s_Lua, 1);
    }
    lua_pop(s_Lua, 1);
    s_Scene = previousScene;
}

void ProcessPendingDestroy(Scene& scene) {
    auto& registry = scene.GetRegistry();
    for (const entt::entity handle : s_PendingDestroy) {
        if (!registry.valid(handle)) {
            continue;
        }
        if (auto* script = registry.try_get<ScriptComponent>(handle)) {
            if (script->Started || script->RuntimeRef >= 0) {
                StopScriptInstance(*script, handle, true);
            }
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
    const OwnerScope scope(handle);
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

    for (LuaListener& listener : s_Listeners) {
        luaL_unref(s_Lua, LUA_REGISTRYINDEX, listener.Ref);
    }
    s_Listeners.clear();
    for (LuaTimer& timer : s_Timers) {
        luaL_unref(s_Lua, LUA_REGISTRYINDEX, timer.Ref);
    }
    s_Timers.clear();
    s_CurrentOwner = entt::null;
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

    // 熱重載:檔案時間變動時呼叫 OnDestroy、清理 listener/timer 並重新載入。
    for (auto [handle, script] : registry.view<ScriptComponent>().each()) {
        RefreshScriptFileTime(script, handle);
    }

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

    // 計時器:After(seconds, callback)。
    if (!s_Timers.empty()) {
        std::vector<LuaTimer> due;
        std::vector<LuaTimer> remaining;
        remaining.reserve(s_Timers.size());
        for (LuaTimer& timer : s_Timers) {
            timer.Remaining -= dt;
            if (timer.Remaining <= 0.0f) {
                due.push_back(timer);
            } else {
                remaining.push_back(timer);
            }
        }
        s_Timers.swap(remaining);
        for (LuaTimer& timer : due) {
            if (!registry.valid(timer.Owner) && timer.Owner != entt::null) {
                luaL_unref(s_Lua, LUA_REGISTRYINDEX, timer.Ref);
                continue;
            }
            lua_rawgeti(s_Lua, LUA_REGISTRYINDEX, timer.Ref);
            const OwnerScope scope(timer.Owner);
            if (lua_pcall(s_Lua, 0, 0, 0) != LUA_OK) {
                ReportError("After timer");
            }
            luaL_unref(s_Lua, LUA_REGISTRYINDEX, timer.Ref);
        }
    }

    ProcessPendingDestroy(scene);

    // 清理已不存在 Entity 的 listener/timer。
    auto ownerAlive = [&](entt::entity owner) {
        return owner == entt::null || registry.valid(owner);
    };
    for (auto it = s_Listeners.begin(); it != s_Listeners.end();) {
        if (!ownerAlive(it->Owner)) {
            luaL_unref(s_Lua, LUA_REGISTRYINDEX, it->Ref);
            it = s_Listeners.erase(it);
        } else {
            ++it;
        }
    }
    for (auto it = s_Timers.begin(); it != s_Timers.end();) {
        if (!ownerAlive(it->Owner)) {
            luaL_unref(s_Lua, LUA_REGISTRYINDEX, it->Ref);
            it = s_Timers.erase(it);
        } else {
            ++it;
        }
    }

    s_Scene = nullptr;
}

void ScriptSystem::DispatchAnimationEvent(Scene& scene, entt::entity handle,
                                           const std::string& clipName,
                                           const std::string& eventName) {
    DispatchAnimationEventImpl(scene, handle, clipName, eventName);
}

u32 ScriptSystem::GetActiveScriptCount() {
    return static_cast<u32>(s_EntityRefs.size());
}

} // namespace engine
