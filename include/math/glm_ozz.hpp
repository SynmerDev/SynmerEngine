#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <ozz/base/maths/simd_math.h>

namespace synmer::math
{
    inline glm::vec3 ToGlm(const ozz::math::Float3 &v)
    {
        return {v.x, v.y, v.z};
    }

    inline glm::quat ToGlm(const ozz::math::Quaternion &q)
    {
        return glm::quat::wxyz(q.w, q.x, q.y, q.z);
    }

    inline glm::mat4 ToGlm(const ozz::math::Float4x4 &m)
    {
        glm::mat4 result;
        for (int column = 0; column < 4; ++column)
            ozz::math::StorePtrU(m.cols[column], &result[column][0]);
        return result;
    }

    inline glm::vec3 ToGlmVec3(ozz::math::SimdFloat4 v)
    {
        glm::vec3 result;
        ozz::math::Store3PtrU(v, &result.x);
        return result;
    }

    inline ozz::math::SimdFloat4 ToOzzSimd(const glm::vec3 &v)
    {
        return ozz::math::simd_float4::Load(v.x, v.y, v.z, 0.0f);
    }
}
