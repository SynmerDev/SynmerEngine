#pragma once

#include <nlohmann/json.hpp>
#include <ozz/base/maths/simd_math.h>
#include <ozz/base/maths/transform.h>

namespace ozz::math
{
    inline void to_json(nlohmann::json &json, const Float2 &value)
    {
        json = {value.x, value.y};
    }

    inline void from_json(const nlohmann::json &json, Float2 &value)
    {
        value = Float2(json.at(0).get<float>(), json.at(1).get<float>());
    }

    inline void to_json(nlohmann::json &json, const Float3 &value)
    {
        json = {value.x, value.y, value.z};
    }

    inline void from_json(const nlohmann::json &json, Float3 &value)
    {
        value = Float3(json.at(0).get<float>(), json.at(1).get<float>(), json.at(2).get<float>());
    }

    inline void to_json(nlohmann::json &json, const Float4 &value)
    {
        json = {value.x, value.y, value.z, value.w};
    }

    inline void from_json(const nlohmann::json &json, Float4 &value)
    {
        value = Float4(json.at(0).get<float>(), json.at(1).get<float>(), json.at(2).get<float>(), json.at(3).get<float>());
    }

    inline void to_json(nlohmann::json &json, const Quaternion &value)
    {
        json = {value.x, value.y, value.z, value.w};
    }

    inline void from_json(const nlohmann::json &json, Quaternion &value)
    {
        value = Quaternion(json.at(0).get<float>(), json.at(1).get<float>(), json.at(2).get<float>(), json.at(3).get<float>());
    }

    inline void to_json(nlohmann::json &json, const Transform &value)
    {
        json = {{"pos", value.translation}, {"rot", value.rotation}, {"scl", value.scale}};
    }

    inline void from_json(const nlohmann::json &json, Transform &value)
    {
        json.at("pos").get_to(value.translation);
        json.at("rot").get_to(value.rotation);
        json.at("scl").get_to(value.scale);
    }

    inline void to_json(nlohmann::json &json, const Float4x4 &value)
    {
        json = nlohmann::json::array();
        for (const auto &column : value.cols)
        {
            Float4 v;
            StorePtrU(column, &v.x);
            json.push_back(v);
        }
    }

    inline void from_json(const nlohmann::json &json, Float4x4 &value)
    {
        for (int i = 0; i < 4; ++i)
            value.cols[i] = simd_float4::Load(json.at(i).get<Float4>());
    }
}
