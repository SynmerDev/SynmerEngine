#include <render/gbuffer_pass.hpp>
#include <render/camera_manager.hpp>
#include <component/renderable_object.hpp>
#include <component/skeleton_animator.hpp>
#include <entt/entity/registry.hpp>
#include <algorithm>
#include <array>

namespace synmer::render
{
    GBuffer *GBuffer::instance = nullptr;

    void GBufferPass::constructFrameGraph(FrameGraph &frameGraph,
                                          std::map<std::string, synmer::ds::id32_t> &blackboard,
                                          ResourceNodeIDMap &currentResourceNodeID)
    {
        gbuffer->RegisterFrameGraphResources(frameGraph);

        synmer::ds::id32_t depthAttachmentResourceID = blackboard["depthAttachment"];

        synmer::ds::id32_t depthAfterGBufferResourceNodeID = frameGraph.AllocResourceNode("depthAfterGBuffer", depthAttachmentResourceID);
        gbufferTaskNodeID = frameGraph.AllocTaskNode("gbuffer pass", RENDER_TASK,
                                                     std::bind(&GBufferPass::Render, this,
                                                               std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4, std::placeholders::_5));
        frameGraph.AddTransientReadyCallback(std::bind(&GBufferPass::onTransientResourcesReady, this, std::placeholders::_1, std::placeholders::_2));
        hdrColorImageIndex = hdrColorManager->GetLatestImageIndex();
        auto hdrColorNodeID = frameGraph.AllocResourceNode("gbufferEmissiveHDRColor", hdrColorManager->GetResourceID(hdrColorImageIndex));
        frameGraph.AddTaskNodeResourceRef(gbufferTaskNodeID, 0, hdrColorNodeID,
                                          VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                                          VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                          VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
                                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        hdrColorManager->UpdateResourceNode(hdrColorImageIndex, hdrColorNodeID);
        for (int i = 0; i < GBUFFER_CNT; i++)
            frameGraph.AddTaskNodeResourceRef(gbufferTaskNodeID, 0, gbuffer->GetResourceNodeID(i),
                                              VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                                              VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                              VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
                                              VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

        frameGraph.AddTaskNodeResourceRef(gbufferTaskNodeID, currentResourceNodeID[depthAttachmentResourceID], depthAfterGBufferResourceNodeID,
                                          VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                                          VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                                          VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
                                          VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

        currentResourceNodeID[depthAttachmentResourceID] = depthAfterGBufferResourceNodeID;
        for (uint32_t i = 0; i < GBUFFER_CNT; ++i)
            currentResourceNodeID[gbuffer->GetResourceID(i)] = gbuffer->GetResourceNodeID(i);
    }

    static const std::vector<uint32_t> noskinVertexAttributeSizes = {sizeof(synmer::render::Vertex::pos), sizeof(synmer::render::Vertex::normal),
                                                                     sizeof(synmer::render::Vertex::tangent), sizeof(synmer::render::Vertex::texCoord)};
    static const std::vector<uint32_t> skinVertexAttributeSizes = {
        sizeof(synmer::render::SkinVertex::pos),
        sizeof(synmer::render::SkinVertex::normal),
        sizeof(synmer::render::SkinVertex::tangent),
        sizeof(synmer::render::SkinVertex::texCoord),
        sizeof(synmer::render::SkinVertex::weights),
        sizeof(synmer::render::SkinVertex::jointIDs),
    };

    GBufferPass::MaterialState &GBufferPass::getMaterial(const std::shared_ptr<Material> &material, bool isSkin)
    {
        auto &cache = isSkin ? skinMaterials : materials;
        auto [it, inserted] = cache.try_emplace(material.get(), material);
        auto &state = it->second;
        if (!inserted)
            return state;

        VkPipelineRenderingCreateInfo pipelineRenderingCreateInfo{};
        pipelineRenderingCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        pipelineRenderingCreateInfo.pNext = nullptr;
        std::array<VkFormat, GBUFFER_CNT + 1> colorFormats;
        std::copy_n(gbufferFormats, GBUFFER_CNT, colorFormats.begin());
        colorFormats[GBUFFER_CNT] = HDRColorManager::HDR_COLOR_FORMAT;
        pipelineRenderingCreateInfo.colorAttachmentCount = static_cast<uint32_t>(colorFormats.size());
        pipelineRenderingCreateInfo.pColorAttachmentFormats = colorFormats.data();
        pipelineRenderingCreateInfo.depthAttachmentFormat = context->depthFormat;

        VkPipelineDepthStencilStateCreateInfo depthStencil{};
        depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencil.depthTestEnable = VK_TRUE;
        depthStencil.depthWriteEnable = VK_TRUE;
        depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
        depthStencil.depthBoundsTestEnable = VK_FALSE;
        depthStencil.minDepthBounds = 0.0f; // Optional
        depthStencil.maxDepthBounds = 1.0f; // Optional
        depthStencil.stencilTestEnable = VK_FALSE;
        depthStencil.front = {}; // Optional
        depthStencil.back = {};  // Optional

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.pNext = &pipelineRenderingCreateInfo;
        pipelineInfo.pDepthStencilState = &depthStencil;

        state.pipeline = std::make_unique<GraphicsPipeline>(material->shader, isSkin ? skinVertexAttributeSizes : noskinVertexAttributeSizes,
                                                            VK_VERTEX_INPUT_RATE_VERTEX, pipelineInfo);
        return state;
    }

    namespace
    {
        template <typename Component>
        struct MotionHistory
        {
            uint64_t frame = 0;
            synmer::common::AssetHandle mesh = 0;
            uint32_t lod = 0;
            uint32_t index = 0;
        };

        template <typename Component>
        void removeHistory(entt::registry &registry, entt::entity entity)
        {
            registry.remove<MotionHistory<Component>>(entity);
        }

        template <typename Component>
        void bindHistory(entt::registry &registry)
        {
            registry.storage<MotionHistory<Component>>();
            registry.on_destroy<Component>().template connect<&removeHistory<Component>>();
        }
    }

    void GBufferPass::BindMotionHistory(entt::registry &registry)
    {
        bindHistory<synmer::component::RenderableObject>(registry);
        bindHistory<synmer::component::SkeletonAnimator>(registry);
    }

    void GBufferPass::Prepare(entt::registry &registry, uint32_t currentFrame, bool taaEnabled)
    {
        batch.Clear();
        const Frustum frustum(CameraManager::GetInstance()->GetRenderViewProjection());
        uint32_t modelCount = 1; // Slot zero marks invalid history.
        const auto collect = [&]<typename Component>(entt::entity entity, Component &object, MeshDraw draw)
        {
            auto &state = getMaterial(object.material, draw.skeleton != VK_NULL_HANDLE);
            uint32_t previous = 0;
            if (taaEnabled && state.motion)
            {
                auto &history = registry.get_or_emplace<MotionHistory<Component>>(entity);
                if (history.frame == frameNumber && history.mesh == draw.mesh->handle && history.lod == draw.lod)
                    previous = history.index;
                history = {frameNumber + 1, draw.mesh->handle, draw.lod, modelCount++};
            }
            batch.Add({&state, draw, previous});
            return previous;
        };

        for (auto [entity, object] : registry.view<synmer::component::RenderableObject>().each())
        {
            if (object.material->renderMode != MaterialRenderMode::BLEND_MODE && object.IsVisible(frustum))
                collect(entity, object, {object.mesh.get(), &object.modelMatrix, object.selectedLod, VK_NULL_HANDLE, object.textureIndices});
        }

        for (auto [entity, animator] : registry.view<synmer::component::SkeletonAnimator>().each())
        {
            const auto previous = collect(entity, animator, {animator.mesh.get(), &animator.modelMatrix, 0, animator.GetDescriptorSet(currentFrame)});
            animator.Upload(currentFrame, previous != 0);
        }

        if (taaEnabled)
        {
            const uint32_t slot = static_cast<uint32_t>(++frameNumber % modelSlotCount);
            auto *models = ensureModelBuffer(slot, modelCount);
            // Indices refer to collection order and survive independent draw sorting.
            for (size_t i = 0, index = 1; i < batch.Size(); ++i)
                if (batch[i].state->motion)
                    models[index++] = *batch[i].draw.model;
            SYNMER_VK_CHECK(vmaFlushAllocation(RenderEnvironment::GetInstance()->vmaAllocator,
                                               modelBuffers[slot]->vmaAllocation, 0, modelCount * sizeof(glm::mat4)),
                            "Cannot flush model history")
        }
        batch.Sort(ByMaterialAndMesh{});
    }

    void GBufferPass::Render(TaskNode &node, FrameGraph &frameGraph, VkCommandBuffer commandBuffer, uint32_t currentFrame, uint32_t imageIndex)
    {
        VkRenderingAttachmentInfo colorAttachmentInfos[GBUFFER_CNT + 1] = {};

        for (int i = 0; i < GBUFFER_CNT; ++i)
        {
            VkRenderingAttachmentInfo &colorAttachmentInfo = colorAttachmentInfos[i];
            colorAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            colorAttachmentInfo.pNext = nullptr;
            colorAttachmentInfo.imageView = gbuffer->imageViews[i][currentFrame];
            colorAttachmentInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            colorAttachmentInfo.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            colorAttachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            colorAttachmentInfo.clearValue.color = {{0.0f, 0.0f, 0.0f, i == GBUFFER_MOTION ? 0.0f : 1.0f}};
            colorAttachmentInfo.resolveMode = VK_RESOLVE_MODE_NONE;
        }

        auto &hdrAttachment = colorAttachmentInfos[GBUFFER_CNT];
        hdrAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        hdrAttachment.imageView = hdrColorManager->GetImageView(hdrColorImageIndex, currentFrame);
        hdrAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        hdrAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        hdrAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        hdrAttachment.clearValue.color = {{0.0f, 0.0f, 0.0f, 1.0f}};

        VkRenderingAttachmentInfo depthAttachmentInfo{};
        depthAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        depthAttachmentInfo.pNext = nullptr;
        depthAttachmentInfo.imageView = context->depthImageViews[currentFrame];
        depthAttachmentInfo.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        depthAttachmentInfo.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depthAttachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        depthAttachmentInfo.clearValue.depthStencil = {1.0f, 0};
        depthAttachmentInfo.resolveMode = VK_RESOLVE_MODE_NONE;

        VkRenderingInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.pNext = nullptr;
        renderingInfo.renderArea = {{0, 0}, {context->width, context->height}};
        renderingInfo.layerCount = 1;
        renderingInfo.colorAttachmentCount = GBUFFER_CNT + 1;
        renderingInfo.pColorAttachments = colorAttachmentInfos;
        renderingInfo.pDepthAttachment = &depthAttachmentInfo;

        vkCmdBeginRendering(commandBuffer, &renderingInfo);

        const VkViewport viewport{0, 0, static_cast<float>(context->width), static_cast<float>(context->height), 0, 1};
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
        vkCmdSetScissor(commandBuffer, 0, 1, &renderingInfo.renderArea);

        DrawSubmitter submitter(commandBuffer);
        const auto previousSlot = frameNumber == 0 ? 0 : (frameNumber - 1) % modelSlotCount;
        auto bind = [&](MaterialState &state)
        {
            submitter.BindMaterial(state, globalDescriptorSets[currentFrame]);
            if (state.motion)
                submitter.BindSet(3, previousModelDescriptorSets[previousSlot]);
        };
        auto draw = [&](const DrawItem &item)
        {
            if (item.state->motion)
                submitter.Push(GBUFFER_PREVIOUS_MODEL_INDEX_OFFSET, item.previousModelIndex);
            submitter.DrawMesh(item.draw, item.state->textures ? 2 : 1);
        };
        submitter.Submit(batch, bind, draw);
        vkCmdEndRendering(commandBuffer);
    }

    void GBufferPass::initPreviousModelResources()
    {
        VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_ALL, nullptr};
        VkDescriptorSetLayoutCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        info.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
        info.bindingCount = 1;
        info.pBindings = &binding;
        SYNMER_VK_CHECK(vkCreateDescriptorSetLayout(globalLogicalDevice, &info, nullptr, &previousModelDescriptorInfo.layout),
                        "Failed to create GBuffer previous model descriptor layout!")
        previousModelDescriptorInfo.AddCnt(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1);
        ensureModelBuffer(0, 1);
        SYNMER_VK_CHECK(vmaFlushAllocation(RenderEnvironment::GetInstance()->vmaAllocator,
                                           modelBuffers[0]->vmaAllocation, 0, sizeof(glm::mat4)),
                        "Cannot flush initial model history")
    }

    glm::mat4 *GBufferPass::ensureModelBuffer(uint32_t slot, size_t count)
    {
        auto &buffer = modelBuffers[slot];
        const size_t requiredSize = count * sizeof(glm::mat4);
        if (!buffer || buffer->bufferSize < requiredSize)
        {
            const size_t capacity = buffer ? std::max(requiredSize, buffer->bufferSize * 2) : requiredSize;
            buffer = std::make_unique<HostCoherentBuffer>(capacity, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
            // Index zero produces invalid clip coordinates for new draws and disabled TAA.
            static_cast<glm::mat4 *>(buffer->data)[0] = glm::mat4(0.0f);
            auto &set = previousModelDescriptorSets[slot];
            if (!set)
                set = VulkanResourceManager::AllocateDescriptorSet(previousModelDescriptorInfo);
            auto bufferInfo = buffer->GetDescriptorBufferInfo();
            VkWriteDescriptorSet write{};
            ConstructDescriptorSetWrite(write, set, 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &bufferInfo);
            vkUpdateDescriptorSets(globalLogicalDevice, 1, &write, 0, nullptr);
        }
        return static_cast<glm::mat4 *>(buffer->data);
    }

    void GBufferPass::OnWindowResize(FrameGraph &frameGraph, RenderContext *ctx)
    {
        gbuffer->Recreate(ctx->width, ctx->height);
        for (int i = 0; i < GBUFFER_CNT; ++i)
            frameGraph.SetTransientImageCreateInfo(gbuffer->GetResourceID(i), gbuffer->CreateImageInfo(i));
    }

    void GBufferPass::onTransientResourcesReady(FrameGraph &frameGraph, uint32_t currentFrame)
    {
        gbuffer->CreateImageViews(frameGraph, currentFrame);
    }
}
