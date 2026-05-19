#pragma once
#include <array>
#include <cstdint>

class PerlinNoise {
public:
    explicit PerlinNoise(uint32_t seed = 1337);
    float noise2D(float x, float y) const;
    float fractalNoise2D(float x, float y, int octaves) const;

private:
    std::array<int, 512> m_perm{};
    static float fade(float t);
    static float lerp(float a, float b, float t);
    static float grad(int hash, float x, float y);
};