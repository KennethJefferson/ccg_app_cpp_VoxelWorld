#pragma once
#include <array>
#include <glm/glm.hpp>

class Frustum {
public:
    static Frustum fromMatrix(const glm::mat4& m);
    bool intersectsAabb(const glm::vec3& min, const glm::vec3& max) const;

private:
    std::array<glm::vec4, 6> m_planes{};
};