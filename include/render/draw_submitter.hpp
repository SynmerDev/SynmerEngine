#pragma once

#include <render/draw_batch.hpp>
#include <render/frustum.hpp>
#include <render/material.hpp>
#include <render/mesh.hpp>
#include <render/pipeline.hpp>
#include <entt/entity/fwd.hpp>

namespace synmer::render
{
    struct MeshMaterial
    {
        explicit MeshMaterial(const std::shared_ptr<Material> &material) : material(material)
        {
            if (!material->textures.empty())
            {
                textures = material->shader->CreateDescriptorSet(1);
                material->UpdateDescriptorSet(textures);
            }
        }

        ~MeshMaterial() { VulkanResourceManager::FreeDescriptorSet(textures); }

        std::shared_ptr<Material> material;
        std::unique_ptr<GraphicsPipeline> pipeline;
        VkDescriptorSet textures = VK_NULL_HANDLE;
    };

    struct MeshDraw
    {
        const Mesh *mesh;
        const glm::mat4 *model;
        uint32_t lod;
        VkDescriptorSet skeleton = VK_NULL_HANDLE;
        std::span<const glm::ivec4> textureIndices{};
    };

    // Each cached state owns one pipeline and its material bindings.
    struct ByMaterialAndMesh
    {
        bool operator()(const auto &a, const auto &b) const
        {
            if (a.state != b.state)
                return std::less<>{}(a.state, b.state);
            return std::less<>{}(a.draw.mesh, b.draw.mesh);
        }
    };

    class DrawSubmitter
    {
    public:
        explicit DrawSubmitter(VkCommandBuffer commandBuffer) : commandBuffer(commandBuffer) {}

        void Submit(const auto &draws, auto bindState, auto draw)
        {
            decltype(draws[0].state) bound = nullptr;
            for (size_t i = 0; i < draws.Size(); ++i)
            {
                const auto &item = draws[i];
                if (bound != item.state)
                {
                    bound = item.state;
                    bound->pipeline->Bind(commandBuffer);
                    layout = bound->pipeline->GetPipelineLayout();
                    bindState(*bound);
                }
                draw(item);
            }
        }

        void BindSet(uint32_t index, VkDescriptorSet set) const
        {
            vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, index, 1, &set, 0, nullptr);
        }

        void Push(uint32_t offset, const auto &value) const
        {
            vkCmdPushConstants(commandBuffer, layout, VK_SHADER_STAGE_ALL, offset, sizeof(value), &value);
        }

        void BindMaterial(const MeshMaterial &state, VkDescriptorSet global) const
        {
            BindSet(0, global);
            if (state.textures)
                BindSet(1, state.textures);
            state.material->SetPushConstants(commandBuffer, layout);
        }

        void DrawMesh(const MeshDraw &draw, uint32_t skeletonSet = 1)
        {
            Push(0, *draw.model);
            if (draw.skeleton)
                BindSet(skeletonSet, draw.skeleton);
            if (mesh != draw.mesh)
            {
                mesh = draw.mesh;
                indexType = VK_INDEX_TYPE_MAX_ENUM;
            }
            const auto &primitives = mesh->GetLodInfos(draw.lod);
            for (uint32_t i = 0; i < primitives.size(); ++i)
            {
                if (!draw.textureIndices.empty())
                    Push(GBUFFER_MATERIAL_CONSTANT_OFFSET, draw.textureIndices[i]);
                mesh->RenderPrimitive(commandBuffer, i, indexType, draw.lod);
            }
        }

    private:
        VkCommandBuffer commandBuffer;
        VkPipelineLayout layout = VK_NULL_HANDLE;
        const Mesh *mesh = nullptr;
        VkIndexType indexType = VK_INDEX_TYPE_MAX_ENUM;
    };
}
