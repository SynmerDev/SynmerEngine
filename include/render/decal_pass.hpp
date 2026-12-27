#pragma once

#include <render/gbuffer.hpp>
#include <render/draw_submitter.hpp>
#include <render/subpass.hpp>
#include <unordered_map>

namespace synmer::render
{
    class DecalPass : public RenderPassBase
    {
    public:
        DecalPass(RenderContext *ctx, VkDescriptorSet *sets)
            : RenderPassBase(DECAL_PASS, ctx, sets) {}
        ~DecalPass() override;
        void Init(int subpassID, FrameGraph &frameGraph,
                  std::map<std::string, synmer::ds::id32_t> &blackboard,
                  ResourceNodeIDMap &currentResourceNodeID) override;
        void Reset() override;
        static synmer::common::Result<void> ValidateMaterial(const Material &material);
        void Prepare(entt::registry &registry);
        void Render(TaskNode &, FrameGraph &, VkCommandBuffer commandBuffer,
                    uint32_t currentFrame, uint32_t imageIndex) override;

    private:
        struct MaterialState
        {
            ~MaterialState();
            std::shared_ptr<Material> material;
            std::unique_ptr<GraphicsPipeline> pipeline;
            VkDescriptorSet textures = VK_NULL_HANDLE;
        };
        GBuffer *gbuffer = nullptr;
        VkDescriptorSet depthDescriptorSets[MAX_FRAMES_IN_FLIGHT]{};
        struct DrawItem
        {
            MaterialState *state;
            const glm::mat4 *worldToDecal;
            VkRect2D scissor;
            uint64_t order;
        };
        std::unordered_map<Material *, MaterialState> materials;
        DrawBatch<DrawItem> batch;
        MaterialState &getMaterial(const std::shared_ptr<Material> &material);
        void updateDepthDescriptor(uint32_t frame);
        void onTransientResourcesReady(FrameGraph &, uint32_t frame);
        VkRect2D projectionScissor(const glm::mat4 &modelViewProjection) const;
    };
}
