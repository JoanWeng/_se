#include <engine/renderer/CameraController.h>

#include <engine/Input.h>
#include <engine/KeyCodes.h>
#include <engine/events/EventDispatcher.h>
#include <engine/events/MouseEvent.h>
#include <engine/events/WindowEvent.h>

#include <algorithm>
#include <cmath>

namespace engine {

CameraController::CameraController(OrthographicCamera& camera, float aspectRatio,
                                   bool enableRotation)
    : m_Camera(camera),
      m_AspectRatio(aspectRatio),
      m_RotationEnabled(enableRotation) {
    // 沿用相機現況(場景載入後可保留平移/旋轉/縮放)。
    m_Position = m_Camera.GetPosition();
    m_Rotation = m_Camera.GetRotation();

    const float zoomFromBounds = m_Camera.GetTop() > 0.0f ? m_Camera.GetTop() : 1.0f;
    m_ZoomLevel = std::clamp(zoomFromBounds, 0.1f, 20.0f);

    m_Camera.SetPosition(m_Position);
    m_Camera.SetRotation(m_Rotation);
    SetZoomLevel(m_ZoomLevel);
}

void CameraController::OnUpdate(float dt) {
    glm::vec3 direction{0.0f};

    if (Input::IsKeyDown(KeyCode::A)) direction.x -= 1.0f;
    if (Input::IsKeyDown(KeyCode::D)) direction.x += 1.0f;
    if (Input::IsKeyDown(KeyCode::W)) direction.y += 1.0f;
    if (Input::IsKeyDown(KeyCode::S)) direction.y -= 1.0f;

    if (direction != glm::vec3(0.0f)) {
        // 拉遠時移動速度快一點,維持操作手感。
        m_Position += glm::normalize(direction) * m_TranslationSpeed * dt * m_ZoomLevel;
    }

    if (m_RotationEnabled) {
        if (Input::IsKeyDown(KeyCode::Q)) m_Rotation += m_RotationSpeed * dt;
        if (Input::IsKeyDown(KeyCode::E)) m_Rotation -= m_RotationSpeed * dt;
        m_Camera.SetRotation(m_Rotation);
    }

    m_Camera.SetPosition(m_Position);
}

void CameraController::OnEvent(Event& event) {
    EventDispatcher dispatcher(event);
    dispatcher.Dispatch<MouseScrolledEvent>([this](MouseScrolledEvent& e) {
        return OnMouseScrolled(e);
    });
    dispatcher.Dispatch<WindowResizeEvent>([this](WindowResizeEvent& e) {
        return OnWindowResized(e);
    });
}

void CameraController::OnResize(float width, float height) {
    if (width <= 0.0f || height <= 0.0f) {
        return;
    }

    m_AspectRatio = width / height;
    m_Camera.SetProjection(-m_AspectRatio * m_ZoomLevel, m_AspectRatio * m_ZoomLevel,
                           -m_ZoomLevel, m_ZoomLevel);
}

void CameraController::SetZoomLevel(float zoomLevel) {
    m_ZoomLevel = std::clamp(zoomLevel, 0.1f, 20.0f);
    m_Camera.SetProjection(-m_AspectRatio * m_ZoomLevel, m_AspectRatio * m_ZoomLevel,
                           -m_ZoomLevel, m_ZoomLevel);
}

bool CameraController::OnMouseScrolled(MouseScrolledEvent& event) {
    SetZoomLevel(m_ZoomLevel - event.GetYOffset() * 0.25f);
    return false;
}

bool CameraController::OnWindowResized(WindowResizeEvent& event) {
    OnResize(static_cast<float>(event.GetWidth()), static_cast<float>(event.GetHeight()));
    return false;
}

} // namespace engine
