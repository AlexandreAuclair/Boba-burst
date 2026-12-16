#include "bb_camera.h"
#include <algorithm>
#include "../Logger/Logger.h"

Camera::Camera(const CameraConfig& config)
    : m_config(config) {}

void Camera::ToggleMode() {
    m_mode = (m_mode == CameraMode::FirstPerson)
        ? CameraMode::ThirdPerson
        : CameraMode::FirstPerson;
}

void Camera::SetMode(CameraMode mode) {
    m_mode = mode;
}

glm::vec3 Camera::ComputeDesiredPosition(const glm::vec3& targetPos, float yawDegrees, float pitchDegrees) const {
    float yawRad   = glm::radians(yawDegrees);
    float pitchRad = glm::radians(pitchDegrees);

    // Direction avant (convention main droite, -Z vers l'avant quand yaw = 0)
    glm::vec3 forward;
    forward.x = std::cos(pitchRad) * std::sin(yawRad);
    forward.y = std::sin(pitchRad);
    forward.z = -std::cos(pitchRad) * std::cos(yawRad);
    forward = glm::normalize(forward);

    if (m_mode == CameraMode::FirstPerson) {
        return targetPos + m_config.firstPersonOffset;
    }

    // 3e personne : recule derrière la direction horizontale + élévation
    glm::vec3 horizontalForward = glm::normalize(glm::vec3(std::sin(yawRad), 0.0f, -std::cos(yawRad)));
    glm::vec3 right = glm::normalize(glm::cross(horizontalForward, m_up));

    return targetPos
         - horizontalForward * std::abs(m_config.thirdPersonOffset.z)
         + m_up * m_config.thirdPersonOffset.y
         + right * m_config.thirdPersonOffset.x;
}

glm::vec3 Camera::ComputeDesiredTarget(const glm::vec3& targetPos, float yawDegrees, float pitchDegrees) const {
    float yawRad   = glm::radians(yawDegrees);
    float pitchRad = glm::radians(pitchDegrees);

    if (m_mode == CameraMode::FirstPerson) {
        glm::vec3 eyePos = targetPos + m_config.firstPersonOffset;
        glm::vec3 forward;
        forward.x = std::cos(pitchRad) * std::sin(yawRad);
        forward.y = std::sin(pitchRad);
        forward.z = -std::cos(pitchRad) * std::cos(yawRad);
        return eyePos + glm::normalize(forward);
    }

    return targetPos + m_config.thirdPersonLookOffset;
}

void Camera::ProcessMouseMovement(float dx, float dy) {
    constexpr float sensitivity = 0.1f;

    m_yaw -= dx * sensitivity;
    m_pitch += dy * sensitivity;

    m_pitch = glm::clamp(m_pitch, -89.0f, 89.0f);
}

void Camera::Update(const glm::vec3& targetPos, float dt) {    
    glm::vec3 desiredPos    = ComputeDesiredPosition(targetPos, m_yaw, m_pitch);
    glm::vec3 desiredTarget = ComputeDesiredTarget(targetPos, m_yaw, m_pitch);

    if (!m_initialized || m_config.smoothSpeed <= 0.0f) {
        m_position = desiredPos;
        m_target = desiredTarget;
        m_initialized = true;
    }else {
        float alpha = 1.0f - std::exp(-m_config.smoothSpeed * std::max(dt, 0.0f));
        m_position = glm::mix(m_position, desiredPos, alpha);
        m_target   = glm::mix(m_target, desiredTarget, alpha);
    }
    

    //SCREEN SHAKE

    shake.Update(dt);
    glm::vec3 offset = shake.GetRotationOffset();
    glm::vec3 forward = glm::normalize(m_target - m_position);

    glm::mat4 shakeRotation(1.0f);
    shakeRotation = glm::rotate(
        shakeRotation,
        offset.y,
        glm::vec3(0.0f, 1.0f, 0.0f)
    );
    shakeRotation = glm::rotate(
        shakeRotation,
        offset.x,
        glm::vec3(1.0f, 0.0f, 0.0f)
    );
    shakeRotation = glm::rotate(
        shakeRotation,
        offset.z,
        glm::vec3(0.0f, 0.0f, 1.0f)
    );
    glm::vec3 shakenForward = glm::vec3(
        shakeRotation * glm::vec4(forward, 0.0f)
    );

    m_target = m_position + shakenForward *
        glm::length(m_target - m_position);

        m_lastTargetPos = targetPos;
}

void Camera::CheckForCollisionWithLevel(std::vector<CameraObstacle> obstacles){
    glm::vec3 toCam = m_position - m_lastTargetPos;
    float currentDist = glm::length(toCam);
    float minDistToPlayer = 1.5f;
    float margin = 0.75f;

    if (currentDist > 0.0001f)
    {
        glm::vec3 camDir = toCam / currentDist;
        float allowedDist = currentDist;

        for (const auto &obs : obstacles)
        {
            float proj = glm::dot(obs.center - m_lastTargetPos, camDir);
            if (proj > 0.0f && proj < allowedDist)
            {
                glm::vec3 closestOnRay = m_lastTargetPos + camDir * proj;
                float distToRay = glm::length(obs.center - closestOnRay);

                if (distToRay < obs.radius + margin)
                {
                    allowedDist = std::min(allowedDist, std::max(minDistToPlayer, proj - obs.radius - margin));
                }
            }
        }

        if (allowedDist < currentDist)
        {
            m_position = m_lastTargetPos + camDir * std::max(minDistToPlayer, allowedDist);
        }
    }
}

void Camera::AdjustAngleForTrack(const std::vector<CameraObstacle>& tracks, float dt)
{
    bool inPaille = false;
    for (const auto& tr : tracks)
    {
        float distPlayer = glm::length(m_lastTargetPos - tr.center);
        float distCam    = glm::length(m_position - tr.center);
        if (distPlayer <= tr.radius || distCam <= tr.radius)
        {
            inPaille = true;
            break;
        }
    }

    if (inPaille)
    {
        float t = 1.0f - std::exp(-8.0f * std::max(dt, 0.0f));

        glm::vec3 basePos    = ComputeDesiredPosition(m_lastTargetPos, m_yaw, m_pitch);
        glm::vec3 baseTarget = ComputeDesiredTarget(m_lastTargetPos, m_yaw, m_pitch);

        // Place la caméra au-dessus de la boule (ajustez extraHeight selon la taille de la paille)
        float extraHeight = -10.5f;
        glm::vec3 desiredAbovePos = basePos + m_up * extraHeight;
        desiredAbovePos.y = std::max(desiredAbovePos.y, m_lastTargetPos.y + 10.5f);

        m_position = glm::mix(m_position, desiredAbovePos, t);
        m_target   = glm::mix(m_target, baseTarget, t);
    }
}
glm::mat4 Camera::GetViewMatrix() const {
    return glm::lookAt(m_position, m_target, m_up);
}

glm::mat4 Camera::GetProjectionMatrix(float aspectRatio) const {
    return glm::perspective(
        glm::radians(m_config.fovDegrees),
        aspectRatio,
        m_config.nearPlane,
        m_config.farPlane
    );
}