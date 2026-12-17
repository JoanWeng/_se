#pragma once

#include <engine/scene/Components.h>

#include <glm/glm.hpp>

namespace engine {

enum class GizmoMode { Translate, Rotate, Scale };

enum class GizmoHandle { None, X, Y, Ring, Uniform };

struct GizmoSettings {
    GizmoMode Mode = GizmoMode::Translate;
    bool Snap = false;
    float TranslateSnap = 0.1f;
    float RotateSnapDegrees = 15.0f;
    float ScaleSnap = 0.1f;
};

struct GizmoDragState {
    bool Active = false;
    GizmoHandle Handle = GizmoHandle::None;
    glm::vec2 StartMouse{0.0f};
    glm::vec2 Origin{0.0f};
    float StartAngle = 0.0f;
    float Size = 1.0f;
    Transform StartTransform;

    void Reset() { *this = GizmoDragState{}; }
};

// 2D 編輯器 Gizmo 的命中測試與拖曳計算(純資料,方便單元測試)。
class Gizmo {
public:
    static float SnapValue(float value, float step);
    static glm::vec2 SnapVector(const glm::vec2& value, float step);

    static bool HitTest(GizmoMode mode, const glm::vec2& origin, float size,
                        const glm::vec2& mouseWorld, GizmoHandle& outHandle);

    static bool BeginDrag(GizmoDragState& state, const Transform& transform,
                          const GizmoSettings& settings, const glm::vec2& origin,
                          float size, const glm::vec2& mouseWorld);

    // parentWorld 為父 Entity 的世界矩陣;根 Entity 傳單位矩陣。
    static void UpdateDrag(GizmoDragState& state, Transform& transform,
                           const GizmoSettings& settings, const glm::mat4& parentWorld,
                           const glm::mat4& worldMatrix, const glm::vec2& mouseWorld);
};

} // namespace engine
