#include <render/shadow_pass.hpp>
#include <component/renderable_object.hpp>
#include <component/skeleton_animator.hpp>
#include <entt/entity/registry.hpp>

namespace synmer::render
{
    void ShadowPass::Init(int subpassID,
                          FrameGraph &frameGraph,
                          std::map<std::string, synmer::ds::id32_t> &blackboard,
                          ResourceNodeIDMap &currentResourceNodeID)
    {
        RenderPassBase::Init(subpassID, frameGraph, blackboard, currentResourceNodeID);

        auto rigidResult = synmer::common::AssetManager::LoadPipelineUnique(synmer::common::BUILTIN_PIPELINE_SHADOW_ID);
        SYNMER_FATAL_IF(!rigidResult, "{}", rigidResult.error())
        rigid.pipeline = std::move(*rigidResult);
        auto skinnedResult = synmer::common::AssetManager::LoadPipelineUnique(synmer::common::BUILTIN_PIPELINE_SHADOW_SKIN_ID);
        SYNMER_FATAL_IF(!skinnedResult, "{}", skinnedResult.error())
        skinned.pipeline = std::move(*skinnedResult);
        constructFrameGraph(frameGraph, blackboard, currentResourceNodeID);
    }

    void ShadowPass::constructFrameGraph(FrameGraph &frameGraph,
                                         std::map<std::string, synmer::ds::id32_t> &blackboard,
                                         ResourceNodeIDMap &currentResourceNodeID)
    {
        synmer::ds::id32_t shadowMapResourceID = shadowManager->GetDirectionalShadowMapResourceID();
        synmer::ds::id32_t shadowMapOutResourceNodeID = shadowManager->GetDirectionalShadowMapResourceNodeID();
        blackboard["directionalShadowMap0"] = shadowMapResourceID;

        shadowTaskNodeID = frameGraph.AllocTaskNode("shadow pass", RENDER_TASK,
                                                    std::bind(&ShadowPass::Render, this,
                                                              std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4, std::placeholders::_5));

        frameGraph.AddTaskNodeResourceRef(shadowTaskNodeID, 0, shadowMapOutResourceNodeID,
                                          VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                                          VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                                          VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
                                          VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);

        currentResourceNodeID[shadowMapResourceID] = shadowMapOutResourceNodeID;

        synmer::ds::id32_t spotShadowMapResourceID = shadowManager->GetSpotShadowMapResourceID();
        synmer::ds::id32_t spotShadowMapResourceNodeID = shadowManager->GetSpotShadowMapResourceNodeID();
        blackboard["spotShadowMap"] = spotShadowMapResourceID;
        frameGraph.AddTaskNodeResourceRef(shadowTaskNodeID, 0, spotShadowMapResourceNodeID,
                                          VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                                          VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                                          VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
                                          VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
        currentResourceNodeID[spotShadowMapResourceID] = spotShadowMapResourceNodeID;

        synmer::ds::id32_t pointShadowMapResourceID = shadowManager->GetPointShadowMapResourceID();
        synmer::ds::id32_t pointShadowMapResourceNodeID = shadowManager->GetPointShadowMapResourceNodeID();
        blackboard["pointShadowMap"] = pointShadowMapResourceID;
        frameGraph.AddTaskNodeResourceRef(shadowTaskNodeID, 0, pointShadowMapResourceNodeID,
                                          VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                                          VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                                          VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
                                          VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
        currentResourceNodeID[pointShadowMapResourceID] = pointShadowMapResourceNodeID;
    }

    void ShadowPass::SetPipelineDefaults(PipelineConfig &config, const RenderContext &context)
    {
        config.SetMeshInput();
        config.depthFormat = context.depthFormat;
        config.depthTest = true;
        config.depthWrite = true;
        config.depthBiasSlopeFactor = 0.05f;
        config.dynamicFrontFace = true;
    }

    void ShadowPass::Prepare(entt::registry &registry, uint32_t currentFrame)
    {
        batch.Clear();
        bool active = shadowManager->GetDirectionalShadowInfo().lightIndex.x != INVALID_SHADOW_LIGHT_INDEX;
        for (uint32_t slot = 0; !active && slot < MAX_SPOT_LIGHT_SHADOW_CNT; ++slot)
            active = shadowManager->IsSpotShadowSlotActive(slot);
        for (uint32_t slot = 0; !active && slot < MAX_POINT_LIGHT_SHADOW_CNT; ++slot)
            active = shadowManager->IsPointShadowSlotActive(slot);
        if (!active)
            return;

        for (auto [entity, object] : registry.view<synmer::component::RenderableObject>().each())
        {
            if (!object.castsShadow || object.material->pipeline->pass == TRANSPARENT_PASS)
                continue;
            batch.Add({&rigid, {object.mesh.get(), &object.modelMatrix, object.selectedLod}, object.mesh->bounds.TransformBounds(object.modelMatrix)});
        }
        for (auto [entity, animator] : registry.view<synmer::component::SkeletonAnimator>().each())
            if (animator.castsShadow)
                batch.Add({&skinned, {animator.mesh.get(), &animator.modelMatrix, 0, animator.GetDescriptorSet(currentFrame)}, {}});
        batch.Sort(ByMaterialAndMesh{});
    }

    void ShadowPass::Render(TaskNode &, FrameGraph &, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t)
    {
        auto renderLayer = [&](VkImageView image, uint32_t size, const glm::mat4 &viewProjection, uint32_t index, uint32_t type)
        {
            const Frustum frustum(viewProjection);
            visible.Filter([&](const DrawItem &item)
                           { return !item.draw.mesh->joints.empty() || frustum.Intersects(item.worldBounds); });

            VkRenderingAttachmentInfo depth{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            depth.imageView = image;
            depth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            depth.clearValue.depthStencil = {1.0f, 0};
            VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
            rendering.renderArea = {{0, 0}, {size, size}};
            rendering.layerCount = 1;
            rendering.pDepthAttachment = &depth;

            vkCmdBeginRendering(commandBuffer, &rendering);
            const VkViewport viewport{0, 0, static_cast<float>(size), static_cast<float>(size), 0, 1};
            vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
            vkCmdSetScissor(commandBuffer, 0, 1, &rendering.renderArea);

            DrawSubmitter submitter(commandBuffer);
            auto onPipelineBound = [&](const PipelineState &)
            {
                submitter.BindSet(0, shadowManager->GetShadowPassDescriptorSet(currentFrame));
                submitter.Push(sizeof(glm::mat4), glm::uvec2(index, type));
            };
            submitter.Submit(visible, onPipelineBound, [](const PipelineState &) {}, [&](const DrawItem &item)
                             { submitter.DrawMesh(item.draw); });
            vkCmdEndRendering(commandBuffer);
        };

        vkCmdSetFrontFace(commandBuffer, VK_FRONT_FACE_COUNTER_CLOCKWISE);
        const auto &config = shadowManager->GetDirectionalConfig();
        const auto &directional = shadowManager->GetDirectionalShadowInfo();
        if (directional.lightIndex.x != INVALID_SHADOW_LIGHT_INDEX)
            for (uint32_t cascade = 0; cascade < config.cascadeCnt; ++cascade)
                renderLayer(shadowManager->GetDirectionalShadowCascadeView(currentFrame, cascade), config.mapSize,
                            directional.lightViewProj[cascade], cascade, 0);

        for (uint32_t slot = 0; slot < MAX_SPOT_LIGHT_SHADOW_CNT; ++slot)
            if (shadowManager->IsSpotShadowSlotActive(slot))
                renderLayer(shadowManager->GetSpotShadowMapLayerView(currentFrame, slot), shadowManager->GetSpotConfig().mapSize,
                            shadowManager->GetSpotShadowInfo(slot).lightViewProj, slot, 1);

        // Cube projections preserve Y, reversing the winding relative to the other shadow projections.
        vkCmdSetFrontFace(commandBuffer, VK_FRONT_FACE_CLOCKWISE);
        for (uint32_t slot = 0; slot < MAX_POINT_LIGHT_SHADOW_CNT; ++slot)
        {
            if (!shadowManager->IsPointShadowSlotActive(slot))
                continue;
            for (uint32_t face = 0; face < POINT_SHADOW_FACE_CNT; ++face)
            {
                const uint32_t layer = slot * POINT_SHADOW_FACE_CNT + face;
                renderLayer(shadowManager->GetPointShadowMapLayerView(currentFrame, layer), shadowManager->GetPointConfig().mapSize,
                            shadowManager->GetPointShadowInfo(slot).lightViewProj[face], layer, 2);
            }
        }
    }
}
