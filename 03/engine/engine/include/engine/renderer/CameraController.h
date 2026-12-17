#pragma once

#include <engine/renderer/OrthographicCamera.h>

namespace engine {

class Event;
class MouseScrolledEvent;
class WindowResizeEvent;

// 操作外部擁有的相機(通常來自 CameraComponent),本身不持有相機。
class CameraController {
public:
    CameraController(OrthographicCamera& camera, float aspectRatio, bool enableRotation = false);

    void OnUpdate(float dt);
    void OnEvent(Event& event);
    void OnResize(float width, float height);

    OrthographicCamera& GetCamera() { return m_Camera; }
    const OrthographicCamera& GetCamera() const { return m_Camera; }

    float GetZoomLevel() const { return m_ZoomLevel; }
    void SetZoomLevel(float zoomLevel);

    // 視口平移(滑鼠中鍵拖曳):worldDelta 為拖曳造成的世界位移。
    void Pan(const glm::vec2& worldDelta);

    // 重設視角:位置與旋轉歸零、縮放回到 1.0。
    void Reset();

private:
    bool OnMouseScrolled(MouseScrolledEvent& event);
    bool OnWindowResized(WindowResizeEvent& event);

    OrthographicCamera& m_Camera;
    float m_AspectRatio;
    float m_ZoomLevel = 1.0f;
    bool m_RotationEnabled = false;

    float m_Rotation = 0.0f;
    float m_RotationSpeed = 90.0f;
};

} // namespace engine
