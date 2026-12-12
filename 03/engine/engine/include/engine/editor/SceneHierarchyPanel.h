#pragma once

#include <engine/scene/Entity.h>

namespace engine {

class Scene;

// 簡單的編輯器面板:左側 Entity 階層 + 選取 Entity 的 Inspector。
class SceneHierarchyPanel {
public:
    explicit SceneHierarchyPanel(Scene* scene = nullptr);

    void SetScene(Scene* scene);
    void ClearSelection();

    void OnImGuiRender();

    Entity GetSelectedEntity() const { return m_Selected; }
    void SetSelectedEntity(Entity entity);

private:
    void DrawHierarchy();
    void DrawInspector();

    Scene* m_Scene = nullptr;
    Entity m_Selected;
    char m_Filter[128]{};
    bool m_ShowBackgroundSprites = false;
};

} // namespace engine
