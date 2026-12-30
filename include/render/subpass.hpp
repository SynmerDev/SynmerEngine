#ifndef SUBPASS_H
#define SUBPASS_H

#include <render/frame_graph.hpp>

namespace synmer::render
{
    class RenderPassBase
    {
    public:
        PassType type;
        int subpassID;
        RenderContext *context;
        VkDescriptorSet *globalDescriptorSets;

        RenderPassBase(PassType type, RenderContext *ctx, VkDescriptorSet *globalDescriptorSets)
            : type(type), context(ctx), globalDescriptorSets(globalDescriptorSets) {}

        virtual ~RenderPassBase() {}

        virtual void Reset() {}

        virtual void Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t imageIndex) = 0;

        virtual void Init(int subpassID,
                          FrameGraph &frameGraph,
                          std::map<std::string, synmer::ds::id32_t> &blackboard,
                          ResourceNodeIDMap &currentResourceNodeID)
        {
            this->subpassID = subpassID;
        }

        virtual void OnWindowResize(FrameGraph &frameGraph, RenderContext *ctx) {}

    protected:
        VkDescriptorImageInfo getDepthDescriptor(uint32_t currentFrame) const
        {
            const auto sampler = VulkanResourceManager::GetSampler(
                VK_FILTER_NEAREST, VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                false, VK_SAMPLER_MIPMAP_MODE_NEAREST, 0.0f);
            return {sampler, context->depthImageViews[currentFrame], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        }
    };
}

#endif
