#ifndef TRANSPARENT_PASS_H
#define TRANSPARENT_PASS_H

#include <render/hdr_color.hpp>
#include <render/light_manager.hpp>
#include <render/draw_submitter.hpp>
#include <render/shadow_manager.hpp>
#include <render/skybox.hpp>
#include <render/subpass.hpp>
#include <unordered_map>

namespace synmer::render
{
    class TransparentPass : public RenderPassBase
    {
    public:
        TransparentPass(RenderContext *ctx, VkDescriptorSet *globalDescriptorSets,
                        LightManager *lightManager, SkyboxManager *skyboxManager,
                        ShadowManager *shadowManager, HDRColorManager *hdrColorManager);
        ~TransparentPass() override;

        void Reset() override
        {
            batch.Clear();
            materialStates.clear();
        }

        void Init(int subpassID, FrameGraph &frameGraph,
                  std::map<std::string, synmer::ds::id32_t> &blackboard,
                  ResourceNodeIDMap &currentResourceNodeID) override;
        void Prepare(entt::registry &registry);

        void Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer,
                    uint32_t currentFrame, uint32_t imageIndex) override;

    private:
        struct DrawItem
        {
            MeshMaterial *state;
            MeshDraw draw;
            float viewDepth;
            entt::entity entity;
        };

        LightManager *lightManager;
        SkyboxManager *skyboxManager;
        ShadowManager *shadowManager;
        HDRColorManager *hdrColorManager;
        std::shared_ptr<Texture2D> brdfLUT;
        DescriptorSetInfo environmentDescriptorInfo;
        VkDescriptorSet environmentDescriptorSets[MAX_FRAMES_IN_FLIGHT]{};
        std::unordered_map<Material *, MeshMaterial> materialStates;
        DrawBatch<DrawItem> batch;
        synmer::ds::id32_t taskNodeID;
        uint32_t hdrColorImageIndex;

        void constructFrameGraph(FrameGraph &frameGraph,
                                 std::map<std::string, synmer::ds::id32_t> &blackboard,
                                 ResourceNodeIDMap &currentResourceNodeID);
        MeshMaterial &getMaterial(const std::shared_ptr<Material> &material);
        void createGraphicsPipeline(MeshMaterial &state);
        void initEnvironmentDescriptorSets();
    };
}

#endif
