#ifndef EDITOR_ENTITY_PICKER_H
#define EDITOR_ENTITY_PICKER_H

#include <render/pipeline.hpp>
#include <render/camera.hpp>
#include <entt/entity/entity.hpp>
#include <glm/vec2.hpp>
#include <map>
#include <memory>

namespace synmer::common { class SceneManager; }

namespace synmer::editor
{
    class EntityPicker
    {
    public:
        explicit EntityPicker(VkFormat depthFormat);
        entt::entity Pick(synmer::common::SceneManager &scene, const synmer::render::CameraInfo &camera,
                          glm::uvec2 extent, glm::uvec2 pixel);

    private:
        VkFormat depthFormat;
        std::shared_ptr<synmer::render::ShaderModuleSet> shaders[2];
        std::map<std::pair<bool, uint32_t>, std::unique_ptr<synmer::render::GraphicsPipeline>> pipelines;

        synmer::render::GraphicsPipeline &getPipeline(bool skinned, uint32_t stride);
    };
}

#endif
