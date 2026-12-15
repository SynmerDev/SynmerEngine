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
        static synmer::common::Result<Decal> Create(const synmer::common::Transform &transform, const DecalData &data)
        {
            auto *pass = synmer::render::Renderer::GetDecalPass();
            Decal decal;
            decal.unit->material = data.material.Get();
            decal.OnTransformed(transform);
            decal.renderID = pass->AddUnit(decal.unit.get());
            return decal;
        }

        Decal(const Decal &) = delete;
        Decal &operator=(const Decal &) = delete;
        Decal(Decal &&other) noexcept = default;
        Decal &operator=(Decal &&other) noexcept
        {
            if (this != &other)
            {
                if (unit)
                    Unload();
                unit = std::move(other.unit);
                renderID = other.renderID;
            }
            return *this;
        }

        void OnTransformed(const synmer::common::Transform &transform)
        {
            unit->model = transform.model;
            unit->visible = glm::determinant(glm::mat3(transform.model)) != 0.0f;
            if (unit->visible)
                unit->worldToDecal = glm::inverse(transform.model);
        }

        const std::shared_ptr<synmer::render::Material> &GetMaterial() const { return unit->material; }

        synmer::common::Result<void> SetMaterial(std::shared_ptr<synmer::render::Material> material)
        {
            if (material)
            {
                if (auto valid = synmer::render::DecalPass::ValidateMaterial(*material); !valid)
                    return valid;
                synmer::render::Renderer::GetDecalPass()->RegisterMaterial(material);
            }
            unit->material = std::move(material);
            return {};
        }

        void FillData(DecalData &data) const { data.material.SetAsset(unit->material); }
        void Unload() { synmer::render::Renderer::GetDecalPass()->RemoveUnit(renderID); }

    private:
        Decal() : unit(std::make_unique<synmer::render::DecalUnit>()) {}

        std::unique_ptr<synmer::render::DecalUnit> unit;
        synmer::ds::id64_t renderID;
    };
}
