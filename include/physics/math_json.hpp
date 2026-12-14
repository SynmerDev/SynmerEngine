#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Math/Quat.h>
#include <nlohmann/json.hpp>

namespace JPH
{
    inline void to_json(nlohmann::json &json, const Float3 &value)
    {
        json = {value.x, value.y, value.z};
    }

    inline void from_json(const nlohmann::json &json, Float3 &value)
    {
        value = Float3(json.at(0).get<float>(), json.at(1).get<float>(), json.at(2).get<float>());
    }

    inline void to_json(nlohmann::json &json, const Double3 &value)
    {
        json = {value.x, value.y, value.z};
    }

    inline void from_json(const nlohmann::json &json, Double3 &value)
    {
        value = Double3(json.at(0).get<double>(), json.at(1).get<double>(), json.at(2).get<double>());
    }

    inline void to_json(nlohmann::json &json, const Vec3 &value)
    {
        json = {value.GetX(), value.GetY(), value.GetZ()};
    }

    inline void from_json(const nlohmann::json &json, Vec3 &value)
    {
        value = Vec3(json.at(0).get<float>(), json.at(1).get<float>(), json.at(2).get<float>());
    }

    inline void to_json(nlohmann::json &json, const DVec3 &value)
    {
        json = {value.GetX(), value.GetY(), value.GetZ()};
    }

    inline void from_json(const nlohmann::json &json, DVec3 &value)
    {
        value = DVec3(json.at(0).get<double>(), json.at(1).get<double>(), json.at(2).get<double>());
    }

    inline void to_json(nlohmann::json &json, const Vec4 &value)
    {
        json = {value.GetX(), value.GetY(), value.GetZ(), value.GetW()};
    }

    inline void from_json(const nlohmann::json &json, Vec4 &value)
    {
        value = Vec4(json.at(0).get<float>(), json.at(1).get<float>(), json.at(2).get<float>(), json.at(3).get<float>());
    }

    inline void to_json(nlohmann::json &json, const Quat &value)
    {
        json = {value.GetX(), value.GetY(), value.GetZ(), value.GetW()};
    }

    inline void from_json(const nlohmann::json &json, Quat &value)
    {
        value = Quat(json.at(0).get<float>(), json.at(1).get<float>(), json.at(2).get<float>(), json.at(3).get<float>());
    }

    inline void to_json(nlohmann::json &json, const Mat44 &value)
    {
        json = {value.GetColumn4(0), value.GetColumn4(1), value.GetColumn4(2), value.GetColumn4(3)};
    }

    inline void from_json(const nlohmann::json &json, Mat44 &value)
    {
        value = Mat44(json.at(0).get<Vec4>(), json.at(1).get<Vec4>(), json.at(2).get<Vec4>(), json.at(3).get<Vec4>());
    }

    inline void to_json(nlohmann::json &json, const DMat44 &value)
    {
        const auto translation = value.GetTranslation();
        json = {value.GetColumn4(0), value.GetColumn4(1), value.GetColumn4(2), {translation.GetX(), translation.GetY(), translation.GetZ(), 1.0}};
    }

    inline void from_json(const nlohmann::json &json, DMat44 &value)
    {
        value = DMat44(json.at(0).get<Vec4>(), json.at(1).get<Vec4>(), json.at(2).get<Vec4>(), json.at(3).get<DVec3>());
    }
}
