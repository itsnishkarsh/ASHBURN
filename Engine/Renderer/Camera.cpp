#include "Renderer/Camera.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace Ashburn
{
    Camera::Camera(glm::vec3 position, glm::vec3 up, float yaw, float pitch)
        : m_Position(position)
        , m_Front(glm::vec3(0.0f, 0.0f, -1.0f))
        , m_Up(up)
        , m_Right(glm::vec3(1.0f, 0.0f, 0.0f))
        , m_WorldUp(up)
        , m_Yaw(yaw)
        , m_Pitch(pitch)
    {
        UpdateCameraVectors();
    }

    glm::mat4 Camera::GetViewMatrix() const
    {
        return glm::lookAt(m_Position, m_Position + m_Front, m_Up);
    }

    glm::mat4 Camera::GetProjectionMatrix(float aspectRatio) const
    {
        return glm::perspective(glm::radians(m_Fov), aspectRatio, 0.1f, 100.0f);
    }

    void Camera::ProcessKeyboard(CameraMovement direction, float deltaTime)
    {
        float velocity = m_MovementSpeed * deltaTime;

        switch (direction)
        {
            case CameraMovement::Forward:  m_Position += m_Front * velocity;   break;
            case CameraMovement::Backward: m_Position -= m_Front * velocity;   break;
            case CameraMovement::Left:     m_Position -= m_Right * velocity;   break;
            case CameraMovement::Right:    m_Position += m_Right * velocity;   break;
            case CameraMovement::Up:       m_Position += m_WorldUp * velocity; break;
            case CameraMovement::Down:     m_Position -= m_WorldUp * velocity; break;
        }
    }

    void Camera::ProcessMouseMovement(float xOffset, float yOffset, bool constrainPitch)
    {
        xOffset *= m_MouseSensitivity;
        yOffset *= m_MouseSensitivity;

        m_Yaw += xOffset;
        m_Pitch += yOffset;

        // Prevent screen flip when looking straight up or down
        if (constrainPitch)
        {
            m_Pitch = std::clamp(m_Pitch, -89.0f, 89.0f);
        }

        UpdateCameraVectors();
    }

    void Camera::UpdateCameraVectors()
    {
        glm::vec3 front{};
        front.x = std::cos(glm::radians(m_Yaw)) * std::cos(glm::radians(m_Pitch));
        front.y = std::sin(glm::radians(m_Pitch));
        front.z = std::sin(glm::radians(m_Yaw)) * std::cos(glm::radians(m_Pitch));

        m_Front = glm::normalize(front);
        m_Right = glm::normalize(glm::cross(m_Front, m_WorldUp));
        m_Up = glm::normalize(glm::cross(m_Right, m_Front));
    }
}