#include "Frustum.hpp"

static glm::vec4 row(const glm::mat4& m, int r) {
    return {m[0][r], m[1][r], m[2][r], m[3][r]};
}

Frustum Frustum::fromMatrix(const glm::mat4& m) {
    Frustum f;
    const glm::vec4 r0 = row(m, 0), r1 = row(m, 1), r2 = row(m, 2), r3 = row(m, 3);
    f.m_planes = {r3 + r0, r3 - r0, r3 + r1, r3 - r1, r3 + r2, r3 - r2};
    for (glm::vec4& p : f.m_planes) {
        const float len = glm::length(glm::vec3(p));
        if (len > 0.0f) p /= len;
    }
    return f;
}

bool Frustum::intersectsAabb(const glm::vec3& min, const glm::vec3& max) const {
    for (const glm::vec4& plane : m_planes) {
        glm::vec3 p = min;
        if (plane.x >= 0.0f) p.x = max.x;
        if (plane.y >= 0.0f) p.y = max.y;
        if (plane.z >= 0.0f) p.z = max.z;
        if (glm::dot(glm::vec3(plane), p) + plane.w < 0.0f) return false;
    }
    return true;
}