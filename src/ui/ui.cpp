#include <ui/text.hpp>
#include <ui/button.hpp>

namespace synmer::ui
{
    synmer::common::Result<void> UINodeData::ValidateJSON(const nlohmann::json &json)
    {
        using namespace synmer::common::json_validation;
        if (auto valid = Object(json).Require({"type"}).Strings({"type"}).Result(); !valid) return valid;
        if (json["type"] == "uiText") return UITextData::ValidateJSON(json);
        if (json["type"] == "uiImage") return UIImageData::ValidateJSON(json);
        if (json["type"] == "uiButton") return UIButtonData::ValidateJSON(json);
        if (json["type"] == "uiContainer") return UIContainerData::ValidateJSON(json);
        return std::unexpected("unknown UI node type");
    }

    std::unique_ptr<UINodeData> UINodeData::FromJSON(const nlohmann::json &json)
    {
        if (json["type"] == "uiText") return std::make_unique<UITextData>(json);
        if (json["type"] == "uiImage") return std::make_unique<UIImageData>(json);
        if (json["type"] == "uiButton") return std::make_unique<UIButtonData>(json);
        return std::make_unique<UIContainerData>(json);
    }
}
