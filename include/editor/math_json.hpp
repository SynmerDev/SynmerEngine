#pragma once

#include <imgui.h>
#include <nlohmann/json.hpp>

inline void to_json(nlohmann::json &json, const ImVec2 &value)
{
    json = {value.x, value.y};
}

inline void from_json(const nlohmann::json &json, ImVec2 &value)
{
    value = ImVec2(json.at(0).get<float>(), json.at(1).get<float>());
}

inline void to_json(nlohmann::json &json, const ImVec4 &value)
{
    json = {value.x, value.y, value.z, value.w};
}

inline void from_json(const nlohmann::json &json, ImVec4 &value)
{
    value = ImVec4(json.at(0).get<float>(), json.at(1).get<float>(), json.at(2).get<float>(), json.at(3).get<float>());
}
