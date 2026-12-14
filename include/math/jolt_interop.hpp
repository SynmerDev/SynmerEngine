#pragma once

#include <interop/math.hpp>
#include <Jolt/Jolt.h>
#include <Jolt/Math/Quat.h>

namespace vke_math
{
    inline JPH::Vec3 ToJoltVec3(const vke_interop::Vector3<float> &v)
    {
        return {v.x, v.y, v.z};
    }

    template <typename T>
    JPH::RVec3 ToJoltRVec3(const vke_interop::Vector3<T> &v)
    {
        return JPH::RVec3(v.x, v.y, v.z);
    }

    inline JPH::Quat ToJoltQuat(const vke_interop::Quaternion<float> &q)
    {
        return {q.x, q.y, q.z, q.w};
    }

    inline vke_interop::Vector3<float> ToInterop(JPH::Vec3Arg v)
    {
        return {v.GetX(), v.GetY(), v.GetZ()};
    }

    inline vke_interop::Vector3<double> ToInterop(JPH::DVec3Arg v)
    {
        return {v.GetX(), v.GetY(), v.GetZ()};
    }

    inline vke_interop::Quaternion<float> ToInterop(JPH::QuatArg q)
    {
        return {q.GetX(), q.GetY(), q.GetZ(), q.GetW()};
    }
}
