#ifndef RDOBJECT_H
#define RDOBJECT_H

#include <component.hpp>
#include <json_validation.hpp>
#include <render/math_json.hpp>
#include <render/render.hpp>
#include <render/frustum.hpp>
#include <asset/asset_manager.hpp>
#include <asset/asset_ref.hpp>
#include <component/transform.hpp>

namespace synmer::component
{
    struct RenderableObjectData
    {
        synmer::common::AssetRef<synmer::render::Material> material;
        synmer::common::AssetRef<const synmer::render::Mesh> mesh;
        std::vector<glm::ivec4> textureIndices;
        bool castsShadow = true;

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            auto result = Object(json).Require({"material", "mesh"}).Unsigneds({"material", "mesh"}).Booleans({"castsShadow"}).Result();
            if (!result)
                return result;
            if (json.contains("textureIndices"))
            {
                if (!json["textureIndices"].is_array())
                    return std::unexpected("invalid textureIndices");
                for (const auto &row : json["textureIndices"])
                {
                    if (!row.is_array() || row.size() != 3)
                        return std::unexpected("invalid textureIndices row");
                    for (const auto &index : row)
                        if (!index.is_number_integer() || index.get<double>() < INT32_MIN || index.get<double>() > INT32_MAX)
                            return std::unexpected("invalid texture index");
                }
            }
            return {};
        }

        RenderableObjectData() = default;

        // Built-in resources for default creation; ordinary construction keeps asset references empty.
        static RenderableObjectData Default()
        {
            RenderableObjectData data;
            data.material.SetHandle(synmer::common::BUILTIN_MATERIAL_DEFAULT_ID);
            data.mesh.SetHandle(synmer::common::BUILTIN_MESH_SPHERE_ID);
            return data;
        }

        RenderableObjectData(const nlohmann::json &json)
            : material(json["material"].get<synmer::common::AssetHandle>()),
              mesh(json["mesh"].get<synmer::common::AssetHandle>()),
              castsShadow(json.value("castsShadow", true))
        {
            if (json.contains("textureIndices"))
                for (const auto &index : json["textureIndices"])
                    textureIndices.emplace_back(index.get<glm::ivec3>(), 0);
        }
        void ConstructAssetLoadBatch(synmer::common::LoadBatch &batch) const
        {
            if (!material.Get())
                batch[synmer::common::ASSET_MATERIAL].insert(material.Handle());
            if (!mesh.Get())
                batch[synmer::common::ASSET_MESH].insert(mesh.Handle());
        }

        synmer::common::Result<void> ValidateAssets() const
        {
            using synmer::common::AssetManager;
            if (!material.Get())
                if (auto result = AssetManager::ValidateMaterial(material.Handle()); !result)
                    return std::unexpected("material: " + result.error());
            if (!mesh.Get())
                if (auto result = AssetManager::ValidateMesh(mesh.Handle()); !result)
                    return std::unexpected("mesh: " + result.error());
            return {};
        }

        // Requires successful ValidateAssets() before loading.
        synmer::common::Result<void> LoadAssets()
        {
            using synmer::common::AssetManager;
            if (!material.Get())
            {
                auto loaded = AssetManager::LoadMaterial(material.Handle());
                if (!loaded)
                    return std::unexpected("material: " + loaded.error());
                material.Resolve(std::move(*loaded));
            }
            if (!mesh.Get())
            {
                auto loaded = AssetManager::LoadMesh(mesh.Handle());
                if (!loaded)
                    return std::unexpected("mesh: " + loaded.error());
                mesh.Resolve(std::move(*loaded));
            }
            return {};
        }

        synmer::common::Result<void> ResolveAssets(const synmer::common::BatchResult &loaded)
        {
            if (!material.Get())
                material.Resolve(*loaded.materials.at(material.Handle()));
            if (!mesh.Get())
                mesh.Resolve(*loaded.meshes.at(mesh.Handle()));
            return {};
        }

        nlohmann::json ToJSON() const
        {
            nlohmann::json indices = nlohmann::json::array();
            for (const glm::ivec4 &index : textureIndices)
                indices.push_back(glm::ivec3(index));
            return {{"type", synmer::common::component_info::RenderableObject.jsonName}, {"material", material.Handle()}, {"mesh", mesh.Handle()}, {"textureIndices", indices}, {"castsShadow", castsShadow}};
        }
    };

    class RenderableObject
    {
    public:
        std::shared_ptr<synmer::render::Material> material;
        std::vector<glm::ivec4> textureIndices;
        std::shared_ptr<const synmer::render::Mesh> mesh;
        glm::mat4 modelMatrix;
        uint32_t selectedLod = 0;
        bool castsShadow;

        RenderableObject(RenderableObject &&) noexcept = default;
        RenderableObject &operator=(RenderableObject &&) noexcept = default;

        static synmer::common::Result<RenderableObject> Create(const synmer::common::Transform &transform, const RenderableObjectData &data)
        {
            RenderableObject object(transform, data);
            if (auto result = object.SetMesh(data.mesh.Get()); !result)
                return std::unexpected(result.error());
            if (auto result = object.SetMaterial(data.material.Get()); !result)
                return std::unexpected(result.error());
            return object;
        }

        void OnTransformed(const synmer::common::Transform &transform) { modelMatrix = transform.model; }

        bool IsVisible(const synmer::render::Frustum &frustum) const
        {
            return !mesh->joints.empty() || frustum.Intersects(mesh->bounds, modelMatrix);
        }

        void FillData(RenderableObjectData &data) const
        {
            data.material.SetAsset(material);
            data.mesh.SetAsset(mesh);
            data.textureIndices = textureIndices;
            data.castsShadow = castsShadow;
        }

        synmer::common::Result<void> SetMaterial(const std::shared_ptr<synmer::render::Material> &mat)
        {
            if (!mat)
                return std::unexpected("RenderableObject requires a material");
            if (mat->pipeline->pass == synmer::render::TRANSPARENT_PASS)
            {
                if (!synmer::render::Renderer::GetTransparentPass())
                    return std::unexpected("blend material " + std::to_string(mat->handle) + " requires the transparent pass");
            }
            else if (mat->pipeline->pass == synmer::render::GBUFFER_PASS && !mat->pipeline->skinned)
                synmer::render::Renderer::GetGBufferPass();
            else
                return std::unexpected("RenderableObject requires a rigid GBuffer or transparent pipeline");
            material = mat;
            return {};
        }

        void SetCastShadow(bool castShadow) { castsShadow = castShadow; }

        synmer::common::Result<void> SetMesh(const std::shared_ptr<const synmer::render::Mesh> &value)
        {
            if (!value)
                return std::unexpected("RenderableObject requires a mesh");
            if (!textureIndices.empty() && textureIndices.size() < value->infos.size())
                return std::unexpected("missing texture indices for mesh primitives");
            if (mesh != value)
            {
                if (mesh)
                    synmer::render::Renderer::WaitIdle();
                mesh = value;
                selectedLod = 0;
            }
            return {};
        }

    private:
        RenderableObject(const synmer::common::Transform &transform, const RenderableObjectData &data)
            : textureIndices(data.textureIndices), modelMatrix(transform.model), castsShadow(data.castsShadow) {}
    };
}

#endif
