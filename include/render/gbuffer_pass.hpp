#ifndef GBUFFER_PASS_H
#define GBUFFER_PASS_H

#include <render/gbuffer.hpp>
#include <render/hdr_color.hpp>
#include <render/draw_submitter.hpp>
#include <render/subpass.hpp>
#include <unordered_map>

namespace synmer::render
{

    class GBufferPass : public RenderPassBase
    {
    public:
        static void SetPipelineDefaults(PipelineConfig &config, const RenderContext &context);

        GBufferPass(RenderContext *ctx, VkDescriptorSet *globalDescriptorSets, HDRColorManager *hdrColorManager)
            : RenderPassBase(GBUFFER_PASS, ctx, globalDescriptorSets), hdrColorManager(hdrColorManager) {}

        void Init(int subpassID,
                  FrameGraph &frameGraph,
                  std::map<std::string, synmer::ds::id32_t> &blackboard,
                  ResourceNodeIDMap &currentResourceNodeID) override
        {
            RenderPassBase::Init(subpassID, frameGraph, blackboard, currentResourceNodeID);
            gbuffer = GBuffer::Init(context->width, context->height);
            initPreviousModelResources();
            constructFrameGraph(frameGraph, blackboard, currentResourceNodeID);
        }

        ~GBufferPass()
        {
            for (auto set : previousModelDescriptorSets)
                VulkanResourceManager::FreeDescriptorSet(set);
            GBuffer::Dispose();
        }

        void Reset() override
        {
            batch.Clear();
            materials.clear();
        }

        static void BindMotionHistory(entt::registry &registry);
        void Prepare(entt::registry &registry, uint32_t currentFrame, bool taaEnabled);
        void Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t imageIndex) override;
        void OnWindowResize(FrameGraph &frameGraph, RenderContext *ctx) override;

    private:
        HDRColorManager *hdrColorManager;
        uint32_t hdrColorImageIndex;

        struct MaterialState : MeshMaterial
        {
            explicit MaterialState(const std::shared_ptr<Material> &material)
                : MeshMaterial(material), motion(material->pipeline->GetShader().descriptorSetInfoMap.contains(3)) {}
            bool motion;
        };

        struct DrawItem
        {
            MaterialState *state;
            MeshDraw draw;
            uint32_t previousModelIndex;
        };

        DrawBatch<DrawItem> batch;
        std::unordered_map<Material *, MaterialState> materials;
        GBuffer *gbuffer;
        synmer::ds::id32_t gbufferTaskNodeID;

        // A slot is read one frame after it is written. Reuse it only after that reader's fence.
        static constexpr uint32_t modelSlotCount = MAX_FRAMES_IN_FLIGHT + 1;
        uint64_t frameNumber = 0;
        DescriptorSetInfo previousModelDescriptorInfo;
        VkDescriptorSet previousModelDescriptorSets[modelSlotCount]{};
        std::unique_ptr<HostCoherentBuffer> modelBuffers[modelSlotCount];

        void initPreviousModelResources();
        glm::mat4 *ensureModelBuffer(uint32_t slot, size_t count);
        void constructFrameGraph(FrameGraph &frameGraph,
                                 std::map<std::string, synmer::ds::id32_t> &blackboard,
                                 ResourceNodeIDMap &currentResourceNodeID);
        void onTransientResourcesReady(FrameGraph &frameGraph, uint32_t currentFrame);
    };
}

#endif
