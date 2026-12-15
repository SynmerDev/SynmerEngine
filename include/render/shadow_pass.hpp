#ifndef SHADOW_PASS_H
#define SHADOW_PASS_H

#include <render/renderinfo.hpp>
#include <render/subpass.hpp>
#include <render/shadow_manager.hpp>

namespace synmer::render
{
    class ShadowPass : public RenderPassBase
    {
    public:
        ShadowPass(RenderContext *ctx, VkDescriptorSet *globalDescriptorSets, ShadowManager *shadowManager)
            : RenderPassBase(SHADOW_PASS, ctx, globalDescriptorSets), shadowManager(shadowManager),
              shadowTaskNodeID(0), unitAllocator(1) {}

        ~ShadowPass() {}

        void Reset() override
        {
            unitMaterialMap.clear();
            renderInfoMap.clear();
            unitAllocator = synmer::ds::NaiveIDAllocator<synmer::ds::id64_t>(1);
        }

        void Init(int subpassID,
                  FrameGraph &frameGraph,
                  std::map<std::string, synmer::ds::id32_t> &blackboard,
                  ResourceNodeIDMap &currentResourceNodeID) override;

        synmer::ds::id64_t AddUnit(RenderUnit *unit, bool isSkin = false);
        void RemoveUnit(synmer::ds::id64_t id);

        void UpdateLods(const glm::mat4 &viewProjection)
        {
            for (auto &[material, info] : renderInfoMap)
                for (auto &[id, unit] : info->units)
                    unit->UpdateLod(viewProjection);
        }

        void Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t imageIndex) override;
        void OnWindowResize(FrameGraph &frameGraph, RenderContext *ctx) override;

    private:
        ShadowManager *shadowManager;
        std::shared_ptr<Material> shadowMaterial;
        std::shared_ptr<Material> shadowSkinMaterial;
        std::map<Material *, std::unique_ptr<RenderInfo>> renderInfoMap;
        std::map<synmer::ds::id64_t, Material *> unitMaterialMap;
        synmer::ds::id32_t shadowTaskNodeID;
        synmer::ds::NaiveIDAllocator<synmer::ds::id64_t> unitAllocator;

        void constructFrameGraph(FrameGraph &frameGraph,
                                 std::map<std::string, synmer::ds::id32_t> &blackboard,
                                 ResourceNodeIDMap &currentResourceNodeID);
        void createGraphicsPipeline(RenderInfo &renderInfo, bool isSkin);
        void registerMaterial(std::shared_ptr<Material> &material, bool isSkin);
    };
}

#endif
