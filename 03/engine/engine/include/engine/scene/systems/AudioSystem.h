#pragma once

#include <engine/Types.h>
#include <engine/scene/Entity.h>

namespace engine {

class Scene;

// 依 Scene 中的 AudioSource/AudioListener 元件啟動與停止音效。
class AudioSystem {
public:
    // 播放所有 PlayOnAwake 且尚未啟動的 AudioSource;重複呼叫不會重播。
    static void PlayScene(Scene& scene);

    // 停止 AudioSystem 啟動的音效並重設執行期狀態。
    static void StopScene(Scene& scene);

    // 目前由 AudioSystem 持有且仍有效的來源數量。
    static u32 GetActiveSourceCount(const Scene& scene);

    // M30:單一 AudioSource 的執行期控制(PlayOnAwake 之外也可由 Lua 觸發)。
    static bool PlaySource(Scene& scene, Entity entity);
    static void StopSource(Scene& scene, Entity entity);
    static bool SetSourceVolume(Scene& scene, Entity entity, float volume);
    static bool IsSourcePlaying(const Scene& scene, Entity entity);
};

} // namespace engine
