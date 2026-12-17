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
