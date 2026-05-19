#pragma once
#include "PerlinNoise.hpp"
#include "VoxelTypes.hpp"
#include <vector>

class World {
public:
    World();

    void generate();
    BlockType getBlock(int wx, int wy, int wz) const;
    const std::vector<Chunk>& chunks() const { return m_chunks; }

private:
    std::vector<Chunk> m_chunks;
    PerlinNoise m_noise;

    Chunk* chunkAt(int cx, int cz);
    const Chunk* chunkAt(int cx, int cz) const;
};