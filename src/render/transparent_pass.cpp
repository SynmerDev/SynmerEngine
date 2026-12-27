#include <render/transparent_pass.hpp>
#include <render/camera_manager.hpp>
#include <asset/asset_manager.hpp>
#include <component/renderable_object.hpp>
#include <entt/entity/registry.hpp>

namespace synmer::render
{
    static const std::vector<uint32_t> transparentVertexAttributeSizes = {
        sizeof(Vertex::pos), sizeof(Vertex::normal), sizeof(Vertex::tangent), sizeof(Vertex::texCoord)};

    TransparentPass::TransparentPass(RenderContext *ctx, VkDescriptorSet *globalDescriptorSets,
                                     LightManager *lightManager, SkyboxManager *skyboxManager,
                                     ShadowManager *shadowManager, HDRColorManager *hdrColorManager)
        : RenderPassBase(TRANSPARENT_PASS, ctx, globalDescriptorSets),
          lightManager(lightManager), skyboxManager(skyboxManager), shadowManager(shadowManager),
          hdrColorManager(hdrColorManager), taskNodeID(0)
    {
    }

    TransparentPass::~TransparentPass()
    {
        for (auto set : environmentDescriptorSets)
            VulkanResourceManager::FreeDescriptorSet(set);
    }

    void TransparentPass::Init(int subpassID, FrameGraph &frameGraph,
                               std::map<std::string, synmer::ds::id32_t> &blackboard,
                               ResourceNodeIDMap &currentResourceNodeID)
    {
        RenderPassBase::Init(subpassID, frameGraph, blackboard, currentResourceNodeID);
        auto brdfLUTResult = synmer::common::AssetManager::LoadTexture2D(synmer::common::BUILTIN_TEXTURE_BRDF_LUT_ID);
        SYNMER_FATAL_IF(!brdfLUTResult, "{}", brdfLUTResult.error())
        brdfLUT = std::move(*brdfLUTResult);
        initEnvironmentDescriptorSets();
        constructFrameGraph(frameGraph, blackboard, currentResourceNodeID);
    }

    void TransparentPass::constructFrameGraph(FrameGraph &frameGraph,
                                              std::map<std::string, synmer::ds::id32_t> &blackboard,
                                              ResourceNodeIDMap &currentResourceNodeID)
    {
        hdrColorImageIndex = hdrColorManager->GetLatestImageIndex();
        const synmer::ds::id32_t outputNodeID = frameGraph.AllocResourceNode(
            "transparentOutHDRColor", hdrColorManager->GetResourceID(hdrColorImageIndex));
        taskNodeID = frameGraph.AllocTaskNode(
            "transparent", RENDER_TASK,
            std::bind(&TransparentPass::Render, this, std::placeholders::_1, std::placeholders::_2,
                      std::placeholders::_3, std::placeholders::_4, std::placeholders::_5));

        frameGraph.AddTaskNodeResourceRef(
            taskNodeID, hdrColorManager->GetResourceNodeID(hdrColorImageIndex), outputNodeID,
            VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_STORE,
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

        const synmer::ds::id32_t depthResourceID = blackboard.at("depthAttachment");
        // TODO: Separate depth preservation from FrameGraph write tracking; STORE currently
        // forces a depth output node and write synchronization for this depth-test-only pass.
        const auto depthOutput = frameGraph.AllocResourceNode("transparentOutDepth", depthResourceID);
        frameGraph.AddTaskNodeResourceRef(
            taskNodeID, currentResourceNodeID.at(depthResourceID), depthOutput,
            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
            VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_STORE,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        currentResourceNodeID[depthResourceID] = depthOutput;

        for (const char *clusterName : {"pointLightClusterBuffer", "spotLightClusterBuffer"})
        {
            const synmer::ds::id32_t resourceID = blackboard.at(clusterName);
            frameGraph.AddTaskNodeResourceRef(
                taskNodeID, currentResourceNodeID.at(resourceID), 0,
                VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE);
        }

        for (const char *lutName : {"skyIrradianceLUT", "skySpecularLUT"})
        {
            const synmer::ds::id32_t resourceID = blackboard.at(lutName);
            frameGraph.AddTaskNodeResourceRef(
                taskNodeID, currentResourceNodeID.at(resourceID), 0,
                VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }

        for (const char *shadowName : {"directionalShadowMap0", "spotShadowMap", "pointShadowMap"})
        {
            auto it = blackboard.find(shadowName);
            if (it == blackboard.end())
                continue;
            frameGraph.AddTaskNodeResourceRef(
                taskNodeID, currentResourceNodeID.at(it->second), 0,
                VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }

        hdrColorManager->UpdateResourceNode(hdrColorImageIndex, outputNodeID);
    }

    MeshMaterial &TransparentPass::getMaterial(const std::shared_ptr<Material> &material)
    {
        auto [it, inserted] = materialStates.try_emplace(material.get(), material);
        if (inserted)
            createGraphicsPipeline(it->second);
        return it->second;
    }

    void TransparentPass::createGraphicsPipeline(MeshMaterial &state)
    {
        VkPipelineRenderingCreateInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        renderingInfo.colorAttachmentCount = 1;
        static constexpr VkFormat hdrFormat = HDRColorManager::HDR_COLOR_FORMAT;
        renderingInfo.pColorAttachmentFormats = &hdrFormat;
        renderingInfo.depthAttachmentFormat = context->depthFormat;

        VkPipelineDepthStencilStateCreateInfo depthStencil{};
        depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencil.depthTestEnable = VK_TRUE;
        depthStencil.depthWriteEnable = VK_FALSE;
        depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;

        VkPipelineColorBlendAttachmentState blendAttachment{};
        blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        blendAttachment.blendEnable = VK_TRUE;
        blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.dstColorBlendFactor = state.material->blendMode == MaterialBlendMode::ADDITIVE
                                                  ? VK_BLEND_FACTOR_ONE
                                                  : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.srcColorBlendFactor =
            state.material->blendMode == MaterialBlendMode::PREMULTIPLIED_ALPHA
                ? VK_BLEND_FACTOR_ONE
                : VK_BLEND_FACTOR_SRC_ALPHA;
        blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.dstAlphaBlendFactor = state.material->blendMode == MaterialBlendMode::ADDITIVE
                                                  ? VK_BLEND_FACTOR_ONE
                                                  : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;

        VkPipelineColorBlendStateCreateInfo blendState{};
        blendState.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        blendState.attachmentCount = 1;
        blendState.pAttachments = &blendAttachment;

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.pNext = &renderingInfo;
        pipelineInfo.pDepthStencilState = &depthStencil;
        pipelineInfo.pColorBlendState = &blendState;
        state.pipeline = std::make_unique<GraphicsPipeline>(
            state.material->shader, transparentVertexAttributeSizes,
            VK_VERTEX_INPUT_RATE_VERTEX, pipelineInfo);
    }

    void TransparentPass::initEnvironmentDescriptorSets()
    {
        constexpr uint32_t bindingCount = 3;
        constexpr auto descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        VkDescriptorSetLayoutBinding bindings[bindingCount];
        for (uint32_t binding = 0; binding < bindingCount; ++binding)
            bindings[binding] = {binding, descriptorType, 1, VK_SHADER_STAGE_ALL, nullptr};
        VkDescriptorSetLayoutCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        info.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
        info.bindingCount = bindingCount;
        info.pBindings = bindings;
        SYNMER_VK_CHECK(vkCreateDescriptorSetLayout(globalLogicalDevice, &info, nullptr, &environmentDescriptorInfo.layout),
                        "Failed to create transparent environment descriptor layout!")
        environmentDescriptorInfo.AddCnt(descriptorType, bindingCount);

        for (uint32_t frame = 0; frame < MAX_FRAMES_IN_FLIGHT; ++frame)
        {
            auto &set = environmentDescriptorSets[frame];
            set = VulkanResourceManager::AllocateDescriptorSet(environmentDescriptorInfo);
            CubeMap *irradiance = skyboxManager->GetSkyIrradianceLUT(frame);
            CubeMap *specular = skyboxManager->GetSkySpecularLUT(frame);
            VkDescriptorImageInfo imageInfos[bindingCount] = {
                {irradiance->sampler, irradiance->imageView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {specular->sampler, specular->imageView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {brdfLUT->textureSampler, brdfLUT->textureImageView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
            VkWriteDescriptorSet writes[bindingCount];
            for (uint32_t binding = 0; binding < bindingCount; ++binding)
                ConstructDescriptorSetWrite(writes[binding], set, binding, descriptorType, &imageInfos[binding]);
            vkUpdateDescriptorSets(globalLogicalDevice, bindingCount, writes, 0, nullptr);
        }
    }

    void TransparentPass::Prepare(entt::registry &registry)
    {
        batch.Clear();
        auto *cameras = CameraManager::GetInstance();
        const Frustum frustum(cameras->GetRenderViewProjection());
        const auto &view = cameras->GetCameraInfo().view;
        for (auto [entity, object] : registry.view<synmer::component::RenderableObject>().each())
        {
            if (object.material->renderMode != MaterialRenderMode::BLEND_MODE || !object.IsVisible(frustum))
                continue;
            batch.Add({&getMaterial(object.material),
                       {object.mesh.get(), &object.modelMatrix, object.selectedLod, VK_NULL_HANDLE, object.textureIndices},
                       (view * object.modelMatrix[3]).z,
                       entity});
        }
        batch.Sort([](const DrawItem &a, const DrawItem &b)
                   { return a.viewDepth == b.viewDepth ? a.entity < b.entity : a.viewDepth < b.viewDepth; });
    }

    void TransparentPass::Render(TaskNode &, FrameGraph &, VkCommandBuffer commandBuffer,
                                 uint32_t currentFrame, uint32_t)
    {
        if (!batch.Size())
            return;

        VkRenderingAttachmentInfo colorAttachment{};
        colorAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        colorAttachment.imageView = hdrColorManager->GetImageView(hdrColorImageIndex, currentFrame);
        colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

        VkRenderingAttachmentInfo depthAttachment{};
        depthAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        depthAttachment.imageView = context->depthImageViews[currentFrame];
        depthAttachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        // TODO: Revisit this depth store when preservation and FrameGraph write dependencies are separated.
        depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.renderArea = {{0, 0}, {context->width, context->height}};
        renderingInfo.layerCount = 1;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pColorAttachments = &colorAttachment;
        renderingInfo.pDepthAttachment = &depthAttachment;
        vkCmdBeginRendering(commandBuffer, &renderingInfo);

        VkViewport viewport{0.0f, 0.0f, static_cast<float>(context->width),
                            static_cast<float>(context->height), 0.0f, 1.0f};
        VkRect2D scissor{{0, 0}, {context->width, context->height}};
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
        vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

        DrawSubmitter submitter(commandBuffer);
        auto bind = [&](MeshMaterial &state)
        {
            submitter.BindMaterial(state, globalDescriptorSets[currentFrame]);
            submitter.BindSet(2, shadowManager->GetDeferredLightingDescriptorSet(currentFrame));
            submitter.BindSet(3, environmentDescriptorSets[currentFrame]);
            const glm::uvec4 forwardInfo{
                lightManager->GetLightCnt(LightType::DIRECTIONAL_LIGHT),
                context->width, context->height,
                state.material->blendMode == MaterialBlendMode::PREMULTIPLIED_ALPHA ? 1u : 0u};
            submitter.Push(112, forwardInfo);
        };
        submitter.Submit(batch, bind, [&](const DrawItem &item)
                         { submitter.DrawMesh(item.draw); });
        vkCmdEndRendering(commandBuffer);
    }
}
