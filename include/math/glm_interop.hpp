#pragma once

#include <interop/math.hpp>
#include <glm/gtc/quaternion.hpp>

namespace vke_math
{
    inline glm::vec2 ToGlm(const vke_interop::Vector2<float> &v)
    {
        return {v.x, v.y};
    }

    inline glm::vec3 ToGlm(const vke_interop::Vector3<float> &v)
    {
        return {v.x, v.y, v.z};
    }

    inline glm::vec4 ToGlm(const vke_interop::Vector4<float> &v)
    {
        return {v.x, v.y, v.z, v.w};
    }

    // Quaternion conversions preserve all four components. Callers own normalization.
    inline glm::quat ToGlm(const vke_interop::Quaternion<float> &q)
    {
        return glm::quat::wxyz(q.w, q.x, q.y, q.z);
    }

    inline vke_interop::Vector2<float> ToInterop(const glm::vec2 &v)
    {
        return {v.x, v.y};
    }

    inline vke_interop::Vector3<float> ToInterop(const glm::vec3 &v)
    {
        return {v.x, v.y, v.z};
    }

    inline vke_interop::Vector4<float> ToInterop(const glm::vec4 &v)
    {
        return {v.x, v.y, v.z, v.w};
    }

    inline vke_interop::Quaternion<float> ToInterop(const glm::quat &q)
    {
        return {q.x, q.y, q.z, q.w};
    }
}
