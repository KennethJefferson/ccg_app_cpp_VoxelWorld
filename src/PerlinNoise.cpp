#include "PerlinNoise.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>

PerlinNoise::PerlinNoise(uint32_t seed) {
    std::array<int, 256> p{};
    std::iota(p.begin(), p.end(), 0);
    std::mt19937 rng(seed);
    std::shuffle(p.begin(), p.end(), rng);
    for (int i = 0; i < 512; ++i) m_perm[i] = p[i & 255];
}

float PerlinNoise::fade(float t) {
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float PerlinNoise::lerp(float a, float b, float t) {
    return a + t * (b - a);
}

float PerlinNoise::grad(int hash, float x, float y) {
    switch (hash & 7) {
    case 0: return x + y;
    case 1: return -x + y;
    case 2: return x - y;
    case 3: return -x - y;
    case 4: return x;
    case 5: return -x;
    case 6: return y;
    default: return -y;
    }
}

float PerlinNoise::noise2D(float x, float y) const {
    const int xi = static_cast<int>(std::floor(x)) & 255;
    const int yi = static_cast<int>(std::floor(y)) & 255;
    const float xf = x - std::floor(x);
    const float yf = y - std::floor(y);
    const float u = fade(xf);
    const float v = fade(yf);

    const int aa = m_perm[m_perm[xi] + yi];
    const int ab = m_perm[m_perm[xi] + yi + 1];
    const int ba = m_perm[m_perm[xi + 1] + yi];
    const int bb = m_perm[m_perm[xi + 1] + yi + 1];

    const float x1 = lerp(grad(aa, xf, yf), grad(ba, xf - 1.0f, yf), u);
    const float x2 = lerp(grad(ab, xf, yf - 1.0f), grad(bb, xf - 1.0f, yf - 1.0f), u);
    return std::clamp(lerp(x1, x2, v), -1.0f, 1.0f);
}

float PerlinNoise::fractalNoise2D(float x, float y, int octaves) const {
    float amplitude = 1.0f, frequency = 1.0f, sum = 0.0f, norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += noise2D(x * frequency, y * frequency) * amplitude;
        norm += amplitude;
        amplitude *= 0.5f;
        frequency *= 2.0f;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}