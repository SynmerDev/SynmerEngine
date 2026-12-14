#ifndef RECT_TRANSFORM_H
#define RECT_TRANSFORM_H

#include <glm/vec2.hpp>
#include <render/math_json.hpp>
#include <json_validation.hpp>

namespace synmer::ui
{
    struct RectTransform
    {
        glm::vec2 anchorMin{0.0f};
        glm::vec2 anchorMax{0.0f};
        glm::vec2 offsetMin{0.0f};
        glm::vec2 offsetMax{0.0f};
        glm::vec2 pivot{0.5f};
        glm::vec2 scale{1.0f};
        float rotation = 0.0f;

        synmer::common::Result<void> Validate() const
        {
            if (!std::isfinite(rotation))
                return std::unexpected("UI rotation must be finite");
            for (int axis = 0; axis < 2; ++axis)
            {
                if (!std::isfinite(anchorMin[axis]) || !std::isfinite(anchorMax[axis]) || !std::isfinite(pivot[axis]) ||
                    !std::isfinite(offsetMin[axis]) || !std::isfinite(offsetMax[axis]) || !std::isfinite(scale[axis]))
                    return std::unexpected("UI rect transform must be finite");
                if (anchorMin[axis] < 0 || anchorMax[axis] > 1 || anchorMin[axis] > anchorMax[axis])
                    return std::unexpected("anchors must satisfy 0 <= min <= max <= 1");
                if (pivot[axis] < 0 || pivot[axis] > 1)
                    return std::unexpected("pivot must be within [0, 1]");
            }
            return {};
        }

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            return synmer::common::json_validation::Object(json)
                .Vectors({"anchorMin", "anchorMax", "offsetMin", "offsetMax", "pivot", "scale"}, 2)
                .Numbers({"rotation"})
                .Result();
        }

        RectTransform() = default;
        explicit RectTransform(const nlohmann::json &json)
        {
            anchorMin = json.value("anchorMin", anchorMin);
            anchorMax = json.value("anchorMax", anchorMax);
            offsetMin = json.value("offsetMin", offsetMin);
            offsetMax = json.value("offsetMax", offsetMax);
            pivot = json.value("pivot", pivot);
            scale = json.value("scale", scale);
            rotation = json.value("rotation", 0.0f);
        }

        nlohmann::json ToJSON() const
        {
            return {{"anchorMin", anchorMin}, {"anchorMax", anchorMax}, {"offsetMin", offsetMin}, {"offsetMax", offsetMax}, {"pivot", pivot}, {"scale", scale}, {"rotation", rotation}};
        }
    };
}

#endif
