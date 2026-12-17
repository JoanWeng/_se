#include <engine/scene/systems/AnimationSystem.h>

#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>

#include <algorithm>

namespace engine {

glm::vec4 AnimationSystem::GetFrameUV(int frame, int columns, int rows) {
    if (columns <= 0 || rows <= 0) {
        return {0.0f, 0.0f, 1.0f, 1.0f};
    }
    const int maxFrame = columns * rows - 1;
    frame = std::clamp(frame, 0, maxFrame);
    const int column = frame % columns;
    const int row = frame / columns;
    const float width = 1.0f / static_cast<float>(columns);
    const float height = 1.0f / static_cast<float>(rows);
    return {static_cast<float>(column) * width, static_cast<float>(row) * height,
            static_cast<float>(column + 1) * width,
            static_cast<float>(row + 1) * height};
}

void AnimationSystem::ApplyFrame(const SpriteRenderer& sprite, const Animator& animator) {
    auto& mutableSprite = const_cast<SpriteRenderer&>(sprite);
    mutableSprite.TexCoords =
        GetFrameUV(animator.CurrentFrame, sprite.Columns, sprite.Rows);
}

void AnimationSystem::Update(Scene& scene, float dt) {
    for (auto [handle, animator, sprite] :
         scene.GetRegistry().view<Animator, SpriteRenderer>().each()) {
        (void)handle;
        if (animator.Clips.empty()) {
            ApplyFrame(sprite, animator);
            continue;
        }
        animator.CurrentClip =
            std::clamp(animator.CurrentClip, 0, static_cast<int>(animator.Clips.size()) - 1);
        const AnimationClip& clip = animator.Clips[animator.CurrentClip];
        const int frameCount = std::max(1, clip.FrameCount);
        const int lastFrame = clip.FirstFrame + frameCount - 1;

        if (animator.CurrentFrame < clip.FirstFrame) {
            animator.CurrentFrame = clip.FirstFrame;
        }
        if (animator.CurrentFrame > lastFrame) {
            animator.CurrentFrame = lastFrame;
        }

        if (animator.Playing && clip.FramesPerSecond > 0.0f && dt > 0.0f) {
            const float frameDuration = 1.0f / clip.FramesPerSecond;
            animator.Time += dt;
            while (animator.Time >= frameDuration) {
                animator.Time -= frameDuration;
                if (animator.CurrentFrame >= lastFrame) {
                    if (clip.Loop) {
                        animator.CurrentFrame = clip.FirstFrame;
                    } else {
                        animator.CurrentFrame = lastFrame;
                        animator.Time = 0.0f;
                        break;
                    }
                } else {
                    ++animator.CurrentFrame;
                }
            }
        }

        ApplyFrame(sprite, animator);
    }
}

} // namespace engine
