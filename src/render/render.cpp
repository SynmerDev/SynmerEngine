#include <render/render.hpp>
#include <component/renderable_object.hpp>
#include <entt/entity/registry.hpp>
#include <logger.hpp>

namespace synmer::render
{
    Renderer *Renderer::instance;

    void Renderer::Reset()
    {
        WaitIdle();
        CameraManager::Reset();
        for (auto &pass : instance->subPasses)
            pass->Reset();
        instance->lightManager->Reset();
        instance->quadManager.Reset();
    }

    void Renderer::initDescriptorSet()
    {
        std::vector<VkDescriptorSetLayoutBinding> bindingInfos;
        VkDescriptorSetLayoutBinding camInfoLayoutBinding{};
        camInfoLayoutBinding.binding = 0;
        camInfoLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        camInfoLayoutBinding.descriptorCount = 1;
        camInfoLayoutBinding.stageFlags = VK_SHADER_STAGE_ALL;
        bindingInfos.push_back(camInfoLayoutBinding);
        // nolight
        globalDescriptorSetInfos[GLOBAL_DESCRIPTOR_SET_NO_LIGHT].AddCnt(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1);
        VkDescriptorSetLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layoutInfo.bindingCount = 1;
        layoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
        layoutInfo.pBindings = bindingInfos.data();
        SYNMER_VK_CHECK(vkCreateDescriptorSetLayout(globalLogicalDevice, &layoutInfo,
                                                    nullptr, &(globalDescriptorSetInfos[GLOBAL_DESCRIPTOR_SET_NO_LIGHT].layout)),
                        "Cannot create global descriptor set layout")

        // light
        globalDescriptorSetInfos[GLOBAL_DESCRIPTOR_SET_LIGHT].AddCnt(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1);
        lightManager->GetBindingInfos(bindingInfos, globalDescriptorSetInfos[GLOBAL_DESCRIPTOR_SET_LIGHT]);
        layoutInfo.bindingCount = bindingInfos.size();
        layoutInfo.pBindings = bindingInfos.data();
        SYNMER_VK_CHECK(vkCreateDescriptorSetLayout(globalLogicalDevice, &layoutInfo,
                                                    nullptr, &(globalDescriptorSetInfos[GLOBAL_DESCRIPTOR_SET_LIGHT].layout)),
                        "Cannot create global descriptor set layout")

        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i)
        {
            globalDescriptorSets[GLOBAL_DESCRIPTOR_SET_NO_LIGHT][i] = VulkanResourceManager::AllocateDescriptorSet(globalDescriptorSetInfos[GLOBAL_DESCRIPTOR_SET_NO_LIGHT]);
            globalDescriptorSets[GLOBAL_DESCRIPTOR_SET_LIGHT][i] = VulkanResourceManager::AllocateDescriptorSet(globalDescriptorSetInfos[GLOBAL_DESCRIPTOR_SET_LIGHT]);
        }

        // write descriptor set
        VkDescriptorBufferInfo camBufferInfos[MAX_FRAMES_IN_FLIGHT] = {camInfoBuffers[0].GetDescriptorBufferInfo(), camInfoBuffers[1].GetDescriptorBufferInfo()};
        VkWriteDescriptorSet noLightDescriptorWrite{};
        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i)
        {
            ConstructDescriptorSetWrite(noLightDescriptorWrite, globalDescriptorSets[GLOBAL_DESCRIPTOR_SET_NO_LIGHT][i], 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, &camBufferInfos[i]);
            vkUpdateDescriptorSets(globalLogicalDevice, 1, &noLightDescriptorWrite, 0, nullptr);
        }

        std::vector<VkWriteDescriptorSet> lightDescriptorWrites(1, VkWriteDescriptorSet{});
        std::vector<VkDescriptorBufferInfo> lightBufferInfos;

        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i)
        {
            ConstructDescriptorSetWrite(lightDescriptorWrites[0], globalDescriptorSets[GLOBAL_DESCRIPTOR_SET_LIGHT][i], 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, &camBufferInfos[i]);
            lightManager->GetDescriptorSetWrites(i, lightDescriptorWrites, globalDescriptorSets[GLOBAL_DESCRIPTOR_SET_LIGHT][i], lightBufferInfos);
            vkUpdateDescriptorSets(globalLogicalDevice, lightDescriptorWrites.size(), lightDescriptorWrites.data(), 0, nullptr);
            lightDescriptorWrites.resize(1);
            lightBufferInfos.clear();
        }
        lightManager->SetGlobalDescriptorSets(globalDescriptorSets[GLOBAL_DESCRIPTOR_SET_LIGHT]);
    }

    void Renderer::constructFrameGraph(std::map<std::string, synmer::ds::id32_t> &blackboard,
                                       ResourceNodeIDMap &currentResourceNodeID)
    {
        instance->frameGraph = std::make_unique<FrameGraph>(MAX_FRAMES_IN_FLIGHT, context);
        colorAttachmentResourceID = frameGraph->AddPermanentImageResource("colorAttachment", true, context->colorImages.data(), VK_IMAGE_ASPECT_COLOR_BIT, true,
                                                                          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_IMAGE_LAYOUT_UNDEFINED, context->outColorLayout);
        depthAttachmentResourceID = frameGraph->AddPermanentImageResource("depthAttachment", true, context->depthImages, VK_IMAGE_ASPECT_DEPTH_BIT, false,
                                                                          VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, std::nullopt, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

        frameGraph->AddTargetResource(colorAttachmentResourceID);
        frameGraph->AddTargetResource(depthAttachmentResourceID);

        blackboard["colorAttachment"] = colorAttachmentResourceID;
        blackboard["depthAttachment"] = depthAttachmentResourceID;

        synmer::ds::id32_t oriColorResourceNodeID = frameGraph->AllocResourceNode("oriColor", colorAttachmentResourceID);
        synmer::ds::id32_t oriDepthResourceNodeID = frameGraph->AllocResourceNode("oriDepth", depthAttachmentResourceID);

        currentResourceNodeID[colorAttachmentResourceID] = oriColorResourceNodeID;
        currentResourceNodeID[depthAttachmentResourceID] = oriDepthResourceNodeID;
        hdrColorManager = std::make_unique<HDRColorManager>(context);
        hdrColorManager->ConstructFrameGraph(*frameGraph, blackboard, currentResourceNodeID);
    }

    void Renderer::cleanup() {}

    void Renderer::OnWindowResize(void *, RenderContext *ctx)
    {
        instance->recreate(ctx);
        for (auto &subpass : instance->subPasses)
            subpass->OnWindowResize(*instance->frameGraph, ctx);
        instance->frameGraph->MarkNeedRecompile();
        CameraManager::GetInstance()->OnWindowResize(ctx->width, ctx->height);
    }

    void Renderer::recreate(RenderContext *ctx)
    {
        context = ctx;
        ((ImageResource *)frameGraph->resources[colorAttachmentResourceID].get())->images = context->colorImages;
        for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i)
        {
            ((ImageResource *)frameGraph->resources[depthAttachmentResourceID].get())->images[i] = context->depthImages[i];
        }

        hdrColorManager->OnWindowResize(*frameGraph, context);
    }

    void Renderer::updateLods(entt::registry &registry, const glm::mat4 &viewProjection)
    {
        for (auto [entity, object] : registry.view<synmer::component::RenderableObject>().each())
            object.selectedLod = object.mesh->SelectLod(viewProjection, object.modelMatrix, object.selectedLod);
    }

    void Renderer::Update(entt::registry &registry)
    {
        uint32_t imageIndex = context->AcquireNextImage(currentFrame);

        frameGraph->Sync(currentFrame);
#ifdef SYNMER_ENABLE_FRAME_GRAPH_PROFILING
        frameGraph->LogProfile(currentFrame);
#endif

        auto *taa = getTAAPass();
        const auto &camera = CameraManager::GetInstance()->PrepareFrame(camInfoBuffers[currentFrame], taa);
        lightManager->Update(currentFrame);
        updateLods(registry, camera.GetViewProjection());

        // GBuffer uploads the current skinning palette used by the shadow pass.
        if (auto it = subPassMap.find(GBUFFER_PASS); it != subPassMap.end())
            static_cast<GBufferPass *>(subPasses[it->second].get())->Prepare(registry, currentFrame, taa != nullptr);
        if (auto *pass = GetShadowPass())
            pass->Prepare(registry, currentFrame);
        if (auto *pass = GetTransparentPass())
            pass->Prepare(registry);
        if (auto it = subPassMap.find(DECAL_PASS); it != subPassMap.end())
            static_cast<DecalPass *>(subPasses[it->second].get())->Prepare(registry);

        skyboxManager->Update(camera.viewPos.y);
        quadManager.Sync(currentFrame);

        frameGraph->PrepareForExecute(currentFrame);

        frameGraph->Execute(currentFrame, imageIndex);
        context->Present(currentFrame, imageIndex);
        currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
    }
}
