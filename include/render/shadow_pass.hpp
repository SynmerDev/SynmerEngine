#ifndef SHADOW_PASS_H
#define SHADOW_PASS_H

#include <render/draw_submitter.hpp>
#include <render/subpass.hpp>
#include <render/shadow_manager.hpp>

namespace synmer::render
{
    class ShadowPass : public RenderPassBase
    {
    public:
        static void SetPipelineDefaults(PipelineConfig &config, const RenderContext &context);

        ShadowPass(RenderContext *ctx, VkDescriptorSet *globalDescriptorSets, ShadowManager *shadowManager)
            : RenderPassBase(SHADOW_PASS, ctx, globalDescriptorSets), shadowManager(shadowManager),
              shadowTaskNodeID(0) {}

        void Reset() override { batch.Clear(); }

        void Init(int subpassID,
                  FrameGraph &frameGraph,
                  std::map<std::string, synmer::ds::id32_t> &blackboard,
                  ResourceNodeIDMap &currentResourceNodeID) override;

        void Prepare(entt::registry &registry, uint32_t currentFrame);
        void Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t imageIndex) override;

    private:
        struct PipelineState
        {
            std::unique_ptr<Pipeline> pipeline;
            const Pipeline *GetPipeline() const { return pipeline.get(); }
        };

        struct DrawItem
        {
            PipelineState *state;
            MeshDraw draw;
            AABB worldBounds;
        };

        ShadowManager *shadowManager;
        PipelineState rigid, skinned;
        DrawBatch<DrawItem> batch;
        DrawView<DrawItem> visible{batch};
        synmer::ds::id32_t shadowTaskNodeID;

        void constructFrameGraph(FrameGraph &frameGraph,
                                 std::map<std::string, synmer::ds::id32_t> &blackboard,
                                 ResourceNodeIDMap &currentResourceNodeID);
    };
}

#endif
