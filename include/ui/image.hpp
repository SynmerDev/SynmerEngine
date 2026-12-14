#pragma once

#include <ui/ui_renderable.hpp>
#include <render/math_json.hpp>
#include <asset/asset_manager.hpp>
#include <asset/asset_ref.hpp>

namespace synmer::ui
{
    struct UIImageData : UINodeData
    {
        synmer::common::AssetRef<synmer::render::Texture2D> texture;
        glm::vec4 color{1.0f};
        glm::vec4 uvRect{0, 0, 1, 1};
        bool preserveAspect = false;

        UIImageData() = default;
        explicit UIImageData(const nlohmann::json &json)
            : UINodeData(json), texture(json.value("texture", synmer::common::AssetHandle{0})),
              preserveAspect(json.value("preserveAspect", false))
        {
            color = json.value("color", color);
            uvRect = json.value("uvRect", uvRect);
        }

        static synmer::common::Result<void> ValidateUVRect(const glm::vec4 &value)
        {
            for (int i = 0; i < 4; ++i)
                if (!std::isfinite(value[i]) || value[i] < 0 || value[i] > 1)
                    return std::unexpected("image UV coordinates must be in [0, 1]");
            if (value.x > value.z || value.y > value.w)
                return std::unexpected("image UV minimum must not exceed maximum");
            return {};
        }

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            if (auto valid = Object(json).Unsigneds({"texture"}).Vectors({"color", "uvRect"}, 4).Booleans({"preserveAspect"}).Result(); !valid)
                return valid;
            return validateCommonJSON(json);
        }

        UIType GetType() const override { return UIType::Image; }
        std::unique_ptr<UINodeData> Clone() const override { return std::make_unique<UIImageData>(*this); }

        synmer::common::Result<void> Validate() const override
        {
            if (!isFiniteColor(color))
                return std::unexpected("UI color must be finite");
            if (auto valid = ValidateUVRect(uvRect); !valid)
                return valid;
            return UINodeData::Validate();
        }

        void ConstructAssetLoadBatch(synmer::common::LoadBatch &batch) const override
        {
            if (texture.Handle() != 0 && !texture.Get())
                batch[synmer::common::ASSET_TEXTURE].insert(texture.Handle());
            UINodeData::ConstructAssetLoadBatch(batch);
        }

        synmer::common::Result<void> ValidateAssets() const override
        {
            if (texture.Handle() != 0 && !texture.Get())
                if (auto valid = synmer::common::AssetManager::ValidateTexture2D(texture.Handle()); !valid)
                    return std::unexpected("image texture: " + valid.error());
            return UINodeData::ValidateAssets();
        }

        synmer::common::Result<void> LoadAssets() override
        {
            if (texture.Handle() != 0 && !texture.Get())
            {
                auto loaded = synmer::common::AssetManager::LoadTexture2D(texture.Handle());
                if (!loaded)
                    return std::unexpected("image: " + loaded.error());
                texture.Resolve(std::move(*loaded));
            }
            return UINodeData::LoadAssets();
        }

        synmer::common::Result<void> ResolveAssets(const synmer::common::BatchResult &loaded) override
        {
            if (texture.Handle() != 0 && !texture.Get())
                texture.Resolve(*loaded.textures.at(texture.Handle()));
            return UINodeData::ResolveAssets(loaded);
        }

        nlohmann::json ToJSON() const override
        {
            auto json = UINodeData::ToJSON();
            json["type"] = "uiImage";
            json["texture"] = texture.Handle();
            json["color"] = color;
            json["uvRect"] = uvRect;
            json["preserveAspect"] = preserveAspect;
            return json;
        }
    };

    class UIImage : public UIRenderableComponent
    {
    public:
        explicit UIImage(const UIImageData &data)
            : UIRenderableComponent(data, synmer::render::Renderer::GetLayered2DRenderer()->GetImageMaterial()),
              texture(data.texture), preserveAspect(data.preserveAspect)
        {
            auto registered = synmer::render::Renderer::GetLayered2DRenderer()->RegisterImageTexture(texture.Get());
            if (!registered)
                SYNMER_LOG_ERROR("Cannot render UIImage {}: {}", name, registered.error());
            synmer::render::QuadInstanceGPU quad{};
            quad.color = data.color;
            quad.uvRect = data.uvRect;
            quad.atlasInfo.x = registered.value_or(UINT32_MAX);
            updateGeometry(quad);
            if (quadIDs.empty() && registered)
                synmer::render::Renderer::GetLayered2DRenderer()->UnregisterImageTexture(*registered);
        }

        UIType GetType() const override { return UIType::Image; }
        std::unique_ptr<UINodeData> ToData() const override
        {
            auto data = std::make_unique<UIImageData>();
            fillImageData(*data);
            return data;
        }

        synmer::common::Result<void> SetTexture(synmer::common::AssetHandle handle)
        {
            using synmer::common::AssetManager;
            std::shared_ptr<synmer::render::Texture2D> loaded;
            if (handle != 0)
            {
                auto result = AssetManager::LoadTexture2D(handle);
                if (!result)
                    return std::unexpected("image: " + result.error());
                loaded = std::move(*result);
            }
            if (quadIDs.empty())
                return std::unexpected("image quad is not allocated");
            auto *renderer = synmer::render::Renderer::GetLayered2DRenderer();
            auto registered = renderer->RegisterImageTexture(loaded);
            if (!registered)
                return std::unexpected(registered.error());
            auto quad = getQuad();
            if (quad.atlasInfo.x != UINT32_MAX)
                renderer->UnregisterImageTexture(quad.atlasInfo.x);
            texture.SetAsset(std::move(loaded));
            invalidateLayout();
            quad.atlasInfo.x = *registered;
            updateGeometry(quad);
            return {};
        }

        virtual synmer::common::Result<void> SetColor(const glm::vec4 &value)
        {
            if (quadIDs.empty())
                return std::unexpected("image quad is not allocated");
            setQuadColor(value);
            return {};
        }

        synmer::common::Result<void> SetUVRect(const glm::vec4 &value)
        {
            if (auto valid = UIImageData::ValidateUVRect(value); !valid)
                return valid;
            if (quadIDs.empty())
                return std::unexpected("image quad is not allocated");
            auto quad = getQuad();
            quad.uvRect = value;
            invalidateLayout();
            updateGeometry(quad);
            return {};
        }

        void SetPreserveAspect(bool value)
        {
            preserveAspect = value;
            onSizeChanged();
        }

        synmer::common::AssetHandle GetTexture() const { return texture.Handle(); }
        virtual glm::vec4 GetColor() const { return getQuad().color; }
        glm::vec4 GetUVRect() const { return getQuad().uvRect; }
        bool GetPreserveAspect() const { return preserveAspect; }

    protected:
        void fillImageData(UIImageData &data) const
        {
            fillData(data);
            data.texture = texture;
            data.color = GetColor();
            data.uvRect = GetUVRect();
            data.preserveAspect = preserveAspect;
        }

    private:
        synmer::common::AssetRef<synmer::render::Texture2D> texture;
        bool preserveAspect;

        glm::vec2 measureContent(std::optional<float> width) const override
        {
            const auto &asset = texture.Get();
            if (!asset)
                return glm::vec2(0);
            const auto uv = GetUVRect();
            return glm::vec2(asset->width, asset->height) * glm::vec2(uv.z - uv.x, uv.w - uv.y);
        }

        void unload() override
        {
            const auto index = getQuad().atlasInfo.x;
            if (index != UINT32_MAX)
                synmer::render::Renderer::GetLayered2DRenderer()->UnregisterImageTexture(index);
            UIRenderableComponent::unload();
        }

        synmer::render::QuadInstanceGPU getQuad() const
        {
            if (!quadIDs.empty())
                return synmer::render::Renderer::GetQuadManager()->Get(quadIDs.front());
            synmer::render::QuadInstanceGPU quad{};
            quad.color = glm::vec4(1.0f);
            quad.uvRect = {0, 0, 1, 1};
            quad.atlasInfo.x = UINT32_MAX;
            return quad;
        }

        void onSizeChanged() override
        {
            if (!quadIDs.empty())
                updateGeometry(getQuad());
        }

        void updateGeometry(synmer::render::QuadInstanceGPU quad)
        {
            glm::vec2 size = quad.atlasInfo.x == UINT32_MAX ? glm::vec2(0) : resolvedSize;
            if (preserveAspect)
            {
                const auto &asset = texture.Get();
                const glm::vec2 pixels = glm::vec2(asset ? asset->width : 1, asset ? asset->height : 1) *
                                         glm::vec2(quad.uvRect.z - quad.uvRect.x, quad.uvRect.w - quad.uvRect.y);
                size = pixels.x > 0 && pixels.y > 0
                           ? pixels * glm::min(size.x / pixels.x, size.y / pixels.y)
                           : glm::vec2(0);
            }
            const auto offset = (resolvedSize - size) * 0.5f;
            quad.quadRect = {offset.x, offset.y, offset.x + size.x, offset.y + size.y};
            if (!quadIDs.empty())
                synmer::render::Renderer::GetQuadManager()->Update(quadIDs.front(), quad);
            else if (!setGeometry({quad}))
                SYNMER_LOG_ERROR("Cannot allocate UIImage quad for {}", name);
        }
    };
}
