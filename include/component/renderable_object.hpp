#ifndef RDOBJECT_H
#define RDOBJECT_H

#include <component.hpp>
#include <json_validation.hpp>
#include <render/math_json.hpp>
#include <utility>
#include <render/render.hpp>
#include <render/buffer.hpp>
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
        std::unique_ptr<synmer::render::RenderUnit> renderUnit;
        std::unique_ptr<synmer::render::RenderUnit> shadowRenderUnit;
        bool castsShadow;

        RenderableObject(const RenderableObject &) = delete;
        RenderableObject &operator=(const RenderableObject &) = delete;

        RenderableObject(RenderableObject &&other) noexcept
            : material(std::move(other.material)),
              textureIndices(std::move(other.textureIndices)),
              renderUnit(std::move(other.renderUnit)),
              shadowRenderUnit(std::move(other.shadowRenderUnit)),
              castsShadow(other.castsShadow),
              renderID(other.renderID),
              shadowRenderID(std::exchange(other.shadowRenderID, 0)) {}

        RenderableObject &operator=(RenderableObject &&other) noexcept
        {
            if (this != &other)
            {
                if (renderUnit)
                {
                    synmer::render::Renderer::WaitIdle();
                    Unload();
                }
                material = std::move(other.material);
                textureIndices = std::move(other.textureIndices);
                renderUnit = std::move(other.renderUnit);
                shadowRenderUnit = std::move(other.shadowRenderUnit);
                castsShadow = other.castsShadow;
                renderID = other.renderID;
                shadowRenderID = std::exchange(other.shadowRenderID, 0);
            }
            return *this;
        }

        static synmer::common::Result<RenderableObject> Create(const synmer::common::Transform &transform, const RenderableObjectData &data)
        {
            RenderableObject object(transform, data);
            if (auto result = object.registerRenderUnits(data.material.Get()); !result)
                return std::unexpected(result.error());
            return object;
        }

        ~RenderableObject() {}

        void OnTransformed(const synmer::common::Transform &transform)
        {
            renderUnit->modelMatrix = transform.model;
            shadowRenderUnit->modelMatrix = transform.model;
        }

        void FillData(RenderableObjectData &data) const
        {
            data.material.SetAsset(material);
            data.mesh.SetAsset(renderUnit->mesh);
            data.textureIndices = textureIndices;
            data.castsShadow = castsShadow;
        }

        void Unload()
        {
            unloadFromEngine(material, castsShadow);
        }

        synmer::common::Result<void> SetMaterial(const std::shared_ptr<synmer::render::Material> &mat)
        {
            if (!mat)
                return std::unexpected("RenderableObject requires a material");
            if (mat == material)
                return {};
            return registerRenderUnits(mat);
        }

        void SetCastShadow(bool castShadow)
        {
            if (castShadow == castsShadow)
                return;

            castsShadow = castShadow;
            if (material->renderMode == synmer::render::MaterialRenderMode::BLEND_MODE)
                return;

            synmer::render::ShadowPass *shadowPass = synmer::render::Renderer::GetInstance()->GetShadowPass();
            if (shadowPass == nullptr)
                return;

            if (castsShadow && shadowRenderID == 0)
                shadowRenderID = shadowPass->AddUnit(shadowRenderUnit.get());
            else if (!castsShadow && shadowRenderID != 0)
            {
                shadowPass->RemoveUnit(shadowRenderID);
                shadowRenderID = 0;
            }
        }

        synmer::common::Result<void> SetMesh(const std::shared_ptr<const synmer::render::Mesh> &mesh)
        {
            if (!mesh)
                return std::unexpected("RenderableObject requires a mesh");
            renderUnit->mesh = mesh;
            renderUnit->selectedLod = 0;
            renderUnit->motionHistoryValid = false;
            shadowRenderUnit->mesh = mesh;
            shadowRenderUnit->selectedLod = 0;
            return {};
        }

    private:
        synmer::ds::id64_t renderID;
        synmer::ds::id64_t shadowRenderID;

        RenderableObject(const synmer::common::Transform &transform, const RenderableObjectData &componentData)
            : textureIndices(componentData.textureIndices), castsShadow(componentData.castsShadow),
              shadowRenderID(0)
        {
            auto mesh = componentData.mesh.Get();
            renderUnit = textureIndices.size() == 0 ? std::make_unique<synmer::render::RenderUnit>(mesh, transform.model)
                                                    : std::make_unique<synmer::render::RenderUnit>(mesh,
                                                                                                   transform.model,
                                                                                                   std::vector<synmer::render::PushConstantInfo>{synmer::render::PushConstantInfo(static_cast<uint32_t>(sizeof(glm::ivec4)),
                                                                                                                                                                                  textureIndices.data(), false, synmer::render::GBUFFER_MATERIAL_CONSTANT_OFFSET)},
                                                                                                   0);
            shadowRenderUnit = std::make_unique<synmer::render::RenderUnit>(mesh, transform.model);
            shadowRenderUnit->lodSource = renderUnit.get();
        }

        synmer::common::Result<void> registerRenderUnits(const std::shared_ptr<synmer::render::Material> &mat)
        {
            auto *renderer = synmer::render::Renderer::GetInstance();
            const bool blend = mat->renderMode == synmer::render::MaterialRenderMode::BLEND_MODE;
            auto *transparent = blend ? renderer->GetTransparentPass() : nullptr;
            if (blend && !transparent)
                return std::unexpected("blend material " + std::to_string(mat->handle) + " requires the transparent pass");

            if (material)
                Unload();
            material = mat;
            if (blend)
                renderID = transparent->AddUnit(material, renderUnit.get());
            else
            {
                renderID = renderer->GetGBufferPass()->AddUnit(material, renderUnit.get());
                if (castsShadow)
                    if (auto *shadowPass = renderer->GetShadowPass())
                        shadowRenderID = shadowPass->AddUnit(shadowRenderUnit.get());
            }
            return {};
        }

        void unloadFromEngine(std::shared_ptr<synmer::render::Material> &mat, bool castShadow)
        {
            synmer::render::Renderer *renderer = synmer::render::Renderer::GetInstance();
            if (mat->renderMode == synmer::render::MaterialRenderMode::BLEND_MODE)
                renderer->GetTransparentPass()->RemoveUnit(renderID);
            else
                renderer->GetGBufferPass()->RemoveUnit(mat.get(), renderID);

            if (castShadow && mat->renderMode != synmer::render::MaterialRenderMode::BLEND_MODE && shadowRenderID != 0)
            {
                synmer::render::ShadowPass *shadowPass = renderer->GetShadowPass();
                if (shadowPass != nullptr)
                    shadowPass->RemoveUnit(shadowRenderID);
                shadowRenderID = 0;
            }
        }
    };
}

#endif
