#pragma once

#include <engine/scene/Entity.h>

#include <functional>
#include <string>

namespace engine {

class Scene;
class EditorHistory;

// 動畫片段與時間軸面板(嵌在 Sandbox 的 Tools 視窗中)。
class AnimationPanel {
public:
    void SetScene(Scene* scene);
    void SetSelectedEntity(Entity entity) { m_Selected = entity; }
    void SetHistory(EditorHistory* history) { m_History = history; }
    void SetOnSceneModified(std::function<void()> callback) {
        m_OnSceneModified = std::move(callback);
    }
    void SetEditingEnabled(bool enabled) { m_EditingEnabled = enabled; }
    void ResetInteractionState();

    void DrawContents();

private:
    std::string CaptureScene() const;
    void CommitEdit(const std::string& name, const std::string& before);
    void TrackItem(const char* name, const std::string& clickBefore);

    Scene* m_Scene = nullptr;
    Entity m_Selected;
    EditorHistory* m_History = nullptr;
    std::function<void()> m_OnSceneModified;
    std::string m_EditBefore;
    std::string m_EditName;
    bool m_EditingEnabled = true;
};

} // namespace engine
