#include "World.hpp"
#include <algorithm>
#include <cmath>

World::World() : m_noise(2026) {
    m_chunks.reserve(WorldChunksX * WorldChunksZ);
    for (int z = 0; z < WorldChunksZ; ++z) {
        for (int x = 0; x < WorldChunksX; ++x) {
            Chunk chunk;
            chunk.coord = {x, z};
            chunk.worldMin = {x * ChunkSize, 0.0f, z * ChunkSize};
            chunk.worldMax = {(x + 1) * ChunkSize, static_cast<float>(WorldSizeY), (z + 1) * ChunkSize};
            chunk.blocks.fill(BlockType::Air);
            m_chunks.push_back(chunk);
        }
    }
}

Chunk* World::chunkAt(int cx, int cz) {
    if (cx < 0 || cz < 0 || cx >= WorldChunksX || cz >= WorldChunksZ) return nullptr;
    return &m_chunks[cz * WorldChunksX + cx];
}

const Chunk* World::chunkAt(int cx, int cz) const {
    if (cx < 0 || cz < 0 || cx >= WorldChunksX || cz >= WorldChunksZ) return nullptr;
    return &m_chunks[cz * WorldChunksX + cx];
}

void World::generate() {
    for (Chunk& chunk : m_chunks) {
        const int ox = chunk.coord.x * ChunkSize;
        const int oz = chunk.coord.z * ChunkSize;
        for (int y = 0; y < ChunkSize; ++y) {
            for (int z = 0; z < ChunkSize; ++z) {
                for (int x = 0; x < ChunkSize; ++x) {
                    const int wx = ox + x;
                    const int wz = oz + z;
                    const float n = m_noise.fractalNoise2D(wx * 0.035f, wz * 0.035f, 4);
                    const int height = std::clamp(8 + static_cast<int>((n * 0.5f + 0.5f) * 18.0f), 1, 31);
                    BlockType type = BlockType::Air;
                    if (y == height) type = BlockType::Grass;
                    else if (y < height && y >= height - 3) type = BlockType::Dirt;
                    else if (y < height) type = BlockType::Stone;
                    chunk.blocks[voxelIndex(x, y, z)] = type;
                }
            }
        }
    }
}

BlockType World::getBlock(int wx, int wy, int wz) const {
    if (wy < 0) return BlockType::Stone;
    if (wy >= WorldSizeY || wx < 0 || wz < 0 || wx >= WorldSizeX || wz >= WorldSizeZ) return BlockType::Air;
    const int cx = wx / ChunkSize;
    const int cz = wz / ChunkSize;
    const Chunk* chunk = chunkAt(cx, cz);
    if (!chunk) return BlockType::Air;
    return chunk->blocks[voxelIndex(wx - cx * ChunkSize, wy, wz - cz * ChunkSize)];
}