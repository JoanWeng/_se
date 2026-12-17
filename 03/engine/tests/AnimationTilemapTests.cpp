#include <engine/Log.h>
#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/scene/systems/AnimationSystem.h>
#include <engine/scene/systems/PhysicsSystem.h>

#include <cmath>
#include <cstdio>
#include <string>

namespace {

int g_Failures = 0;

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

bool Near(float a, float b, float epsilon = 0.001f) {
    return std::fabs(a - b) <= epsilon;
}

void TestFrameUV() {
    using namespace engine;
    const glm::vec4 frame0 = AnimationSystem::GetFrameUV(0, 4, 2);
    Check(Near(frame0.x, 0.0f) && Near(frame0.y, 0.0f) &&
              Near(frame0.z, 0.25f) && Near(frame0.w, 0.5f),
          "frame 0 UV");
    const glm::vec4 frame3 = AnimationSystem::GetFrameUV(3, 4, 2);
    Check(Near(frame3.x, 0.75f) && Near(frame3.z, 1.0f), "frame 3 UV");
    const glm::vec4 frame4 = AnimationSystem::GetFrameUV(4, 4, 2);
    Check(Near(frame4.x, 0.0f) && Near(frame4.y, 0.5f) &&
              Near(frame4.w, 1.0f),
          "frame 4 UV starts second row");
    const glm::vec4 clamped = AnimationSystem::GetFrameUV(99, 4, 2);
    Check(Near(clamped.x, 0.75f) && Near(clamped.y, 0.5f), "frame UV clamps");
    const glm::vec4 invalid = AnimationSystem::GetFrameUV(2, 0, 0);
    Check(Near(invalid.z, 1.0f) && Near(invalid.w, 1.0f), "invalid grid uses full UV");
}

void TestAnimationPlayback() {
    using namespace engine;
    Scene scene;
    Entity entity = scene.CreateEntity("Hero");
    auto& sprite = entity.AddComponent<SpriteRenderer>();
    sprite.Columns = 4;
    sprite.Rows = 2;
    auto& animator = entity.AddComponent<Animator>();
    animator.Clips.clear();
    animator.Clips.push_back(AnimationClip{
        .Name = "Walk", .FirstFrame = 0, .FrameCount = 4, .FramesPerSecond = 10.0f,
        .Loop = true});

    AnimationSystem::Update(scene, 0.1f);
    Check(animator.CurrentFrame == 1, "animation advances one frame");
    Check(Near(sprite.TexCoords.x, 0.25f), "sprite UV follows animation");

    AnimationSystem::Update(scene, 0.25f);
    Check(animator.CurrentFrame == 3, "animation advances multiple frames");

    AnimationSystem::Update(scene, 0.1f);
    Check(animator.CurrentFrame == 0, "looping clip wraps to first frame");

    animator.CurrentClip = 0;
    animator.Clips[0].Loop = false;
    animator.CurrentFrame = 2;
    animator.Time = 0.0f;
    AnimationSystem::Update(scene, 1.0f);
    Check(animator.CurrentFrame == 3, "non-loop clip stops on last frame");
    AnimationSystem::Update(scene, 1.0f);
    Check(animator.CurrentFrame == 3, "non-loop clip stays on last frame");

    animator.Playing = false;
    animator.CurrentFrame = 1;
    AnimationSystem::Update(scene, 1.0f);
    Check(animator.CurrentFrame == 1, "paused animation does not advance");
}

void TestSceneSerialization() {
    using namespace engine;
    Scene scene;
    Entity entity = scene.CreateEntity("AnimatedTilemap");
    auto& sprite = entity.AddComponent<SpriteRenderer>();
    sprite.Columns = 4;
    sprite.Rows = 2;
    auto& animator = entity.AddComponent<Animator>();
    animator.Clips.clear();
    animator.Clips.push_back(AnimationClip{
        .Name = "Idle", .FirstFrame = 0, .FrameCount = 2, .FramesPerSecond = 4.0f,
        .Loop = true});
    animator.Clips.push_back(AnimationClip{
        .Name = "Attack", .FirstFrame = 4, .FrameCount = 4, .FramesPerSecond = 12.0f,
        .Loop = false});
    animator.CurrentClip = 1;
    animator.CurrentFrame = 5;
    animator.Playing = false;

    auto& tilemap = entity.AddComponent<Tilemap>();
    tilemap.Width = 3;
    tilemap.Height = 2;
    tilemap.TileSize = 0.25f;
    tilemap.TexturePath = "textures/tileset.png";
    tilemap.Columns = 4;
    tilemap.Rows = 1;
    tilemap.Color = {0.8f, 0.9f, 1.0f, 1.0f};
    tilemap.Tiles = {0, 1, -1, 3, 2, 0};

    SceneSerializer serializer(scene);
    std::string snapshot;
    Check(serializer.SerializeToString(snapshot), "scene with animation/tilemap serializes");
    Check(snapshot.find("\"animator\"") != std::string::npos, "snapshot has animator");
    Check(snapshot.find("\"tilemap\"") != std::string::npos, "snapshot has tilemap");
    Check(serializer.DeserializeFromString(snapshot), "scene snapshot restores");

    bool found = false;
    for (auto [handle, restoredSprite] :
         scene.GetRegistry().view<SpriteRenderer>().each()) {
        Entity restored{handle, &scene};
        if (!restored.HasComponent<Animator>()) {
            continue;
        }
        found = true;
        const auto& restoredAnimator = restored.GetComponent<Animator>();
        Check(restoredSprite.Columns == 4 && restoredSprite.Rows == 2,
              "sprite sheet grid round-trips");
        Check(restoredAnimator.Clips.size() == 2, "animation clips round-trip");
        Check(restoredAnimator.Clips[1].Name == "Attack" &&
                  restoredAnimator.Clips[1].FirstFrame == 4 &&
                  restoredAnimator.Clips[1].FrameCount == 4 &&
                  !restoredAnimator.Clips[1].Loop,
              "clip fields round-trip");
        Check(restoredAnimator.CurrentClip == 1 && restoredAnimator.CurrentFrame == 5 &&
                  !restoredAnimator.Playing,
              "animator runtime selection round-trips");
        Check(Near(restoredSprite.TexCoords.x, 0.25f) &&
                  Near(restoredSprite.TexCoords.y, 0.5f),
              "restored sprite shows animator frame");

        const auto& restoredTilemap = restored.GetComponent<Tilemap>();
        Check(restoredTilemap.Width == 3 && restoredTilemap.Height == 2 &&
                  Near(restoredTilemap.TileSize, 0.25f),
              "tilemap size round-trips");
        Check(restoredTilemap.TexturePath == "textures/tileset.png" &&
                  restoredTilemap.Columns == 4 && restoredTilemap.Rows == 1,
              "tilemap atlas round-trips");
        Check(restoredTilemap.Tiles == std::vector<int>({0, 1, -1, 3, 2, 0}),
              "tilemap cells round-trip");
    }
    Check(found, "restored animated tilemap entity exists");
}

void TestTilemapCollision() {
    using namespace engine;
    Scene scene;
    PhysicsSystem::Init({0.0f, -9.81f});

    Entity tilemapEntity = scene.CreateEntity("GroundTiles");
    auto& transform = tilemapEntity.AddComponent<Transform>();
    transform.Position = {0.0f, -1.0f, 0.0f};
    auto& tilemap = tilemapEntity.AddComponent<Tilemap>();
    tilemap.Width = 8;
    tilemap.Height = 1;
    tilemap.TileSize = 1.0f;
    tilemap.Tiles.assign(8, 0);

    Entity box = scene.CreateEntity("Box");
    auto& boxTransform = box.AddComponent<Transform>();
    boxTransform.Position = {0.0f, 3.0f, 0.0f};
    auto& rigidbody = box.AddComponent<Rigidbody2D>();
    rigidbody.Type = RigidbodyType::Dynamic;
    auto& collider = box.AddComponent<BoxCollider2D>();
    collider.Size = {0.5f, 0.5f};

    for (int i = 0; i < 180; ++i) {
        PhysicsSystem::Update(scene, 1.0f / 60.0f);
    }

    Check(tilemap.RuntimeBody != nullptr, "tilemap collision body is created");
    Check(boxTransform.Position.y > -0.6f, "box rests on tilemap, not through it");
    Check(boxTransform.Position.y < 1.0f, "box falls onto tilemap");

    PhysicsSystem::Shutdown();
}

} // namespace

int main() {
    engine::Log::Init();
    TestFrameUV();
    TestAnimationPlayback();
    TestSceneSerialization();
    TestTilemapCollision();

    if (g_Failures == 0) {
        std::printf("AnimationTilemapTests: all passed\n");
        return 0;
    }
    std::printf("AnimationTilemapTests: %d failure(s)\n", g_Failures);
    return 1;
}
