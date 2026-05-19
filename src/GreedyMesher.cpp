#include "GreedyMesher.hpp"
#include <array>

static bool sameCell(const GreedyMesher::MaskCell& a, const GreedyMesher::MaskCell& b) {
    return a.visible && b.visible && a.type == b.type && a.sign == b.sign;
}

CpuMesh GreedyMesher::meshChunk(const World& world, const Chunk& chunk) {
    CpuMesh mesh;
    const glm::ivec3 origin{chunk.coord.x * ChunkSize, 0, chunk.coord.z * ChunkSize};
    std::array<MaskCell, ChunkSize * ChunkSize> mask{};

    for (int d = 0; d < 3; ++d) {
        const int u = (d + 1) % 3;
        const int v = (d + 2) % 3;

        for (int slice = -1; slice < ChunkSize; ++slice) {
            for (auto& c : mask) c = {};
            for (int j = 0; j < ChunkSize; ++j) {
                for (int i = 0; i < ChunkSize; ++i) {
                    glm::ivec3 aLocal(0), bLocal(0);
                    aLocal[d] = slice;
                    bLocal[d] = slice + 1;
                    aLocal[u] = bLocal[u] = i;
                    aLocal[v] = bLocal[v] = j;

                    const BlockType a = world.getBlock(origin.x + aLocal.x, origin.y + aLocal.y, origin.z + aLocal.z);
                    const BlockType b = world.getBlock(origin.x + bLocal.x, origin.y + bLocal.y, origin.z + bLocal.z);
                    if (isSolid(a) == isSolid(b)) continue;

                    MaskCell cell;
                    cell.visible = true;
                    cell.type = isSolid(a) ? a : b;
                    cell.sign = isSolid(a) ? 1 : -1;
                    mask[i + ChunkSize * j] = cell;
                }
            }

            for (int j = 0; j < ChunkSize; ++j) {
                for (int i = 0; i < ChunkSize;) {
                    const MaskCell cell = mask[i + ChunkSize * j];
                    if (!cell.visible) {
                        ++i;
                        continue;
                    }

                    int w = 1;
                    while (i + w < ChunkSize && sameCell(cell, mask[i + w + ChunkSize * j])) ++w;

                    int h = 1;
                    bool done = false;
                    while (j + h < ChunkSize && !done) {
                        for (int k = 0; k < w; ++k) {
                            if (!sameCell(cell, mask[i + k + ChunkSize * (j + h)])) {
                                done = true;
                                break;
                            }
                        }
                        if (!done) ++h;
                    }

                    emitQuad(mesh, d, slice, i, j, w, h, cell, origin);
                    for (int y = 0; y < h; ++y) {
                        for (int x = 0; x < w; ++x) {
                            mask[i + x + ChunkSize * (j + y)].visible = false;
                        }
                    }
                    i += w;
                }
            }
        }
    }
    return mesh;
}

void GreedyMesher::emitQuad(CpuMesh& mesh, int axis, int slice, int i, int j, int w, int h,
                            const MaskCell& cell, const glm::ivec3& origin) {
    const int u = (axis + 1) % 3;
    const int v = (axis + 2) % 3;
    glm::vec3 p(0.0f), du(0.0f), dv(0.0f), n(0.0f);

    p[axis] = static_cast<float>(slice + 1);
    p[u] = static_cast<float>(i);
    p[v] = static_cast<float>(j);
    du[u] = static_cast<float>(w);
    dv[v] = static_cast<float>(h);
    n[axis] = static_cast<float>(cell.sign);

    p += glm::vec3(origin);
    const float shade = n.y > 0.0f ? 1.0f : (n.y < 0.0f ? 0.65f : 0.82f);
    const glm::vec3 color = blockColor(cell.type) * shade;

    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({p, n, color});
    mesh.vertices.push_back({p + du, n, color});
    mesh.vertices.push_back({p + dv, n, color});
    mesh.vertices.push_back({p + du + dv, n, color});

    if (cell.sign > 0) {
        mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2, base + 2, base + 1, base + 3});
    } else {
        mesh.indices.insert(mesh.indices.end(), {base, base + 2, base + 1, base + 2, base + 3, base + 1});
    }
}