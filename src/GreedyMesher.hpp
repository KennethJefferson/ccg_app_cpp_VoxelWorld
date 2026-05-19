#pragma once
#include "World.hpp"

class GreedyMesher {
public:
    struct MaskCell {
        bool visible = false;
        BlockType type = BlockType::Air;
        int sign = 0;
    };

    static CpuMesh meshChunk(const World& world, const Chunk& chunk);

private:
    static void emitQuad(CpuMesh& mesh, int axis, int slice, int i, int j, int w, int h,
                         const MaskCell& cell, const glm::ivec3& origin);
};