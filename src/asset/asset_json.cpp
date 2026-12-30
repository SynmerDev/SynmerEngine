#include <asset/asset.hpp>
#include <json_validation.hpp>

namespace synmer::common
{
    Result<nlohmann::json> LoadJSON(const std::filesystem::path &path)
    {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return std::unexpected(PathToUTF8(path) + ": cannot open JSON file");
        auto json = nlohmann::json::parse(input, nullptr, false);
        if (input.bad())
            return std::unexpected(PathToUTF8(path) + ": cannot read JSON file");
        if (json.is_discarded())
            return std::unexpected(PathToUTF8(path) + ": invalid JSON");
        return json;
    }

    Result<void> SaveJSON(const std::filesystem::path &pth, const nlohmann::json &json)
    {
        const std::string data = json.dump(4);
        auto temporary = pth;
        temporary += ".tmp";
        std::ofstream ofs(temporary, std::ios::out | std::ios::binary | std::ios::noreplace);
        if (!ofs)
            return std::unexpected(PathToUTF8(temporary) + ": cannot create temporary JSON file");
        ofs << data;
        ofs.close();
        std::string error;
        if (ofs.fail())
            error = PathToUTF8(temporary) + ": failed to write JSON file";
        else
        {
            std::error_code replaceError;
            std::filesystem::rename(temporary, pth, replaceError);
            if (!replaceError)
                return {};
            error = PathToUTF8(pth) + ": replace JSON file: " + replaceError.message();
        }

        std::error_code cleanupError;
        std::filesystem::remove(temporary, cleanupError);
        if (cleanupError)
            error += "; remove temporary file: " + cleanupError.message();
        return std::unexpected(std::move(error));
    }

    Result<void> ValidateAssetJSON(const nlohmann::json &json)
    {
        using namespace json_validation;
        auto common = Object(json).Require({"type", "id", "name", "path"}).Unsigneds({"type"}, ASSET_CNT_FLAG - 1).Unsigneds({"id"}, UINT64_MAX - 1).Strings({"name"}).RelativePaths({"path"}).Result();
        if (!common)
            return common;
        if (json["id"] == 0)
            return std::unexpected("id must be nonzero");

        switch (json["type"].get<AssetType>())
        {
        case ASSET_SKELETON:
            if (json.contains("sockets"))
                if (auto valid = synmer::anim::SkeletonSocketData::ValidateList(json["sockets"]); !valid)
                    return valid;
            return json.contains("ik") ? synmer::anim::SkeletonIKDefinition::ValidateList(json["ik"]) : Result<void>{};
        case ASSET_TEXTURE:
        {
            auto settings = Object(json).Unsigneds({"minFilter", "magFilter", "addressMode"}, INT32_MAX).Unsigneds({"usage"}, UINT32_MAX).Booleans({"anisotropy"}).Result();
            if (!settings)
                return settings;
            const auto path = PathFromUTF8(json["path"].get<std::string>());
            if (!IsTexturePath(path))
                return std::unexpected("texture assets require .texture");
            return {};
        }
        case ASSET_VF_SHADER:
            return Object(json).Require({"fragPath"}).RelativePaths({"fragPath"}).Result();
        case ASSET_ANIMATION:
        {
            auto result = Object(json).Booleans({"hasRootMotion", "isAdditive"}).Result();
            if (!result || !json.contains("events"))
                return result;
            return synmer::anim::AnimationEventTrack::ValidateJSON(json["events"]);
        }
        case ASSET_FONT:
            return Object(json).Unsigneds({"pixelSize", "characterCount", "firstCodepoint"}, UINT32_MAX).Strings({"characters"}).Result();
        case ASSET_PHYSICS_SHAPE:
            if (!json.contains("shape"))
                return std::unexpected("missing shape");
            return synmer::physics::PhyscisShapeData::ValidateJSON(json["shape"]);
        case ASSET_NAV_AGENT:
            return synmer::navmesh::NavAgentConfig::ValidateJSON(json);
        case ASSET_NAV_MESH_TILES:
        {
            auto settings = Object(json).Require({"navMeshId", "agentConfig", "settings"}).Unsigneds({"navMeshId"}, UINT32_MAX).Unsigneds({"agentConfig"}).Result();
            if (!settings)
                return settings;
            if (json["agentConfig"].get<AssetHandle>() == 0)
                return std::unexpected("navmesh assets require an agent config");
            if (PathFromUTF8(json["path"].get<std::string>()).extension() != ".navmesh")
                return std::unexpected("navmesh assets require .navmesh");
            return synmer::navmesh::NavMeshBuildSettings::ValidateJSON(json["settings"]);
        }
        case ASSET_PIPELINE:
        {
            using namespace synmer::render;
            auto valid = Object(json).Require({"shader"}).Unsigneds({"shader"}).Booleans({"isCompute"}).Result();
            if (!valid)
                return valid;
            if (json.value("isCompute", false))
            {
                if (json.contains("pass"))
                    return std::unexpected("compute pipeline cannot specify a render pass");
                return {};
            }
            valid = Object(json).Require({"pass"}).Strings({"pass", "blendMode", "cullMode"})
                        .Booleans({"skinned", "depthTest", "depthWrite"}).Result();
            if (!valid)
                return valid;
            if (ParsePipelinePass(json["pass"].get_ref<const std::string &>()) == CUSTOM_RENDERER)
                return std::unexpected("unknown pipeline pass: " + json["pass"].get<std::string>());
            if (json.contains("blendMode"))
            {
                const auto &mode = json["blendMode"];
                if (mode != "alpha" && mode != "premultipliedAlpha" && mode != "additive")
                    return std::unexpected("blendMode must be alpha, premultipliedAlpha or additive");
            }
            if (json.contains("cullMode"))
            {
                const auto &mode = json["cullMode"];
                if (mode != "none" && mode != "front" && mode != "back")
                    return std::unexpected("cullMode must be none, front or back");
            }
            return {};
        }
        case ASSET_MATERIAL:
            break;
        default:
            return {};
        }

        auto material = Object(json).Require({"pipeline", "textures", "bindingInfos"}).Unsigneds({"pipeline"}).Result();
        if (!material)
            return material;

        const auto &textures = json["textures"];
        if (!textures.is_array())
            return std::unexpected("textures must be an array");
        for (size_t i = 0; i < textures.size(); ++i)
            if (!Unsigned(textures[i]))
                return std::unexpected("invalid textures[" + std::to_string(i) + "]");

        const auto &bindings = json["bindingInfos"];
        if (!bindings.is_array())
            return std::unexpected("bindingInfos must be an array");
        size_t textureCount = 0;
        for (size_t i = 0; i < bindings.size(); ++i)
        {
            const auto &binding = bindings[i];
            auto valid = Object(binding).Require({"binding", "offset", "cnt"}).Unsigneds({"binding", "offset", "cnt"}, UINT32_MAX).Result();
            if (!valid)
                return std::unexpected("bindingInfos[" + std::to_string(i) + "]: " + valid.error());
            const auto count = binding["cnt"].get<uint32_t>();
            if (count > textures.size() - textureCount)
                return std::unexpected("bindingInfos texture count exceeds textures size");
            textureCount += count;
        }

        const auto constants = json.find("pushConstantInfos");
        if (constants == json.end())
            return {};
        if (!constants->is_array())
            return std::unexpected("pushConstantInfos must be an array");
        for (size_t i = 0; i < constants->size(); ++i)
        {
            const auto &constant = (*constants)[i];
            const auto context = "pushConstantInfos[" + std::to_string(i) + "]: ";
            auto valid = Object(constant).Require({"component_cnt", "component_type", "data", "offset"}).Unsigneds({"component_cnt"}, UINT32_MAX / sizeof(uint32_t)).Unsigneds({"offset"}, UINT32_MAX).Strings({"component_type"}).Result();
            if (!valid)
                return std::unexpected(context + valid.error());
            const auto &data = constant["data"];
            if (!data.is_array() || data.size() != constant["component_cnt"].get<uint32_t>())
                return std::unexpected(context + "data size must match component_cnt");
            const auto type = constant["component_type"].get<std::string>();
            if (type != "float" && type != "int")
                return std::unexpected(context + "component_type must be float or int");
            for (const auto &value : data)
            {
                if (type == "float")
                {
                    if (!Number(value))
                        return std::unexpected(context + "data must contain finite float values");
                }
                else if (!value.is_number_integer() || value.get<double>() < INT32_MIN || value.get<double>() > INT32_MAX)
                    return std::unexpected(context + "data must contain int32 values");
            }
        }
        return {};
    }

    Result<void> ValidateAssetListJSON(const nlohmann::json &json)
    {
        if (!json.is_array())
            return std::unexpected("asset list must be an array");
        for (size_t i = 0; i < json.size(); ++i)
            if (auto valid = ValidateAssetJSON(json[i]); !valid)
                return std::unexpected("asset[" + std::to_string(i) + "]: " + valid.error());
        return {};
    }
}
