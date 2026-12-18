#include <engine/scene/systems/AnimationSystem.h>

#include <engine/scene/Components.h>
#include <engine/scene/Entity.h>
#include <engine/scene/Scene.h>
#include <engine/scene/systems/ScriptSystem.h>

#include <algorithm>
#include <vector>

namespace engine {

namespace {

int FindClipIndex(const Animator& animator, const std::string& name) {
    for (std::size_t i = 0; i < animator.Clips.size(); ++i) {
        if (animator.Clips[i].Name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void FireFrameEvents(Scene& scene, entt::entity handle, const AnimationClip& clip,
                     int localFrame) {
    for (const AnimationEvent& event : clip.Events) {
        if (event.Frame == localFrame && !event.Name.empty()) {
            ScriptSystem::DispatchAnimationEvent(scene, handle, clip.Name, event.Name);
        }
    }
}

bool ApplyTransition(Scene& scene, entt::entity handle, Animator& animator,
                     SpriteRenderer* sprite, const AnimationTransition& transition) {
    const int target = FindClipIndex(animator, transition.ToClip);
    if (target < 0) {
        return false;
    }
    animator.CurrentClip = target;
    const AnimationClip& clip = animator.Clips[static_cast<std::size_t>(target)];
    animator.CurrentFrame = clip.FirstFrame;
    animator.Time = 0.0f;
    if (sprite) {
        AnimationSystem::ApplyFrame(*sprite, animator);
    }
    FireFrameEvents(scene, handle, clip, 0);
    return true;
}

bool MatchesFrom(const AnimationTransition& transition, const std::string& clipName) {
    return transition.FromClip == "*" || transition.FromClip.empty() ||
           transition.FromClip == clipName;
}

} // namespace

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

std::string AnimationSystem::GetCurrentClipName(const Animator& animator) {
    if (animator.Clips.empty()) {
        return {};
    }
    const int index = std::clamp(animator.CurrentClip, 0,
                                 static_cast<int>(animator.Clips.size()) - 1);
    return animator.Clips[static_cast<std::size_t>(index)].Name;
}

bool AnimationSystem::PlayClip(Scene& scene, Entity entity, const std::string& clipName) {
    if (!entity.IsValid() || entity.GetScene() != &scene) {
        return false;
    }
    auto* animator = scene.GetRegistry().try_get<Animator>(entity.GetHandle());
    if (!animator) {
        return false;
    }
    const int index = FindClipIndex(*animator, clipName);
    if (index < 0) {
        return false;
    }
    animator->CurrentClip = index;
    const AnimationClip& clip = animator->Clips[static_cast<std::size_t>(index)];
    animator->CurrentFrame = clip.FirstFrame;
    animator->Time = 0.0f;
    animator->Playing = true;
    auto* sprite = scene.GetRegistry().try_get<SpriteRenderer>(entity.GetHandle());
    if (sprite) {
        ApplyFrame(*sprite, *animator);
    }
    FireFrameEvents(scene, entity.GetHandle(), clip, 0);
    return true;
}

bool AnimationSystem::Trigger(Scene& scene, Entity entity, const std::string& trigger) {
    if (!entity.IsValid() || entity.GetScene() != &scene || trigger.empty()) {
        return false;
    }
    auto* animator = scene.GetRegistry().try_get<Animator>(entity.GetHandle());
    if (!animator) {
        return false;
    }
    animator->QueuedTriggers.push_back(trigger);
    return true;
}

void AnimationSystem::Update(Scene& scene, float dt) {
    auto& registry = scene.GetRegistry();
    for (auto [handle, animator] : registry.view<Animator>().each()) {
        auto* sprite = registry.try_get<SpriteRenderer>(handle);
        if (animator.Clips.empty()) {
            if (sprite) {
                ApplyFrame(*sprite, animator);
            }
            continue;
        }
        animator.CurrentClip = std::clamp(animator.CurrentClip, 0,
                                          static_cast<int>(animator.Clips.size()) - 1);

        // 先消費狀態機 trigger(依佇列順序,每次成功轉移後重新檢查目前片段)。
        if (!animator.QueuedTriggers.empty()) {
            std::vector<std::string> triggers;
            triggers.swap(animator.QueuedTriggers);
            for (const std::string& trigger : triggers) {
                const std::string currentName =
                    animator.Clips[static_cast<std::size_t>(animator.CurrentClip)].Name;
                for (const AnimationTransition& transition : animator.Transitions) {
                    if (transition.Trigger == trigger &&
                        MatchesFrom(transition, currentName) &&
                        ApplyTransition(scene, handle, animator, sprite, transition)) {
                        break;
                    }
                }
            }
        }

        const AnimationClip& clip =
            animator.Clips[static_cast<std::size_t>(animator.CurrentClip)];
        const int frameCount = std::max(1, clip.FrameCount);
        const int lastFrame = clip.FirstFrame + frameCount - 1;

        if (animator.CurrentFrame < clip.FirstFrame) {
            animator.CurrentFrame = clip.FirstFrame;
        }
        if (animator.CurrentFrame > lastFrame) {
            animator.CurrentFrame = lastFrame;
        }

        bool finishedNow = false;
        if (animator.Playing && clip.FramesPerSecond > 0.0f && dt > 0.0f) {
            const float frameDuration = 1.0f / clip.FramesPerSecond;
            animator.Time += dt;
            while (animator.Time >= frameDuration) {
                animator.Time -= frameDuration;
                if (animator.CurrentFrame >= lastFrame) {
                    if (clip.Loop) {
                        animator.CurrentFrame = clip.FirstFrame;
                        FireFrameEvents(scene, handle, clip, 0);
                    } else {
                        animator.CurrentFrame = lastFrame;
                        animator.Time = 0.0f;
                        finishedNow = true;
                        break;
                    }
                } else {
                    ++animator.CurrentFrame;
                    FireFrameEvents(scene, handle, clip,
                                    animator.CurrentFrame - clip.FirstFrame);
                }
            }
        }

        // 非循環片段播畢:找 Trigger 為空的完成轉移。
        if (finishedNow) {
            const std::string finishedName =
                animator.Clips[static_cast<std::size_t>(animator.CurrentClip)].Name;
            for (const AnimationTransition& transition : animator.Transitions) {
                if (transition.Trigger.empty() && !transition.ToClip.empty() &&
                    MatchesFrom(transition, finishedName) &&
                    ApplyTransition(scene, handle, animator, sprite, transition)) {
                    break;
                }
            }
        }

        if (sprite) {
            ApplyFrame(*sprite, animator);
        }
    }
}

} // namespace engine
