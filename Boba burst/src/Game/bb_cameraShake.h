#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/glm.hpp>

#include "../Utilities/bb_perlinNoise.h"

class CameraShake
{
private:
    float time = 0.0f;
    float frequency = 15.0f;
    float frameTrauma = 0.0f;

    // Maximum rotation in radians.
    float maxYaw = 0.15f;
    float maxPitch = 0.20f;
    float maxRoll = 0.12f;

public:
    void Update(float deltaTime);
    glm::vec3 GetRotationOffset() const;
};
