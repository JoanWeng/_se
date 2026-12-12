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

    void SetTranslationSpeed(float speed) { m_TranslationSpeed = speed; }

private:
    bool OnMouseScrolled(MouseScrolledEvent& event);
    bool OnWindowResized(WindowResizeEvent& event);

    OrthographicCamera& m_Camera;
    float m_AspectRatio;
    float m_ZoomLevel = 1.0f;
    bool m_RotationEnabled = false;

    glm::vec3 m_Position{0.0f};
    float m_Rotation = 0.0f;

    float m_TranslationSpeed = 2.5f;
    float m_RotationSpeed = 90.0f;
};

} // namespace engine
