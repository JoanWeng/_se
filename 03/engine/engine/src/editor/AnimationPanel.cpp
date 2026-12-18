#include <engine/editor/AnimationPanel.h>

#include <engine/Log.h>
#include <engine/editor/EditorHistory.h>
#include <engine/scene/Components.h>
#include <engine/scene/Scene.h>
#include <engine/scene/SceneSerializer.h>
#include <engine/scene/systems/AnimationSystem.h>

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>

namespace engine {

namespace {

void CopyToBuffer(char* buffer, std::size_t size, const std::string& value) {
    std::snprintf(buffer, size, "%s", value.c_str());
}

} // namespace

void AnimationPanel::SetScene(Scene* scene) {
    m_Scene = scene;
    ResetInteractionState();
}

void AnimationPanel::ResetInteractionState() {
    m_EditBefore.clear();
    m_EditName.clear();
}

std::string AnimationPanel::CaptureScene() const {
    if (!m_Scene) {
        return {};
    }
    SceneSerializer serializer(*m_Scene);
    std::string text;
    serializer.SerializeToString(text);
    return text;
}

void AnimationPanel::CommitEdit(const std::string& name, const std::string& before) {
    if (!m_Scene || before.empty()) {
        return;
    }
    const std::string after = CaptureScene();
    if (after.empty() || after == before) {
        return;
    }
    if (m_History) {
        m_History->Push(name, before, after);
    }
    if (m_OnSceneModified) {
        m_OnSceneModified();
    }
}

void AnimationPanel::TrackItem(const char* name, const std::string& clickBefore) {
    if (ImGui::IsItemActivated()) {
        m_EditBefore = CaptureScene();
        m_EditName = name;
    }
    const bool deactivatedAfterEdit = ImGui::IsItemDeactivatedAfterEdit();
    if (ImGui::IsItemEdited() && m_EditBefore.empty() && !clickBefore.empty()) {
        CommitEdit(name, clickBefore);
    }
    if (deactivatedAfterEdit) {
        const std::string before =
            m_EditBefore.empty() ? clickBefore : m_EditBefore;
        CommitEdit(name, before);
        m_EditBefore.clear();
        m_EditName.clear();
    } else if (ImGui::IsItemDeactivated() && !deactivatedAfterEdit) {
        m_EditBefore.clear();
        m_EditName.clear();
    }
}

void AnimationPanel::DrawContents() {
    if (!m_Scene || !m_Selected.IsValid() || m_Selected.GetScene() != m_Scene) {
        ImGui::TextDisabled("Select an entity with SpriteRenderer/Animator.");
        return;
    }

    std::string clickBefore;
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        clickBefore = CaptureScene();
    }

    ImGui::BeginDisabled(!m_EditingEnabled);

    if (!m_Selected.HasComponent<Animator>()) {
        ImGui::TextDisabled("Entity has no Animator.");
        if (ImGui::Button("Add Animator")) {
            const std::string before = CaptureScene();
            auto& animator = m_Selected.AddComponent<Animator>();
            animator.Clips.clear();
            AnimationClip clip;
            if (m_Selected.HasComponent<SpriteRenderer>()) {
                const auto& sprite = m_Selected.GetComponent<SpriteRenderer>();
                clip.FrameCount = std::max(1, sprite.Columns * sprite.Rows);
            }
            animator.Clips.push_back(clip);
            CommitEdit("Add Component: Animator", before);
        }
        ImGui::EndDisabled();
        return;
    }

    auto& animator = m_Selected.GetComponent<Animator>();
    if (animator.Clips.empty()) {
        animator.Clips.push_back(AnimationClip{});
    }
    animator.CurrentClip =
        std::clamp(animator.CurrentClip, 0, static_cast<int>(animator.Clips.size()) - 1);
    AnimationClip& clip = animator.Clips[animator.CurrentClip];

    if (!m_Selected.HasComponent<SpriteRenderer>()) {
        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.4f, 1.0f),
                           "Animator needs a SpriteRenderer.");
    }

    if (ImGui::Button(animator.Playing ? "Pause Preview" : "Play Preview")) {
        const std::string before = CaptureScene();
        animator.Playing = !animator.Playing;
        CommitEdit("Toggle Animation Preview", before);
    }
    ImGui::SameLine();
    if (ImGui::Button("Add Clip")) {
        const std::string before = CaptureScene();
        AnimationClip newClip;
        newClip.Name = "Clip " + std::to_string(animator.Clips.size() + 1);
        newClip.FirstFrame = clip.FirstFrame;
        newClip.FrameCount = clip.FrameCount;
        newClip.FramesPerSecond = clip.FramesPerSecond;
        animator.Clips.push_back(newClip);
        animator.CurrentClip = static_cast<int>(animator.Clips.size()) - 1;
        CommitEdit("Add Animation Clip", before);
        ImGui::EndDisabled();
        return;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(animator.Clips.size() <= 1);
    if (ImGui::Button("Remove Clip")) {
        const std::string before = CaptureScene();
        animator.Clips.erase(animator.Clips.begin() + animator.CurrentClip);
        animator.CurrentClip =
            std::clamp(animator.CurrentClip, 0, static_cast<int>(animator.Clips.size()) - 1);
        CommitEdit("Remove Animation Clip", before);
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        return;
    }
    ImGui::EndDisabled();

    std::vector<const char*> clipNames;
    clipNames.reserve(animator.Clips.size());
    for (const AnimationClip& entry : animator.Clips) {
        clipNames.push_back(entry.Name.c_str());
    }
    if (ImGui::Combo("Clip", &animator.CurrentClip, clipNames.data(),
                     static_cast<int>(clipNames.size()))) {
        animator.CurrentFrame = animator.Clips[animator.CurrentClip].FirstFrame;
        animator.Time = 0.0f;
    }
    TrackItem("Select Animation Clip", clickBefore);

    char nameBuffer[128];
    CopyToBuffer(nameBuffer, sizeof(nameBuffer), clip.Name);
    if (ImGui::InputText("Name", nameBuffer, sizeof(nameBuffer))) {
        clip.Name = nameBuffer;
    }
    TrackItem("Rename Animation Clip", clickBefore);

    ImGui::DragInt("First frame", &clip.FirstFrame, 0.1f, 0, 255);
    TrackItem("Edit Clip First Frame", clickBefore);
    ImGui::DragInt("Frame count", &clip.FrameCount, 0.1f, 1, 256);
    TrackItem("Edit Clip Frame Count", clickBefore);
    ImGui::DragFloat("FPS", &clip.FramesPerSecond, 0.1f, 0.1f, 60.0f);
    TrackItem("Edit Clip FPS", clickBefore);
    ImGui::Checkbox("Loop", &clip.Loop);
    TrackItem("Edit Clip Loop", clickBefore);

    if (m_Selected.HasComponent<SpriteRenderer>()) {
        auto& sprite = m_Selected.GetComponent<SpriteRenderer>();
        int totalFrames = std::max(1, sprite.Columns * sprite.Rows);
        ImGui::Text("Timeline (%d x %d = %d frames)", sprite.Columns, sprite.Rows,
                    totalFrames);
        ImGui::BeginChild("##Timeline", ImVec2(0.0f, 54.0f), true,
                          ImGuiWindowFlags_HorizontalScrollbar);
        const int lastClipFrame =
            clip.FirstFrame + std::max(1, clip.FrameCount) - 1;
        for (int frame = 0; frame < totalFrames; ++frame) {
            ImGui::PushID(frame);
            const bool inClip = frame >= clip.FirstFrame && frame <= lastClipFrame;
            const bool current = frame == animator.CurrentFrame;
            if (current) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.95f, 0.72f, 0.2f, 1.0f));
            } else if (inClip) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.48f, 0.72f, 1.0f));
            } else {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.22f, 0.25f, 1.0f));
            }
            char label[16];
            std::snprintf(label, sizeof(label), "%d", frame);
            if (ImGui::Button(label, ImVec2(28.0f, 26.0f))) {
                animator.CurrentFrame = frame;
                animator.Time = 0.0f;
                AnimationSystem::ApplyFrame(sprite, animator);
            }
            ImGui::PopStyleColor();
            if (frame + 1 < totalFrames) {
                ImGui::SameLine();
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        if (ImGui::Button("Reset to Clip Start")) {
            animator.CurrentFrame = clip.FirstFrame;
            animator.Time = 0.0f;
            AnimationSystem::ApplyFrame(sprite, animator);
        }
        ImGui::SameLine();
        ImGui::Text("Current: %d", animator.CurrentFrame);
    }

    ImGui::Separator();
    ImGui::Text("Animation Events (relative frame)");
    int removeEventIndex = -1;
    for (int i = 0; i < static_cast<int>(clip.Events.size()); ++i) {
        ImGui::PushID(i);
        AnimationEvent& event = clip.Events[static_cast<std::size_t>(i)];
        const int maxEventFrame = std::max(0, clip.FrameCount - 1);
        ImGui::SetNextItemWidth(80.0f);
        if (ImGui::DragInt("Frame##Event", &event.Frame, 0.1f, 0, maxEventFrame)) {
            event.Frame = std::clamp(event.Frame, 0, maxEventFrame);
        }
        TrackItem("Edit Animation Event Frame", clickBefore);
        char eventName[128];
        CopyToBuffer(eventName, sizeof(eventName), event.Name);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(150.0f);
        if (ImGui::InputText("Name##Event", eventName, sizeof(eventName))) {
            event.Name = eventName;
        }
        TrackItem("Edit Animation Event Name", clickBefore);
        ImGui::SameLine();
        if (ImGui::Button("Remove##Event")) {
            removeEventIndex = i;
        }
        ImGui::PopID();
    }
    if (removeEventIndex >= 0) {
        const std::string before = CaptureScene();
        clip.Events.erase(clip.Events.begin() + removeEventIndex);
        CommitEdit("Remove Animation Event", before);
        ImGui::EndDisabled();
        return;
    }
    if (ImGui::Button("Add Event")) {
        const std::string before = CaptureScene();
        clip.Events.push_back(AnimationEvent{0, "event"});
        CommitEdit("Add Animation Event", before);
    }

    ImGui::Separator();
    ImGui::Text("State Machine Transitions");
    ImGui::TextDisabled("Empty trigger = auto transition when clip finishes.");
    int removeTransitionIndex = -1;
    for (int i = 0; i < static_cast<int>(animator.Transitions.size()); ++i) {
        ImGui::PushID(1000 + i);
        AnimationTransition& transition = animator.Transitions[static_cast<std::size_t>(i)];
        char fromBuffer[128];
        char toBuffer[128];
        char triggerBuffer[128];
        CopyToBuffer(fromBuffer, sizeof(fromBuffer), transition.FromClip);
        CopyToBuffer(toBuffer, sizeof(toBuffer), transition.ToClip);
        CopyToBuffer(triggerBuffer, sizeof(triggerBuffer), transition.Trigger);
        ImGui::SetNextItemWidth(100.0f);
        if (ImGui::InputText("From", fromBuffer, sizeof(fromBuffer))) {
            transition.FromClip = fromBuffer;
        }
        TrackItem("Edit Transition From", clickBefore);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100.0f);
        if (ImGui::InputText("To", toBuffer, sizeof(toBuffer))) {
            transition.ToClip = toBuffer;
        }
        TrackItem("Edit Transition To", clickBefore);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100.0f);
        if (ImGui::InputText("Trigger", triggerBuffer, sizeof(triggerBuffer))) {
            transition.Trigger = triggerBuffer;
        }
        TrackItem("Edit Transition Trigger", clickBefore);
        ImGui::SameLine();
        if (ImGui::Button("Remove##Transition")) {
            removeTransitionIndex = i;
        }
        ImGui::PopID();
    }
    if (removeTransitionIndex >= 0) {
        const std::string before = CaptureScene();
        animator.Transitions.erase(animator.Transitions.begin() + removeTransitionIndex);
        CommitEdit("Remove Animation Transition", before);
        ImGui::EndDisabled();
        return;
    }
    if (ImGui::Button("Add Transition")) {
        const std::string before = CaptureScene();
        AnimationTransition transition;
        transition.FromClip = clip.Name;
        transition.ToClip = animator.Clips.empty() ? std::string{} : animator.Clips[0].Name;
        animator.Transitions.push_back(std::move(transition));
        CommitEdit("Add Animation Transition", before);
    }

    ImGui::EndDisabled();
}

} // namespace engine
