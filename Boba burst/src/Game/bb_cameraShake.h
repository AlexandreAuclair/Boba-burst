#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "..\Utilities\bb_perlinNoise.h"
#include <glm/glm.hpp>

class CameraShake
{
private:
    float time = 0.0f;
    float frequency = 15.0f;
    float frameTrauma = 0.0f;

    // Maximum rotation in radians.
    float maxYaw = 0.05f;
    float maxPitch = 0.05f;
    float maxRoll = 0.03f;

public:
    void Update(float deltaTime);
    glm::vec3 GetRotationOffset() const;
};
