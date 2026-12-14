#ifndef UI_RENDERABLE_COMPONENT_H
#define UI_RENDERABLE_COMPONENT_H

#include <ui/ui.hpp>
#include <render/render.hpp>
#include <memory>
#include <vector>
#include <utility>

namespace synmer::render
{
    class Layered2DRenderUnit;
}

namespace synmer::ui
{
    class UIRenderableComponent : public UIComponent
    {
    public:
        explicit UIRenderableComponent(const UINodeData &data,
                                       std::shared_ptr<synmer::render::Material> componentMaterial,
                                       const std::shared_ptr<synmer::common::Font> &font = nullptr)
            : UIComponent(data), material(std::move(componentMaterial))
        {
            synmer::render::Layered2DRenderer *renderer = synmer::render::Renderer::GetLayered2DRenderer();

            if (material == nullptr)
                material = renderer->GetDefaultMaterial();

            id = renderer->AllocateUnit(material, glm::mat4(1.0f), quadIDs, font);
            renderUnit = renderer->GetUnit(id);
        }

        ~UIRenderableComponent() override = default;

        UIRenderableComponent(const UIRenderableComponent &) = delete;
        UIRenderableComponent &operator=(const UIRenderableComponent &) = delete;

    protected:
        void setRenderFont(const std::shared_ptr<synmer::common::Font> &font)
        {
            synmer::render::Renderer::GetLayered2DRenderer()->UpdateUnitFont(id, font);
        }

        void unload() override
        {
            synmer::render::Layered2DRenderer *renderer = synmer::render::Renderer::GetLayered2DRenderer();
            renderer->DestroyUnit(id);
            synmer::render::Renderer::GetQuadManager()->Release(quadIDs);
        }

        void updateRenderTransform(const glm::mat4 &matrix, float order) override
        {
            renderUnit->modelMatrix = matrix;
            renderUnit->modelMatrix[3].z = order;
        }

        bool setGeometry(std::vector<synmer::render::QuadInstanceGPU> newQuads)
        {
            if (!setQuads(std::move(newQuads)))
                return false;

            synmer::render::Layered2DRenderer *renderer = synmer::render::Renderer::GetLayered2DRenderer();
            return renderer->UpdateUnitQuadIDs(id, quadIDs);
        }

        void setQuadColor(const glm::vec4 &color)
        {
            synmer::render::QuadManager *quadManager = synmer::render::Renderer::GetQuadManager();
            for (synmer::render::QuadID quadID : quadIDs)
                quadManager->UpdateColor(quadID, color);
        }

        std::shared_ptr<synmer::render::Material> material;
        std::vector<synmer::render::QuadID> quadIDs;

    private:
        synmer::ds::id32_t id;
        synmer::render::Layered2DRenderUnit *renderUnit;

        bool setQuads(std::vector<synmer::render::QuadInstanceGPU> newQuads)
        {
            synmer::render::QuadManager *quadManager = synmer::render::Renderer::GetQuadManager();
            if (!quadManager->CanAllocate(newQuads.size(), quadIDs.size()))
                return false;

            quadManager->Release(quadIDs);
            std::vector<synmer::render::QuadID> newQuadIDs;
            quadManager->Allocate(newQuads, newQuadIDs);
            quadIDs = std::move(newQuadIDs);
            return true;
        }
    };
}

#endif
