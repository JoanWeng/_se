#include <engine/scene/systems/AudioSystem.h>

#include <engine/Log.h>
#include <engine/audio/AudioEngine.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>

#include <algorithm>

namespace engine {

namespace {

float GetListenerVolume(Scene& scene) {
    float volume = 1.0f;
    bool foundPrimary = false;
    for (auto [handle, listener] : scene.GetRegistry().view<AudioListener>().each()) {
        (void)handle;
        if (listener.Primary) {
            volume = std::clamp(listener.Volume, 0.0f, 1.0f);
            foundPrimary = true;
            break;
        }
    }
    if (!foundPrimary) {
        for (auto [handle, listener] : scene.GetRegistry().view<AudioListener>().each()) {
            (void)handle;
            volume = std::clamp(listener.Volume, 0.0f, 1.0f);
            break;
        }
    }
    return volume;
}

} // namespace

void AudioSystem::PlayScene(Scene& scene) {
    const float listenerVolume = GetListenerVolume(scene);
    for (auto [handle, source] :
         scene.GetRegistry().view<AudioSource>().each()) {
        (void)handle;
        if (!source.PlayOnAwake || source.Started || source.ClipPath.empty()) {
            continue;
        }
        if (!AudioEngine::IsInitialized()) {
            continue;
        }
        const SoundHandle sound = AudioEngine::PlaySound(
            source.ClipPath, source.Volume * listenerVolume, source.Loop);
        source.RuntimeSoundID = sound.ID;
        source.Started = sound.IsValid();
        if (sound.IsValid()) {
            ENGINE_APP_INFO("AudioSource started: {} (loop={})", source.ClipPath,
                            source.Loop);
        }
    }
}

void AudioSystem::StopScene(Scene& scene) {
    for (auto [handle, source] :
         scene.GetRegistry().view<AudioSource>().each()) {
        (void)handle;
        if (source.RuntimeSoundID != 0) {
            AudioEngine::StopSound(SoundHandle{source.RuntimeSoundID});
        }
        source.RuntimeSoundID = 0;
        source.Started = false;
    }
}

bool AudioSystem::PlaySource(Scene& scene, Entity entity) {
    if (!entity.IsValid() || entity.GetScene() != &scene) {
        return false;
    }
    auto* source = scene.GetRegistry().try_get<AudioSource>(entity.GetHandle());
    if (!source || source->ClipPath.empty() || !AudioEngine::IsInitialized()) {
        return false;
    }
    if (source->RuntimeSoundID != 0) {
        AudioEngine::StopSound(SoundHandle{source->RuntimeSoundID});
        source->RuntimeSoundID = 0;
    }
    const float listenerVolume = GetListenerVolume(scene);
    const SoundHandle sound = AudioEngine::PlaySound(
        source->ClipPath, std::clamp(source->Volume, 0.0f, 4.0f) * listenerVolume,
        source->Loop);
    source->RuntimeSoundID = sound.ID;
    source->Started = sound.IsValid();
    return sound.IsValid();
}

void AudioSystem::StopSource(Scene& scene, Entity entity) {
    if (!entity.IsValid() || entity.GetScene() != &scene) {
        return;
    }
    auto* source = scene.GetRegistry().try_get<AudioSource>(entity.GetHandle());
    if (!source) {
        return;
    }
    if (source->RuntimeSoundID != 0) {
        AudioEngine::StopSound(SoundHandle{source->RuntimeSoundID});
    }
    source->RuntimeSoundID = 0;
    source->Started = false;
}

bool AudioSystem::SetSourceVolume(Scene& scene, Entity entity, float volume) {
    if (!entity.IsValid() || entity.GetScene() != &scene) {
        return false;
    }
    auto* source = scene.GetRegistry().try_get<AudioSource>(entity.GetHandle());
    if (!source) {
        return false;
    }
    source->Volume = std::clamp(volume, 0.0f, 4.0f);
    if (source->RuntimeSoundID != 0 && AudioEngine::IsInitialized()) {
        AudioEngine::SetSoundVolume(SoundHandle{source->RuntimeSoundID},
                                    source->Volume * GetListenerVolume(scene));
    }
    return true;
}

bool AudioSystem::IsSourcePlaying(const Scene& scene, Entity entity) {
    if (!entity.IsValid() || entity.GetScene() != &scene) {
        return false;
    }
    const auto* source = scene.GetRegistry().try_get<AudioSource>(entity.GetHandle());
    if (!source || source->RuntimeSoundID == 0) {
        return false;
    }
    return AudioEngine::IsSoundPlaying(SoundHandle{source->RuntimeSoundID});
}

u32 AudioSystem::GetActiveSourceCount(const Scene& scene) {
    u32 count = 0;
    for (auto [handle, source] :
         scene.GetRegistry().view<AudioSource>().each()) {
        (void)handle;
        if (source.RuntimeSoundID != 0) {
            ++count;
        }
    }
    return count;
}

} // namespace engine
