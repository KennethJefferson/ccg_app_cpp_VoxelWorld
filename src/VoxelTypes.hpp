#pragma once
#include <array>
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

constexpr int ChunkSize = 32;
constexpr int WorldChunksX = 8;
constexpr int WorldChunksZ = 8;
constexpr int WorldHeightChunks = 1;
constexpr int WorldSizeX = WorldChunksX * ChunkSize;
constexpr int WorldSizeY = WorldHeightChunks * ChunkSize;
constexpr int WorldSizeZ = WorldChunksZ * ChunkSize;

enum class BlockType : uint8_t { Air = 0, Stone, Dirt, Grass };

inline bool isSolid(BlockType t) { return t != BlockType::Air; }

inline int voxelIndex(int x, int y, int z) {
    return x + ChunkSize * (z + ChunkSize * y);
}

inline glm::vec3 blockColor(BlockType t) {
    switch (t) {
    case BlockType::Stone: return {0.45f, 0.45f, 0.45f};
    case BlockType::Dirt: return {0.42f, 0.25f, 0.12f};
    case BlockType::Grass: return {0.20f, 0.65f, 0.22f};
    default: return {1.0f, 0.0f, 1.0f};
    }
}

struct ChunkCoord {
    int x = 0;
    int z = 0;
};

struct Chunk {
    ChunkCoord coord{};
    std::array<BlockType, ChunkSize * ChunkSize * ChunkSize> blocks{};
    glm::vec3 worldMin{};
    glm::vec3 worldMax{};
};

struct VoxelVertex {
    glm::vec3 position{};
    glm::vec3 normal{};
    glm::vec3 color{};
};

struct CpuMesh {
    std::vector<VoxelVertex> vertices;
    std::vector<uint32_t> indices;
};

struct ChunkDraw {
    uint32_t firstIndex = 0;
    uint32_t indexCount = 0;
    int32_t vertexOffset = 0;
    glm::vec3 aabbMin{};
    glm::vec3 aabbMax{};
};