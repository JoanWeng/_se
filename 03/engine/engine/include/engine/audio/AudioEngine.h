#pragma once

#include <engine/Types.h>

#include <string>

namespace engine {

// 由 AudioEngine 發出的播放 ID;0 表示無效。
struct SoundHandle {
    u32 ID = 0;

    bool IsValid() const { return ID != 0; }
};

// 以 miniaudio 播放短音效或循環音;沒有音訊裝置時 Init 會回傳 false,
// 之後的播放呼叫會安全地變成 no-op。
class AudioEngine {
public:
    static bool Init();
    static void Shutdown();
    static bool IsInitialized();

    static SoundHandle PlaySound(const std::string& path, float volume = 1.0f,
                                 bool loop = false);
    static void StopSound(SoundHandle handle);
    static void StopAll();

    // M30 音訊控制 API;未初始化或無效 handle 時安全回傳 false / 0。
    static bool PauseSound(SoundHandle handle);
    static bool ResumeSound(SoundHandle handle);
    static bool IsSoundPlaying(SoundHandle handle);
    static bool SetSoundVolume(SoundHandle handle, float volume);
    static float GetSoundVolume(SoundHandle handle);
    static bool SetSoundLooping(SoundHandle handle, bool loop);

    static void SetMasterVolume(float volume);
    static float GetMasterVolume();

    static u32 GetActiveSoundCount();
};

} // namespace engine
