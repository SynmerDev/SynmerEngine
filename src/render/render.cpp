#include <render/render.hpp>
#include <component/camera.hpp>
#include <component/skeleton_animator.hpp>
#include <entt/entity/registry.hpp>
#include <logger.hpp>
#include <algorithm>

namespace synmer::render
{
    namespace
    {
        const CameraInfo defaultCamera(0.1f, 1000.0f, glm::radians(60.0f), 1.0f,
                                       glm::mat4(1.0f), glm::mat4(1.0f), glm::vec3(0.0f));
    }

    Renderer *Renderer::instance;

    Renderer::Renderer() : hostCameraInfo(defaultCamera) {}

    void Renderer::BindRegistry(entt::registry *registry)
    {
        instance->registry = registry;
        instance->currentCamera = entt::null;
        instance->cameraOverride = nullptr;
    }

    entt::entity Renderer::GetCurrentCamera()
    {
        if (!instance->registry)
            return entt::null;
        auto cameras = instance->registry->view<synmer::component::Camera>();
        if (!cameras.contains(instance->currentCamera))
        {
            const auto next = cameras.back();
            if (next != instance->currentCamera)
            {
                instance->currentCamera = next;
                if (!instance->cameraOverride)
                    ResetTemporalHistory();
            }
        }
        return instance->currentCamera;
    }

    void Renderer::SetCurrentCamera(entt::entity entity)
    {
        if (entity == instance->currentCamera || !instance->registry || !instance->registry->all_of<synmer::component::Camera>(entity))
            return;
        instance->currentCamera = entity;
        if (!instance->cameraOverride)
            ResetTemporalHistory();
    }

    void Renderer::SetCameraOverride(const CameraInfo *camera)
    {
        if (instance->cameraOverride == camera)
            return;
        instance->cameraOverride = camera;
        ResetTemporalHistory();
    }

    const CameraInfo &Renderer::GetCameraInfo()
    {
        const CameraInfo *info = instance->cameraOverride;
        if (!info)
        {
            auto entity = GetCurrentCamera();
            info = entity == entt::null ? &defaultCamera : &instance->registry->get<synmer::component::Camera>(entity).cameraInfo;
        }

        if (instance->hostCameraInfo != *info)
        {
            instance->hostCameraInfo = *info;
            instance->cameraInfoUpdateCnt = MAX_FRAMES_IN_FLIGHT;
        }
        return instance->hostCameraInfo;
    }

    CameraInfo Renderer::GetLogicalCameraInfo()
    {
        if (instance->cameraOverride)
            return *instance->cameraOverride;
        const auto entity = GetCurrentCamera();
        if (entity == entt::null)
            return defaultCamera;
        const auto &[camera, transform] = instance->registry->get<synmer::component::Camera, synmer::common::Transform>(entity);
        return camera.GetLogicalCameraInfo(transform);
    }

    void Renderer::Reset()
    {
        WaitIdle();
        instance->currentCamera = entt::null;
        instance->cameraOverride = nullptr;
        for (auto &pass : instance->subPasses)
            pass->Reset();
        instance->lightManager->Reset();
        instance->quadManager.Reset();
        // Keep frame-graph synchronization counters and the swapchain intact.
        instance->hostCameraInfo = defaultCamera;
        instance->cameraInfoUpdateCnt = MAX_FRAMES_IN_FLIGHT;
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
        if (instance->registry)
            for (auto [entity, camera] : instance->registry->view<synmer::component::Camera>().each())
                camera.UpdateProjection(ctx->width, ctx->height);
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

    void Renderer::render()
    {
        uint32_t imageIndex = context->AcquireNextImage(currentFrame);

        frameGraph->Sync(currentFrame);
#ifdef SYNMER_ENABLE_FRAME_GRAPH_PROFILING
        frameGraph->LogProfile(currentFrame);
#endif

        for (auto [entity, animator] : registry->view<synmer::component::SkeletonAnimator>().each())
            animator.Upload(currentFrame);

        const auto &camera = GetCameraInfo();
        bool cameraUpdated = cameraInfoUpdateCnt > 0;
        if (cameraUpdated)
        {
            SYNMER_LOG_DEBUG("CAM INFO UPD {}", cameraInfoUpdateCnt)
            --cameraInfoUpdateCnt;
        }

        if (auto it = subPassMap.find(GBUFFER_PASS); it != subPassMap.end())
            static_cast<GBufferPass *>(subPasses[it->second].get())->UpdateLods(camera);
        if (auto *pass = GetTransparentPass())
            pass->UpdateLods(camera);
        if (auto *pass = GetShadowPass())
            pass->UpdateLods(camera);

        auto *taaPass = getTAAPass();
        renderCameraInfo = taaPass ? taaPass->PrepareCamera(camera) : camera;
        if (taaPass || cameraUpdated)
            camInfoBuffers[currentFrame].ToBuffer(0, &renderCameraInfo, sizeof(CameraInfo));

        lightManager->Update(currentFrame, cameraUpdated);
        skyboxManager->Update(camera.viewPos.y);
        quadManager.Sync(currentFrame);

        frameGraph->PrepareForExecute(currentFrame);

        frameGraph->Execute(currentFrame, imageIndex);
        context->Present(currentFrame, imageIndex);
    }

    void Renderer::Update()
    {
        render();
        currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
    }
}
