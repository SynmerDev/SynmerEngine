#pragma once

#include <glm/vec2.hpp>
#include <imgui.h>

namespace synmer::math
{
    inline glm::vec2 ToGlm(const ImVec2 &v)
    {
        return {v.x, v.y};
    }

    inline ImVec2 ToImVec2(const glm::vec2 &v)
    {
        return {v.x, v.y};
    }
}
