#ifndef SKYBOX_RENDER_H
#define SKYBOX_RENDER_H

#include <render/skybox.hpp>
#include <render/pipeline.hpp>
#include <render/material.hpp>
#include <render/mesh.hpp>
#include <render/subpass.hpp>
#include <render/hdr_color.hpp>

namespace synmer::render
{
    class SkyboxRenderer : public RenderPassBase
    {
    public:
        SkyboxRenderer(RenderContext *ctx, VkDescriptorSet *globalDescriptorSets, SkyboxManager *skyboxManager, HDRColorManager *hdrColorManager)
            : RenderPassBase(SKYBOX_RENDERER, ctx, globalDescriptorSets), skyboxManager(skyboxManager), hdrColorManager(hdrColorManager) {}

        void Init(int subpassID,
                  FrameGraph &frameGraph,
                  std::map<std::string, synmer::ds::id32_t> &blackboard,
                  ResourceNodeIDMap &currentResourceNodeID) override
        {
            RenderPassBase::Init(subpassID, frameGraph, blackboard, currentResourceNodeID);
            initResources();
            createDescriptorSet();
            createGraphicsPipeline();
            constructFrameGraph(frameGraph, blackboard, currentResourceNodeID);
        }

        void Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t imageIndex) override;

    private:
        VkDescriptorSet skyBoxDescriptorSets[MAX_FRAMES_IN_FLIGHT];
        std::unique_ptr<GraphicsPipeline> renderPipeline;
        std::unique_ptr<Mesh> skyboxMesh;
        std::shared_ptr<Material> skyboxMaterial;
        SkyboxManager *skyboxManager;
        HDRColorManager *hdrColorManager;
        uint32_t hdrColorImageIndex;

        void constructFrameGraph(FrameGraph &frameGraph,
                                 std::map<std::string, synmer::ds::id32_t> &blackboard,
                                 ResourceNodeIDMap &currentResourceNodeID);
        void initResources();
        void createDescriptorSet();
        void createGraphicsPipeline();
    };
}

#endif
