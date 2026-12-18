#pragma once

#include <engine/scene/Entity.h>

#include <functional>
#include <string>

namespace engine {

class Scene;
class EditorHistory;

// 簡單的編輯器面板:左側 Entity 階層 + 選取 Entity 的 Inspector。
class SceneHierarchyPanel {
public:
    explicit SceneHierarchyPanel(Scene* scene = nullptr);

    void SetScene(Scene* scene);
    void SetUiScale(float scale);
    void RequestRelayout() { m_Relayout = true; }
    void ClearSelection();
    void SetHistory(EditorHistory* history) { m_History = history; }
    void SetOnSceneModified(std::function<void()> callback) {
        m_OnSceneModified = std::move(callback);
    }
    void SetOnPrefabSaved(std::function<void()> callback) {
        m_OnPrefabSaved = std::move(callback);
    }
    void SetOnOpenAnimationEditor(std::function<void()> callback) {
        m_OnOpenAnimationEditor = std::move(callback);
    }
    void ResetInteractionState() {
        m_InspectorBefore.clear();
        m_InspectorEditName.clear();
    }

    void OnImGuiRender();

    Entity GetSelectedEntity() const { return m_Selected; }
    void SetSelectedEntity(Entity entity);
    void DeleteSelected();
    void DuplicateSelected();
    void CopySelected();
    void PasteClipboard();
    bool HasClipboard() const { return !m_ClipboardText.empty(); }

private:
    void DrawHierarchy();
    void DrawInspector();
    void DrawEntityNode(Entity entity);
    void DrawEntityContextMenu(Entity entity);
    void DrawFlatEntityRow(Entity entity);
    void DestroyEntityRecursive(Entity entity);
    void AddComponentMenu();
    void DuplicateEntity(Entity entity);
    void PasteInto(Entity parent);
    void SaveEntityAsPrefab(Entity entity);
    void DrawPrefabSection();
    std::string CaptureScene() const;
    void CommitEdit(const std::string& name, const std::string& before);
    void TrackItem(const char* name, const std::string& clickBefore);

    Scene* m_Scene = nullptr;
    EditorHistory* m_History = nullptr;
    std::function<void()> m_OnSceneModified;
    std::function<void()> m_OnPrefabSaved;
    std::function<void()> m_OnOpenAnimationEditor;
    std::string m_InspectorBefore;
    std::string m_InspectorEditName;
    Entity m_Selected;
    Entity m_DeleteRequested;
    Entity m_PendingChildParent;
    char m_Filter[128]{};
    bool m_ShowBackgroundSprites = false;
    float m_UiScale = 1.0f;
    bool m_Relayout = false;
    std::string m_ClipboardText;
};

} // namespace engine
