#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace engine {

class OrthographicCamera {
public:
    OrthographicCamera() { SetProjection(-1.0f, 1.0f, -1.0f, 1.0f); }
    OrthographicCamera(float left, float right, float bottom, float top) {
        SetProjection(left, right, bottom, top);
    }

    void SetProjection(float left, float right, float bottom, float top) {
        m_Left = left;
        m_Right = right;
        m_Bottom = bottom;
        m_Top = top;
        RecalculateProjectionMatrix();
    }

    const glm::vec3& GetPosition() const { return m_Position; }
    float GetRotation() const { return m_Rotation; }
    float GetZoom() const { return m_Zoom; }

    float GetLeft() const { return m_Left; }
    float GetRight() const { return m_Right; }
    float GetBottom() const { return m_Bottom; }
    float GetTop() const { return m_Top; }

    void SetPosition(const glm::vec3& position) {
        m_Position = position;
        RecalculateViewMatrix();
    }

    void SetRotation(float rotation) {
        m_Rotation = rotation;
        RecalculateViewMatrix();
    }

    // zoom > 1 表示拉遠(可見範圍變大),zoom < 1 表示拉近。
    void SetZoom(float zoom) {
        m_Zoom = zoom > 0.0f ? zoom : 0.0001f;
        RecalculateProjectionMatrix();
    }

    const glm::mat4& GetProjectionMatrix() const { return m_ProjectionMatrix; }
    const glm::mat4& GetViewMatrix() const { return m_ViewMatrix; }
    const glm::mat4& GetViewProjectionMatrix() const { return m_ViewProjectionMatrix; }

private:
    void RecalculateProjectionMatrix() {
        m_ProjectionMatrix = glm::ortho(m_Left / m_Zoom, m_Right / m_Zoom,
                                        m_Bottom / m_Zoom, m_Top / m_Zoom, -1.0f, 1.0f);
        m_ViewProjectionMatrix = m_ProjectionMatrix * m_ViewMatrix;
    }

    void RecalculateViewMatrix() {
        const glm::mat4 transform =
            glm::translate(glm::mat4(1.0f), m_Position) *
            glm::rotate(glm::mat4(1.0f), glm::radians(m_Rotation), glm::vec3(0.0f, 0.0f, 1.0f));
        m_ViewMatrix = glm::inverse(transform);
        m_ViewProjectionMatrix = m_ProjectionMatrix * m_ViewMatrix;
    }

    glm::mat4 m_ProjectionMatrix{1.0f};
    glm::mat4 m_ViewMatrix{1.0f};
    glm::mat4 m_ViewProjectionMatrix{1.0f};
    glm::vec3 m_Position{0.0f};
    float m_Rotation = 0.0f;
    float m_Zoom = 1.0f;

    float m_Left = -1.0f;
    float m_Right = 1.0f;
    float m_Bottom = -1.0f;
    float m_Top = 1.0f;
};

} // namespace engine
