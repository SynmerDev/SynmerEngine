#pragma once

#include <assimp/vector3.h>
#include <glm/vec3.hpp>

namespace synmer::math
{
    template <typename T>
    glm::vec3 ToGlm(const aiVector3t<T> &v)
    {
        return glm::vec3(v.x, v.y, v.z);
    }
}
