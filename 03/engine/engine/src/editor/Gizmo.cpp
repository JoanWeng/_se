#include <engine/editor/Gizmo.h>

#include <glm/gtc/matrix_inverse.hpp>

#include <algorithm>
#include <cmath>

namespace engine {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

float DistanceToSegment(const glm::vec2& point, const glm::vec2& a, const glm::vec2& b) {
    const glm::vec2 ab = b - a;
    const float lengthSquared = glm::dot(ab, ab);
    if (lengthSquared <= 1e-8f) {
        return glm::length(point - a);
    }
    const float t = std::clamp(glm::dot(point - a, ab) / lengthSquared, 0.0f, 1.0f);
    return glm::length(point - (a + ab * t));
}

float WrapAngle(float angle) {
    while (angle > kPi) angle -= kTwoPi;
    while (angle < -kPi) angle += kTwoPi;
    return angle;
}

} // namespace

float Gizmo::SnapValue(float value, float step) {
    if (step <= 0.0f) {
        return value;
    }
    return std::round(value / step) * step;
}

glm::vec2 Gizmo::SnapVector(const glm::vec2& value, float step) {
    return {SnapValue(value.x, step), SnapValue(value.y, step)};
}

bool Gizmo::HitTest(GizmoMode mode, const glm::vec2& origin, float size,
                    const glm::vec2& mouseWorld, GizmoHandle& outHandle) {
    outHandle = GizmoHandle::None;
    if (size <= 0.0f) {
        return false;
    }

    const float tolerance = size * 0.12f;
    if (mode == GizmoMode::Rotate) {
        const float radius = glm::length(mouseWorld - origin);
        if (std::fabs(radius - size) <= tolerance) {
            outHandle = GizmoHandle::Ring;
            return true;
        }
        return false;
    }

    if (mode == GizmoMode::Scale && glm::length(mouseWorld - origin) <= tolerance) {
        outHandle = GizmoHandle::Uniform;
        return true;
    }

    const glm::vec2 xEnd = origin + glm::vec2(size, 0.0f);
    const glm::vec2 yEnd = origin + glm::vec2(0.0f, size);
    const float distX = DistanceToSegment(mouseWorld, origin, xEnd);
    const float distY = DistanceToSegment(mouseWorld, origin, yEnd);

    if (distX <= tolerance && distX <= distY) {
        outHandle = GizmoHandle::X;
        return true;
    }
    if (distY <= tolerance) {
        outHandle = GizmoHandle::Y;
        return true;
    }
    return false;
}

bool Gizmo::BeginDrag(GizmoDragState& state, const Transform& transform,
                      const GizmoSettings& settings, const glm::vec2& origin, float size,
                      const glm::vec2& mouseWorld) {
    GizmoHandle handle = GizmoHandle::None;
    if (!HitTest(settings.Mode, origin, size, mouseWorld, handle)) {
        state.Reset();
        return false;
    }

    state = GizmoDragState{};
    state.Active = true;
    state.Handle = handle;
    state.StartMouse = mouseWorld;
    state.Origin = origin;
    state.StartAngle = std::atan2(mouseWorld.y - origin.y, mouseWorld.x - origin.x);
    state.Size = size;
    state.StartTransform = transform;
    return true;
}

void Gizmo::UpdateDrag(GizmoDragState& state, Transform& transform,
                       const GizmoSettings& settings, const glm::mat4& parentWorld,
                       const glm::mat4& worldMatrix, const glm::vec2& mouseWorld) {
    if (!state.Active) {
        return;
    }

    switch (settings.Mode) {
    case GizmoMode::Translate: {
        const glm::vec2 worldDelta = mouseWorld - state.StartMouse;
        const glm::mat4 inverseParent = glm::inverse(parentWorld);
        const glm::vec2 localDelta =
            glm::vec2(inverseParent * glm::vec4(worldDelta, 0.0f, 0.0f));
        glm::vec2 next = glm::vec2(state.StartTransform.Position) + localDelta;
        if (settings.Snap) {
            next = SnapVector(next, settings.TranslateSnap);
        }
        transform.Position.x = next.x;
        transform.Position.y = next.y;
        break;
    }
    case GizmoMode::Rotate: {
        const float angle = std::atan2(mouseWorld.y - state.Origin.y,
                                       mouseWorld.x - state.Origin.x);
        float delta = WrapAngle(angle - state.StartAngle);
        if (settings.Snap) {
            delta = glm::radians(SnapValue(glm::degrees(delta), settings.RotateSnapDegrees));
        }
        transform.Rotation = state.StartTransform.Rotation + delta;
        break;
    }
    case GizmoMode::Scale: {
        // 世界座標軸方向(忽略縮放長度)。
        glm::vec2 xAxis = glm::vec2(worldMatrix * glm::vec4(1.0f, 0.0f, 0.0f, 0.0f));
        glm::vec2 yAxis = glm::vec2(worldMatrix * glm::vec4(0.0f, 1.0f, 0.0f, 0.0f));
        if (glm::length(xAxis) > 1e-6f) xAxis = glm::normalize(xAxis);
        if (glm::length(yAxis) > 1e-6f) yAxis = glm::normalize(yAxis);

        const glm::vec2 delta = mouseWorld - state.StartMouse;
        const float factorX = 1.0f + glm::dot(delta, xAxis) / std::max(state.Size, 1e-4f);
        const float factorY = 1.0f + glm::dot(delta, yAxis) / std::max(state.Size, 1e-4f);
        float scaleX = state.StartTransform.Scale.x;
        float scaleY = state.StartTransform.Scale.y;
        if (state.Handle == GizmoHandle::X || state.Handle == GizmoHandle::Uniform) {
            scaleX *= factorX;
        }
        if (state.Handle == GizmoHandle::Y || state.Handle == GizmoHandle::Uniform) {
            scaleY *= factorY;
        }
        if (settings.Snap) {
            scaleX = SnapValue(scaleX, settings.ScaleSnap);
            scaleY = SnapValue(scaleY, settings.ScaleSnap);
        }
        transform.Scale.x = std::max(scaleX, 0.001f);
        transform.Scale.y = std::max(scaleY, 0.001f);
        break;
    }
    }
}

} // namespace engine
