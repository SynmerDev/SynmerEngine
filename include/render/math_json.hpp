#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

namespace glm
{
    template <length_t L, typename T, qualifier Q>
    void to_json(nlohmann::json &json, const vec<L, T, Q> &value)
    {
        json = nlohmann::json::array();
        for (length_t i = 0; i < L; ++i)
            json.push_back(value[i]);
    }

    template <length_t L, typename T, qualifier Q>
    void from_json(const nlohmann::json &json, vec<L, T, Q> &value)
    {
        for (length_t i = 0; i < L; ++i)
            json.at(i).get_to(value[i]);
    }

    template <typename T, qualifier Q>
    void to_json(nlohmann::json &json, const qua<T, Q> &value)
    {
        json = {value.x, value.y, value.z, value.w};
    }

    template <typename T, qualifier Q>
    void from_json(const nlohmann::json &json, qua<T, Q> &value)
    {
        json.at(0).get_to(value.x);
        json.at(1).get_to(value.y);
        json.at(2).get_to(value.z);
        json.at(3).get_to(value.w);
    }

    // Each nested array is one column.
    template <length_t C, length_t R, typename T, qualifier Q>
    void to_json(nlohmann::json &json, const mat<C, R, T, Q> &value)
    {
        json = nlohmann::json::array();
        for (length_t i = 0; i < C; ++i)
            json.push_back(value[i]);
    }

    template <length_t C, length_t R, typename T, qualifier Q>
    void from_json(const nlohmann::json &json, mat<C, R, T, Q> &value)
    {
        for (length_t i = 0; i < C; ++i)
            json.at(i).get_to(value[i]);
    }
}
