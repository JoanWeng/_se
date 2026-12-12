#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace engine {

class PerspectiveCamera {
public:
    PerspectiveCamera(float fovDegrees = 45.0f, float aspect = 16.0f / 9.0f,
                      float nearPlane = 0.1f, float farPlane = 100.0f)
        : m_Fov(fovDegrees), m_Aspect(aspect), m_Near(nearPlane), m_Far(farPlane) {
        RecalculateProjectionMatrix();
        RecalculateViewMatrix();
    }

    void SetProjection(float fovDegrees, float aspect, float nearPlane, float farPlane) {
        m_Fov = fovDegrees;
        m_Aspect = aspect;
        m_Near = nearPlane;
        m_Far = farPlane;
        RecalculateProjectionMatrix();
    }

    void SetPosition(const glm::vec3& position) {
        m_Position = position;
        RecalculateViewMatrix();
    }

    void LookAt(const glm::vec3& target, const glm::vec3& up = {0.0f, 1.0f, 0.0f}) {
        m_Target = target;
        m_Up = up;
        RecalculateViewMatrix();
    }

    const glm::vec3& GetPosition() const { return m_Position; }
    const glm::vec3& GetTarget() const { return m_Target; }
    float GetFov() const { return m_Fov; }
    float GetAspect() const { return m_Aspect; }

    const glm::mat4& GetProjectionMatrix() const { return m_ProjectionMatrix; }
    const glm::mat4& GetViewMatrix() const { return m_ViewMatrix; }
    const glm::mat4& GetViewProjectionMatrix() const { return m_ViewProjectionMatrix; }

private:
    void RecalculateProjectionMatrix() {
        m_ProjectionMatrix =
            glm::perspective(glm::radians(m_Fov), m_Aspect, m_Near, m_Far);
        m_ViewProjectionMatrix = m_ProjectionMatrix * m_ViewMatrix;
    }

    void RecalculateViewMatrix() {
        m_ViewMatrix = glm::lookAt(m_Position, m_Target, m_Up);
        m_ViewProjectionMatrix = m_ProjectionMatrix * m_ViewMatrix;
    }

    glm::mat4 m_ProjectionMatrix{1.0f};
    glm::mat4 m_ViewMatrix{1.0f};
    glm::mat4 m_ViewProjectionMatrix{1.0f};

    glm::vec3 m_Position{0.0f, 0.0f, 3.0f};
    glm::vec3 m_Target{0.0f};
    glm::vec3 m_Up{0.0f, 1.0f, 0.0f};

    float m_Fov = 45.0f;
    float m_Aspect = 16.0f / 9.0f;
    float m_Near = 0.1f;
    float m_Far = 100.0f;
};

} // namespace engine
