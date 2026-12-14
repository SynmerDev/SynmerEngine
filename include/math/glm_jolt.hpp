#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Math/Quat.h>
#include <glm/gtc/quaternion.hpp>

namespace synmer::math
{
    inline glm::vec3 ToGlm(const JPH::Float3 &v)
    {
        return {v.x, v.y, v.z};
    }

    inline glm::vec3 ToGlm(JPH::Vec3Arg v)
    {
        return {v.GetX(), v.GetY(), v.GetZ()};
    }

    inline glm::vec3 ToGlm(JPH::DVec3Arg v)
    {
        return ToGlm(JPH::Vec3(v));
    }

    inline glm::quat ToGlm(JPH::QuatArg q)
    {
        return glm::quat::wxyz(q.GetW(), q.GetX(), q.GetY(), q.GetZ());
    }

    inline glm::vec4 ToGlmVec4(JPH::QuatArg q)
    {
        return {q.GetX(), q.GetY(), q.GetZ(), q.GetW()};
    }

    inline JPH::Vec3 ToJoltVec3(const glm::vec3 &v)
    {
        return {v.x, v.y, v.z};
    }

    inline JPH::RVec3 ToJoltRVec3(const glm::vec3 &v)
    {
        return {v.x, v.y, v.z};
    }

    inline JPH::Quat ToJoltQuat(const glm::quat &q)
    {
        return {q.x, q.y, q.z, q.w};
    }

    inline JPH::Quat ToJoltQuat(const glm::vec4 &xyzw)
    {
        return {xyzw.x, xyzw.y, xyzw.z, xyzw.w};
    }
}
