#pragma once

#include <engine/Types.h>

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
};

} // namespace engine
