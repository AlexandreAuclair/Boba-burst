#pragma once

#include <cmath>
#include <cstdint>

class PerlinNoise
{
private:
    static uint32_t Hash(int x, uint32_t seed)
    {
        uint32_t h = static_cast<uint32_t>(x) + seed;

        h ^= h >> 16;
        h *= 0x7feb352d;
        h ^= h >> 15;
        h *= 0x846ca68b;
        h ^= h >> 16;

        return h;
    }

    static float Gradient(int x, uint32_t seed)
    {
        return (Hash(x, seed) & 1) ? 1.0f : -1.0f;
    }

    static float Fade(float t)
    {
        return t * t * t *
               (t * (t * 6.0f - 15.0f) + 10.0f);
    }

    static float Lerp(float a, float b, float t)
    {
        return a + (b - a) * t;
    }

public:
    static float Noise(float x, uint32_t seed)
    {
        int x0 = static_cast<int>(std::floor(x));
        int x1 = x0 + 1;

        float t = x - static_cast<float>(x0);

        float g0 = Gradient(x0, seed);
        float g1 = Gradient(x1, seed);

        float n0 = g0 * t;
        float n1 = g1 * (t - 1.0f);

        return Lerp(n0, n1, Fade(t));
    }
};
