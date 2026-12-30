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
        static void SetPipelineDefaults(PipelineConfig &config, const RenderContext &context);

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
        GBuffer *gbuffer = nullptr;
        VkDescriptorSet depthDescriptorSets[MAX_FRAMES_IN_FLIGHT]{};
        struct DrawItem
        {
            MeshMaterial *state;
            const glm::mat4 *worldToDecal;
            VkRect2D scissor;
            uint64_t order;
        };
        std::unordered_map<Material *, MeshMaterial> materials;
        DrawBatch<DrawItem> batch;
        void updateDepthDescriptor(uint32_t frame);
        void onTransientResourcesReady(FrameGraph &, uint32_t frame);
        VkRect2D projectionScissor(const glm::mat4 &modelViewProjection) const;
    };
}
