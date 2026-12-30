#ifndef TONE_MAPPING_H
#define TONE_MAPPING_H

#include <render/pipeline.hpp>
#include <render/subpass.hpp>
#include <render/hdr_color.hpp>
#include <render/render_config.hpp>
#include <asset/asset_manager.hpp>
#include <functional>

namespace synmer::render
{
    class ToneMappingPass : public RenderPassBase
    {
    public:
        static void SetPipelineDefaults(PipelineConfig &config, const RenderContext &context);

        ToneMappingPass(RenderContext *ctx, VkDescriptorSet *globalDescriptorSets, HDRColorManager *hdrColorManager, const nlohmann::json &configJSON)
            : RenderPassBase(TONE_MAPPING_PASS, ctx, globalDescriptorSets), hdrColorManager(hdrColorManager), constants(configJSON) {}

        void Init(int subpassID,
                  FrameGraph &frameGraph,
                  std::map<std::string, synmer::ds::id32_t> &blackboard,
                  ResourceNodeIDMap &currentResourceNodeID) override
        {
            RenderPassBase::Init(subpassID, frameGraph, blackboard, currentResourceNodeID);
            auto pipelineResult = synmer::common::AssetManager::LoadPipelineUnique(synmer::common::BUILTIN_PIPELINE_TONE_MAPPING_ID);
            SYNMER_FATAL_IF(!pipelineResult, "{}", pipelineResult.error())
            renderPipeline = std::move(*pipelineResult);
            constructFrameGraph(frameGraph, blackboard, currentResourceNodeID);
            allocateDescriptorSet();
        }

        void Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t imageIndex) override;
        void OnWindowResize(FrameGraph &frameGraph, RenderContext *ctx) override {}

    private:
        VkDescriptorSet toneMappingDescriptorSets[MAX_FRAMES_IN_FLIGHT];
        std::unique_ptr<Pipeline> renderPipeline;
        HDRColorManager *hdrColorManager;
        synmer::ds::id32_t toneMappingTaskNodeID;
        uint32_t inputHDRColorImageIndex;
        ToneMappingConfig constants;

        void constructFrameGraph(FrameGraph &frameGraph,
                                 std::map<std::string, synmer::ds::id32_t> &blackboard,
                                 ResourceNodeIDMap &currentResourceNodeID);
        void allocateDescriptorSet();
        void onTransientResourcesReady(FrameGraph &frameGraph, uint32_t currentFrame);
    };
}

#endif
