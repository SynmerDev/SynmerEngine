#pragma once

#include <interop/math.hpp>
#include <Jolt/Jolt.h>
#include <Jolt/Math/Quat.h>

namespace synmer::math
{
    inline JPH::Vec3 ToJoltVec3(const synmer::interop::Vector3<float> &v)
    {
        return {v.x, v.y, v.z};
    }

    template <typename T>
    JPH::RVec3 ToJoltRVec3(const synmer::interop::Vector3<T> &v)
    {
        return JPH::RVec3(v.x, v.y, v.z);
    }

    inline JPH::Quat ToJoltQuat(const synmer::interop::Quaternion<float> &q)
    {
        return {q.x, q.y, q.z, q.w};
    }

    inline synmer::interop::Vector3<float> ToInterop(JPH::Vec3Arg v)
    {
        return {v.GetX(), v.GetY(), v.GetZ()};
    }

    inline synmer::interop::Vector3<double> ToInterop(JPH::DVec3Arg v)
    {
        return {v.GetX(), v.GetY(), v.GetZ()};
    }

    inline synmer::interop::Quaternion<float> ToInterop(JPH::QuatArg q)
    {
        return {q.GetX(), q.GetY(), q.GetZ(), q.GetW()};
    }
}
