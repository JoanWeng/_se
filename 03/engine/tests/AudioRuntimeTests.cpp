#include <engine/Log.h>
#include <engine/audio/AudioEngine.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/scene/systems/AudioSystem.h>
#include <engine/scene/systems/PhysicsSystem.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {

int g_Failures = 0;

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

void TestAudioComponentsSerialization() {
    using namespace engine;
    Scene scene;
    Entity entity = scene.CreateEntity("Speaker");
    entity.AddComponent<Transform>();
    auto& source = entity.AddComponent<AudioSource>();
    source.ClipPath = "sounds/click.wav";
    source.Volume = 0.55f;
    source.Loop = true;
    source.PlayOnAwake = true;
    source.Started = true;
    source.RuntimeSoundID = 42;
    auto& listener = entity.AddComponent<AudioListener>();
    listener.Primary = false;
    listener.Volume = 0.7f;

    SceneSerializer serializer(scene);
    std::string snapshot;
    Check(serializer.SerializeToString(snapshot), "audio scene serializes");
    Check(snapshot.find("audioSource") != std::string::npos, "snapshot has audioSource");
    Check(snapshot.find("audioListener") != std::string::npos,
          "snapshot has audioListener");
    Check(serializer.DeserializeFromString(snapshot), "audio scene restores");

    bool found = false;
    for (auto [handle, restoredSource] : scene.GetRegistry().view<AudioSource>().each()) {
        Entity restored{handle, &scene};
        found = true;
        Check(restoredSource.ClipPath == "sounds/click.wav", "audio path round-trips");
        Check(restoredSource.Volume > 0.54f && restoredSource.Volume < 0.56f,
              "audio volume round-trips");
        Check(restoredSource.Loop && restoredSource.PlayOnAwake, "audio flags round-trip");
        Check(!restoredSource.Started && restoredSource.RuntimeSoundID == 0,
              "runtime audio state is reset on load");
        const auto& restoredListener = restored.GetComponent<AudioListener>();
        Check(!restoredListener.Primary && restoredListener.Volume > 0.69f &&
                  restoredListener.Volume < 0.71f,
              "audio listener round-trips");
    }
    Check(found, "restored audio entity exists");
}

void TestAudioSystemWithoutDevice() {
    using namespace engine;
    Scene scene;
    Entity entity = scene.CreateEntity("Speaker");
    entity.AddComponent<Transform>();
    auto& source = entity.AddComponent<AudioSource>();
    source.ClipPath = "sounds/click.wav";
    source.PlayOnAwake = true;

    // 測試環境不初始化音訊裝置,PlayScene 應安全地不啟動任何音效。
    AudioSystem::PlayScene(scene);
    Check(AudioSystem::GetActiveSourceCount(scene) == 0,
          "no audio source starts without audio engine");
    AudioSystem::StopScene(scene);
    Check(!source.Started && source.RuntimeSoundID == 0,
          "StopScene resets source state");

    // M30 音訊控制 API:無裝置/無效 handle 時安全回傳,不崩潰。
    const SoundHandle invalid;
    Check(!AudioEngine::PauseSound(invalid), "PauseSound safe without device");
    Check(!AudioEngine::ResumeSound(invalid), "ResumeSound safe without device");
    Check(!AudioEngine::IsSoundPlaying(invalid), "IsSoundPlaying safe without device");
    Check(!AudioEngine::SetSoundVolume(invalid, 0.5f),
          "SetSoundVolume safe without device");
    Check(AudioEngine::GetSoundVolume(invalid) == 0.0f,
          "GetSoundVolume returns 0 without device");
    Check(!AudioEngine::SetSoundLooping(invalid, true),
          "SetSoundLooping safe without device");

    Check(!AudioSystem::PlaySource(scene, entity),
          "PlaySource fails safely without audio device");
    Check(AudioSystem::SetSourceVolume(scene, entity, 0.4f) &&
              source.Volume > 0.39f && source.Volume < 0.41f,
          "SetSourceVolume updates AudioSource volume");
    AudioSystem::SetSourceVolume(scene, entity, 1.0f);
    AudioSystem::StopSource(scene, entity);
    Check(!AudioSystem::IsSourcePlaying(scene, entity),
          "IsSourcePlaying false without audio device");
}

void TestPhysicsDebugShapes() {
    using namespace engine;
    Scene scene;
    PhysicsSystem::Init({0.0f, -9.81f});

    Entity ground = scene.CreateEntity("TileGround");
    auto& groundTransform = ground.AddComponent<Transform>();
    groundTransform.Position = {0.0f, -1.0f, 0.0f};
    auto& tilemap = ground.AddComponent<Tilemap>();
    tilemap.Width = 3;
    tilemap.Height = 1;
    tilemap.TileSize = 1.0f;
    tilemap.Tiles.assign(3, 0);

    Entity box = scene.CreateEntity("Box");
    box.AddComponent<Transform>().Position = {0.0f, 2.0f, 0.0f};
    auto& rigidbody = box.AddComponent<Rigidbody2D>();
    rigidbody.Type = RigidbodyType::Dynamic;
    box.AddComponent<BoxCollider2D>().Size = {0.5f, 0.5f};

    PhysicsSystem::Update(scene, 1.0f / 60.0f);
    PhysicsSystem::Update(scene, 1.0f / 60.0f);

    std::vector<PhysicsDebugShape> shapes;
    PhysicsSystem::GetDebugShapes(shapes);
    Check(shapes.size() >= 2, "debug shapes include tilemap fixtures and rigidbody");
    bool hasDynamic = false;
    bool hasStatic = false;
    for (const PhysicsDebugShape& shape : shapes) {
        Check(shape.Vertices.size() >= 4, "debug shape has polygon vertices");
        if (shape.Dynamic) {
            hasDynamic = true;
        } else {
            hasStatic = true;
        }
    }
    Check(hasDynamic, "debug shapes mark dynamic bodies");
    Check(hasStatic, "debug shapes mark static tilemap bodies");

    PhysicsSystem::Shutdown();
}

} // namespace

int main() {
    engine::Log::Init();
    TestAudioComponentsSerialization();
    TestAudioSystemWithoutDevice();
    TestPhysicsDebugShapes();

    if (g_Failures == 0) {
        std::printf("AudioRuntimeTests: all passed\n");
        return 0;
    }
    std::printf("AudioRuntimeTests: %d failure(s)\n", g_Failures);
    return 1;
}
