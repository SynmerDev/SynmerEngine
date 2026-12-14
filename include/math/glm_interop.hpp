#pragma once

#include <interop/math.hpp>
#include <glm/gtc/quaternion.hpp>

namespace synmer::math
{
    inline glm::vec2 ToGlm(const synmer::interop::Vector2<float> &v)
    {
        return {v.x, v.y};
    }

    inline glm::vec3 ToGlm(const synmer::interop::Vector3<float> &v)
    {
        return {v.x, v.y, v.z};
    }

    inline glm::vec4 ToGlm(const synmer::interop::Vector4<float> &v)
    {
        return {v.x, v.y, v.z, v.w};
    }

    // Quaternion conversions preserve all four components. Callers own normalization.
    inline glm::quat ToGlm(const synmer::interop::Quaternion<float> &q)
    {
        return glm::quat::wxyz(q.w, q.x, q.y, q.z);
    }

    inline synmer::interop::Vector2<float> ToInterop(const glm::vec2 &v)
    {
        return {v.x, v.y};
    }

    inline synmer::interop::Vector3<float> ToInterop(const glm::vec3 &v)
    {
        return {v.x, v.y, v.z};
    }

    inline synmer::interop::Vector4<float> ToInterop(const glm::vec4 &v)
    {
        return {v.x, v.y, v.z, v.w};
    }

    inline synmer::interop::Quaternion<float> ToInterop(const glm::quat &q)
    {
        return {q.x, q.y, q.z, q.w};
    }
}
