#pragma once

#include <engine/scene/Entity.h>
#include <engine/Types.h>

namespace engine {

class Scene;

// 以 Lua 5.4 執行 Entity 行為腳本。
// 腳本需回傳 table,可含 OnCreate(entity) 與 OnUpdate(entity, dt)。
class ScriptSystem {
public:
    static bool Init();
    static void Shutdown();
    static bool IsInitialized();

    static void Update(Scene& scene, float dt);

    // 由 AnimationSystem 在動畫事件影格呼叫 Lua OnAnimationEvent(self, clip, event)。
    static void DispatchAnimationEvent(Scene& scene, entt::entity handle,
                                       const std::string& clipName,
                                       const std::string& eventName);

    static u32 GetActiveScriptCount();
};

} // namespace engine
