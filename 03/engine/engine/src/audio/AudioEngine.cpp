#include <engine/audio/AudioEngine.h>

#include <engine/FileSystem.h>
#include <engine/Log.h>

#include <miniaudio.h>

#include <algorithm>
#include <memory>
#include <unordered_map>

namespace engine {

namespace {

constexpr u32 kMaxActiveSounds = 32;

struct SoundInstance {
    u32 ID = 0;
    bool Loop = false;
    bool Paused = false;
    float Volume = 1.0f;
    ma_sound Sound{};
};

ma_engine s_Engine;
bool s_Initialized = false;
float s_MasterVolume = 1.0f;
u32 s_NextID = 1;
std::unordered_map<u32, std::unique_ptr<SoundInstance>> s_Sounds;

bool IsFinished(const SoundInstance& instance) {
    return !instance.Loop && ma_sound_at_end(&instance.Sound) == MA_TRUE;
}

void DestroyInstance(u32 id) {
    const auto it = s_Sounds.find(id);
    if (it == s_Sounds.end()) {
        return;
    }

    ma_sound_stop(&it->second->Sound);
    ma_sound_uninit(&it->second->Sound);
    s_Sounds.erase(it);
}

void RemoveFinishedSounds() {
    for (auto it = s_Sounds.begin(); it != s_Sounds.end();) {
        if (!IsFinished(*it->second)) {
            ++it;
            continue;
        }

        ma_sound_uninit(&it->second->Sound);
        it = s_Sounds.erase(it);
    }
}

} // namespace

bool AudioEngine::Init() {
    if (s_Initialized) {
        return true;
    }

    ma_engine_config config = ma_engine_config_init();
    const ma_result result = ma_engine_init(&config, &s_Engine);
    if (result != MA_SUCCESS) {
        ENGINE_CORE_WARN("Audio unavailable (miniaudio error {}); running silently",
                         static_cast<int>(result));
        return false;
    }

    s_Initialized = true;
    ma_engine_set_volume(&s_Engine, s_MasterVolume);
    ENGINE_CORE_INFO("AudioEngine initialized (master volume {:.2f})", s_MasterVolume);
    return true;
}

void AudioEngine::Shutdown() {
    StopAll();

    if (s_Initialized) {
        ma_engine_uninit(&s_Engine);
        s_Initialized = false;
        ENGINE_CORE_INFO("AudioEngine shutdown");
    }
}

bool AudioEngine::IsInitialized() {
    return s_Initialized;
}

SoundHandle AudioEngine::PlaySound(const std::string& path, float volume, bool loop) {
    if (!s_Initialized) {
        return {};
    }

    RemoveFinishedSounds();

    while (s_Sounds.size() >= kMaxActiveSounds) {
        DestroyInstance(s_Sounds.begin()->first);
    }

    const std::string resolved = FileSystem::ResolveAssetPath(path);

    auto instance = std::make_unique<SoundInstance>();
    instance->ID = s_NextID++;
    instance->Loop = loop;
    instance->Volume = std::clamp(volume, 0.0f, 4.0f);

    const ma_result result = ma_sound_init_from_file(
        &s_Engine, resolved.c_str(), MA_SOUND_FLAG_DECODE, nullptr, nullptr,
        &instance->Sound);
    if (result != MA_SUCCESS) {
        ENGINE_CORE_ERROR("Failed to load sound '{}' (miniaudio error {})", resolved,
                          static_cast<int>(result));
        return {};
    }

    ma_sound_set_volume(&instance->Sound, instance->Volume);
    ma_sound_set_looping(&instance->Sound, loop ? MA_TRUE : MA_FALSE);

    if (ma_sound_start(&instance->Sound) != MA_SUCCESS) {
        ENGINE_CORE_ERROR("Failed to play sound '{}'", resolved);
        ma_sound_uninit(&instance->Sound);
        return {};
    }

    const u32 id = instance->ID;
    s_Sounds.emplace(id, std::move(instance));
    return SoundHandle{id};
}

void AudioEngine::StopSound(SoundHandle handle) {
    if (handle.IsValid()) {
        DestroyInstance(handle.ID);
    }
}

void AudioEngine::StopAll() {
    for (auto& [id, instance] : s_Sounds) {
        (void)id;
        ma_sound_stop(&instance->Sound);
        ma_sound_uninit(&instance->Sound);
    }
    s_Sounds.clear();
}

bool AudioEngine::PauseSound(SoundHandle handle) {
    if (!handle.IsValid() || !s_Initialized) {
        return false;
    }
    const auto it = s_Sounds.find(handle.ID);
    if (it == s_Sounds.end() || it->second->Paused) {
        return false;
    }
    it->second->Paused = true;
    ma_sound_stop(&it->second->Sound);
    return true;
}

bool AudioEngine::ResumeSound(SoundHandle handle) {
    if (!handle.IsValid() || !s_Initialized) {
        return false;
    }
    const auto it = s_Sounds.find(handle.ID);
    if (it == s_Sounds.end() || !it->second->Paused) {
        return false;
    }
    it->second->Paused = false;
    if (ma_sound_start(&it->second->Sound) != MA_SUCCESS) {
        it->second->Paused = true;
        return false;
    }
    return true;
}

bool AudioEngine::IsSoundPlaying(SoundHandle handle) {
    if (!handle.IsValid() || !s_Initialized) {
        return false;
    }
    const auto it = s_Sounds.find(handle.ID);
    if (it == s_Sounds.end() || it->second->Paused || IsFinished(*it->second)) {
        return false;
    }
    return ma_sound_is_playing(&it->second->Sound) == MA_TRUE;
}

bool AudioEngine::SetSoundVolume(SoundHandle handle, float volume) {
    if (!handle.IsValid() || !s_Initialized) {
        return false;
    }
    const auto it = s_Sounds.find(handle.ID);
    if (it == s_Sounds.end()) {
        return false;
    }
    it->second->Volume = std::clamp(volume, 0.0f, 4.0f);
    ma_sound_set_volume(&it->second->Sound, it->second->Volume);
    return true;
}

float AudioEngine::GetSoundVolume(SoundHandle handle) {
    if (!handle.IsValid() || !s_Initialized) {
        return 0.0f;
    }
    const auto it = s_Sounds.find(handle.ID);
    if (it == s_Sounds.end()) {
        return 0.0f;
    }
    return it->second->Volume;
}

bool AudioEngine::SetSoundLooping(SoundHandle handle, bool loop) {
    if (!handle.IsValid() || !s_Initialized) {
        return false;
    }
    const auto it = s_Sounds.find(handle.ID);
    if (it == s_Sounds.end()) {
        return false;
    }
    it->second->Loop = loop;
    ma_sound_set_looping(&it->second->Sound, loop ? MA_TRUE : MA_FALSE);
    return true;
}

void AudioEngine::SetMasterVolume(float volume) {
    s_MasterVolume = std::clamp(volume, 0.0f, 1.0f);
    if (s_Initialized) {
        ma_engine_set_volume(&s_Engine, s_MasterVolume);
    }
}

float AudioEngine::GetMasterVolume() {
    return s_MasterVolume;
}

u32 AudioEngine::GetActiveSoundCount() {
    return static_cast<u32>(s_Sounds.size());
}

} // namespace engine
