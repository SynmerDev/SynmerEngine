#pragma once

#include <component.hpp>
#include <json_validation.hpp>
#include <asset/asset_ref.hpp>
#include <asset/asset_manager.hpp>
#include <component/transform.hpp>
#include <render/render.hpp>
#include <utility>

namespace synmer::component
{
    struct DecalData
    {
        synmer::common::AssetRef<synmer::render::Material> material;

        DecalData() = default;
        explicit DecalData(const nlohmann::json &json)
            : material(json["material"].get<synmer::common::AssetHandle>()) {}

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            return synmer::common::json_validation::Object(json).Require({"material"}).Unsigneds({"material"}).Result();
        }

        synmer::common::Result<void> ValidateAssets() const
        {
            if (!material.IsResolved())
                return synmer::common::AssetManager::ValidateMaterial(material.Handle());
            return {};
        }

        void ConstructAssetLoadBatch(synmer::common::LoadBatch &batch) const
        {
            if (!material.IsResolved())
                batch[synmer::common::ASSET_MATERIAL].insert(material.Handle());
        }

        synmer::common::Result<void> LoadAssets()
        {
            if (!material.IsResolved())
            {
                auto loaded = synmer::common::AssetManager::LoadMaterial(material.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                material.Resolve(std::move(*loaded));
            }
            return validateResolvedAssets();
        }

        synmer::common::Result<void> ResolveAssets(const synmer::common::BatchResult &loaded)
        {
            if (!material.IsResolved())
                material.Resolve(*loaded.materials.at(material.Handle()));
            return validateResolvedAssets();
        }

        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::Decal.jsonName}, {"material", material.Handle()}};
        }

    private:
        synmer::common::Result<void> validateResolvedAssets() const
        {
            if (material.Get())
                return synmer::render::DecalPass::ValidateMaterial(*material.Get());
            return {};
        }
    };

    class Decal
    {
    public:
        Decal(Decal &&) noexcept = default;
        Decal &operator=(Decal &&) noexcept = default;

        static synmer::common::Result<Decal> Create(const synmer::common::Transform &transform, const DecalData &data)
        {
            synmer::render::Renderer::GetDecalPass();
            Decal decal;
            decal.material = data.material.Get();
            decal.OnTransformed(transform);
            return decal;
        }

        void OnTransformed(const synmer::common::Transform &transform)
        {
            model = transform.model;
            visible = glm::determinant(glm::mat3(model)) != 0.0f;
            if (visible)
                worldToDecal = glm::inverse(model);
        }

        const std::shared_ptr<synmer::render::Material> &GetMaterial() const { return material; }

        synmer::common::Result<void> SetMaterial(std::shared_ptr<synmer::render::Material> value)
        {
            if (value)
                if (auto valid = synmer::render::DecalPass::ValidateMaterial(*value); !valid)
                    return valid;
            material = std::move(value);
            return {};
        }

        void FillData(DecalData &data) const { data.material.SetAsset(material); }

        glm::mat4 model{1.0f};
        glm::mat4 worldToDecal{1.0f};
        bool visible = true;
        uint64_t order = nextOrder++;

    private:
        Decal() = default;

        // Alpha blending follows creation order even when ECS storage is compacted.
        inline static uint64_t nextOrder = 0;
        std::shared_ptr<synmer::render::Material> material;
    };
}
