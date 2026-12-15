#include "bb_cameraShake.h"
#include "bb_gameManager.h"

void CameraShake::Update(float deltaTime)
{
    time += deltaTime;
    frameTrauma = GameManager::get().players[0]->trauma;
}

glm::vec3 CameraShake::GetRotationOffset() const
{
    // Nonlinear trauma response.
    float shake = frameTrauma * frameTrauma;

    float sampleTime = time * frequency;

    glm::vec3 offset;

    offset.y = PerlinNoise::Noise(
        sampleTime, 100) *
        maxYaw * shake;

    offset.x = PerlinNoise::Noise(
        sampleTime, 200) *
        maxPitch * shake;

    offset.z = PerlinNoise::Noise(
        sampleTime, 300) *
        maxRoll * shake;

    return offset;
}