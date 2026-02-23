#include "Camera.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/rotate_vector.hpp> // For glm::rotate
#include <iostream>

namespace gps {

    //Camera constructor
    Camera::Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp) {
        this->cameraPosition = cameraPosition;
        this->cameraTarget = cameraTarget;

        // Calculate the initial front direction vector
        this->cameraFrontDirection = glm::normalize(cameraTarget - cameraPosition);

        // Use the world up vector to calculate the camera's right vector
        // Note: We use the provided 'cameraUp' as the world's up vector
        this->cameraRightDirection = glm::normalize(glm::cross(this->cameraFrontDirection, cameraUp));

        // Re-calculate the camera's actual up vector (orthogonal to both front and right)
        this->cameraUpDirection = glm::normalize(glm::cross(this->cameraRightDirection, this->cameraFrontDirection));
    }

    //return the view matrix, using the glm::lookAt() function
    glm::mat4 Camera::getViewMatrix() {
        // The target point is the camera's position plus its front direction
        return glm::lookAt(cameraPosition, cameraPosition + cameraFrontDirection, cameraUpDirection);
    }

    //update the camera internal parameters following a camera move event
    void Camera::move(MOVE_DIRECTION direction, float speed) {
        // We use a "fly" camera here. For a "ground" camera, you would
        // zero-out the .y component of the front/right vectors for movement.
        switch (direction) {
        case MOVE_FORWARD:
            cameraPosition += cameraFrontDirection * speed;
            break;
        case MOVE_BACKWARD:
            cameraPosition -= cameraFrontDirection * speed;
            break;
        case MOVE_RIGHT:
            cameraPosition += cameraRightDirection * speed;
            break;
        case MOVE_LEFT:
            cameraPosition -= cameraRightDirection * speed;
            break;
        }
    }

    //update the camera internal parameters following a camera rotate event
    //yaw - camera rotation around the y axis
    //pitch - camera rotation around the x axis
    void Camera::rotate(float pitch, float yaw) {
        // 1. Apply Pitch (rotation around the camera's local Right axis)

        // We need to clamp the pitch to prevent flipping upside down.
        // Get the current pitch angle by checking the .y component of the front vector
        float currentPitch = glm::degrees(asin(cameraFrontDirection.y));

        // Clamp the new pitch value
        if (currentPitch + pitch > 89.0f) {
            pitch = 89.0f - currentPitch;
        }
        else if (currentPitch + pitch < -89.0f) {
            pitch = -89.0f - currentPitch;
        }

        // Apply the (potentially clamped) pitch rotation
        cameraFrontDirection = glm::normalize(glm::rotate(glm::mat4(1.0f), glm::radians(pitch), cameraRightDirection) * glm::vec4(cameraFrontDirection, 0.0f));

        // 2. Apply Yaw (rotation around the WORLD Up axis)
        // This prevents the camera from "rolling" as it turns.
        glm::vec3 worldUp = glm::vec3(0.0f, 1.0f, 0.0f);
        cameraFrontDirection = glm::normalize(glm::rotate(glm::mat4(1.0f), glm::radians(yaw), worldUp) * glm::vec4(cameraFrontDirection, 0.0f));

        // 3. Update the Right and Up vectors
        // We must recalculate them based on the new front direction
        this->cameraRightDirection = glm::normalize(glm::cross(cameraFrontDirection, worldUp));
        cameraUpDirection = glm::normalize(glm::cross(cameraRightDirection, cameraFrontDirection));
    }
}