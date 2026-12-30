#include <render/decal_pass.hpp>
#include <render/camera_manager.hpp>
#include <component/decal.hpp>
#include <entt/entity/registry.hpp>

namespace synmer::render
{
    DecalPass::~DecalPass()
    {
        for (auto set : depthDescriptorSets)
            VulkanResourceManager::FreeDescriptorSet(set);
    }

    synmer::common::Result<void> DecalPass::ValidateMaterial(const Material &material)
    {
        if (material.pipeline->pass != DECAL_PASS)
            return std::unexpected("decal material requires a decal pipeline");
        const auto &shader = material.pipeline->GetShader();
        const auto constants = shader.pushConstantRangeMap.begin();
        if (shader.pushConstantRangeMap.size() != 1 || constants->second.offset != 0 || constants->second.size != 96)
            return std::unexpected("decal material requires a 96-byte decal push constant block");
        if (shader.bindingInfoMap.size() != 3)
            return std::unexpected("decal shader requires camera, depth and material descriptor sets");
        for (uint32_t set = 0; set < 3; ++set)
        {
            const auto it = shader.bindingInfoMap.find(set);
            const uint32_t count = set == 2 ? 2 : 1;
            if (it == shader.bindingInfoMap.end() || it->second.size() != count)
                return std::unexpected("invalid decal descriptor set");
            for (uint32_t binding = 0; binding < count; ++binding)
            {
                const auto &info = it->second[binding];
                if (info.binding != binding || info.descriptorCount != 1 ||
                    info.descriptorType != (set == 0 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER))
                    return std::unexpected("invalid decal descriptor binding");
            }
        }
        if (material.textures.size() != 2 || !material.textureBindingInfos || material.textureBindingInfos->size() != 2)
            return std::unexpected("decal material requires base color and metallic/roughness textures");
        for (uint32_t i = 0; i < 2; ++i)
        {
            const auto &binding = (*material.textureBindingInfos)[i];
            if (binding.binding != i || binding.offset != 0 || binding.cnt != 1)
                return std::unexpected("decal textures must bind individually at bindings 0 and 1");
        }
        if (material.pushConstantInfos)
            for (const auto &info : *material.pushConstantInfos)
                if (info.size == 0 || (info.offset % 4) != 0 || (info.size % 4) != 0 ||
                    info.offset < 64 || info.offset > 96 || info.size > 96 - info.offset)
                    return std::unexpected("decal material constants must lie within bytes 64..95");
        return {};
    }

    void DecalPass::Init(int subpassID, FrameGraph &graph,
                         std::map<std::string, synmer::ds::id32_t> &blackboard, ResourceNodeIDMap &current)
    {
        RenderPassBase::Init(subpassID, graph, blackboard, current);
        gbuffer = GBuffer::GetInstance();
        auto shader = synmer::common::AssetManager::LoadVertFragShader(synmer::common::BUILTIN_VFSHADER_DECAL_ID);
        SYNMER_FATAL_IF(!shader, "{}", shader.error())
        for (auto &set : depthDescriptorSets)
            set = (*shader)->CreateDescriptorSet(1);
        const auto task = graph.AllocTaskNode("decal", RENDER_TASK,
                                              std::bind(&DecalPass::Render, this, std::placeholders::_1, std::placeholders::_2,
                                                        std::placeholders::_3, std::placeholders::_4, std::placeholders::_5));
        for (uint32_t index : {0u, 2u})
        {
            const auto resource = gbuffer->GetResourceID(index);
            const auto output = graph.AllocResourceNode("decalGBuffer" + std::to_string(index), resource);
            graph.AddTaskNodeResourceRef(task, current.at(resource), output,
                                         VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                                         VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                         VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_STORE, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            current[resource] = output;
        }
        graph.AddTaskNodeResourceRef(task, current.at(blackboard.at("depthAttachment")), 0,
                                     VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                     VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        graph.AddTransientReadyCallback(std::bind(&DecalPass::onTransientResourcesReady, this,
                                                  std::placeholders::_1, std::placeholders::_2));
    }

    void DecalPass::Reset()
    {
        batch.Clear();
        materials.clear();
    }

    void DecalPass::SetPipelineDefaults(PipelineConfig &config, const RenderContext &)
    {
        config.colorFormats = {gbufferFormats[0], gbufferFormats[2]};
        config.cullMode = VK_CULL_MODE_NONE;
        config.blendMode = BlendMode::ALPHA_RGB;
    }

    void DecalPass::updateDepthDescriptor(uint32_t frame)
    {
        VkDescriptorImageInfo image = getDepthDescriptor(frame);
        VkWriteDescriptorSet write{};
        ConstructDescriptorSetWrite(write, depthDescriptorSets[frame], 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &image);
        vkUpdateDescriptorSets(globalLogicalDevice, 1, &write, 0, nullptr);
    }

    void DecalPass::onTransientResourcesReady(FrameGraph &, uint32_t frame)
    {
        updateDepthDescriptor(frame);
    }

    VkRect2D DecalPass::projectionScissor(const glm::mat4 &matrix) const
    {
        glm::vec2 minimum(1.0f), maximum(-1.0f);
        for (uint32_t corner = 0; corner < 8; ++corner)
        {
            const glm::vec4 clip = matrix * glm::vec4(
                                                (corner & 1) ? 0.5f : -0.5f, (corner & 2) ? 0.5f : -0.5f,
                                                (corner & 4) ? 0.5f : -0.5f, 1.0f);
            if (clip.w <= 0.0f || clip.z <= 0.0f)
                return {{0, 0}, {context->width, context->height}};
            minimum = glm::min(minimum, glm::vec2(clip) / clip.w);
            maximum = glm::max(maximum, glm::vec2(clip) / clip.w);
        }
        const glm::vec2 extent(context->width, context->height);
        const glm::ivec2 lo = glm::floor((glm::clamp(minimum, -1.0f, 1.0f) * 0.5f + 0.5f) * extent);
        const glm::ivec2 hi = glm::ceil((glm::clamp(maximum, -1.0f, 1.0f) * 0.5f + 0.5f) * extent);
        return {{lo.x, lo.y}, {static_cast<uint32_t>(hi.x - lo.x), static_cast<uint32_t>(hi.y - lo.y)}};
    }

    void DecalPass::Prepare(entt::registry &registry)
    {
        batch.Clear();
        const auto &viewProjection = CameraManager::GetInstance()->GetRenderViewProjection();
        const Frustum frustum(viewProjection);
        const AABB bounds{glm::vec3(-0.5f), glm::vec3(0.5f)};
        for (auto [entity, decal] : registry.view<synmer::component::Decal>().each())
        {
            if (!decal.GetMaterial() || !decal.visible || !frustum.Intersects(bounds, decal.model))
                continue;
            const VkRect2D scissor = projectionScissor(viewProjection * decal.model);
            if (scissor.extent.width && scissor.extent.height)
            {
                const auto &material = decal.GetMaterial();
                auto &state = materials.try_emplace(material.get(), material, 2).first->second;
                batch.Add({&state, &decal.worldToDecal, scissor, decal.order});
            }
        }
        batch.Sort([](const DrawItem &a, const DrawItem &b)
                   { return a.order < b.order; });
    }

    void DecalPass::Render(TaskNode &, FrameGraph &, VkCommandBuffer commandBuffer, uint32_t frame, uint32_t)
    {
        if (!batch.Size())
            return;
        VkRenderingAttachmentInfo attachments[2]{};
        for (uint32_t i = 0; i < 2; ++i)
        {
            attachments[i].sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            attachments[i].imageView = gbuffer->imageViews[i * 2][frame];
            attachments[i].imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachments[i].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
            attachments[i].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        }
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, {context->width, context->height}};
        rendering.layerCount = 1;
        rendering.colorAttachmentCount = 2;
        rendering.pColorAttachments = attachments;
        vkCmdBeginRendering(commandBuffer, &rendering);
        const VkViewport viewport{0, 0, static_cast<float>(context->width), static_cast<float>(context->height), 0, 1};
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
        DrawSubmitter submitter(commandBuffer);
        auto bind = [&](MeshMaterial &state)
        {
            const VkPipelineLayout layout = state.material->pipeline->GetPipelineLayout();
            const VkDescriptorSet sets[] = {globalDescriptorSets[frame], depthDescriptorSets[frame], state.textures};
            vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 3, sets, 0, nullptr);
            submitter.Push(64, glm::vec4(1.0f));
            submitter.Push(80, glm::vec4(0, 1, 0, 0));
            state.material->SetPushConstants(commandBuffer, layout);
        };
        auto draw = [&](const DrawItem &item)
        {
            submitter.Push(0, *item.worldToDecal);
            vkCmdSetScissor(commandBuffer, 0, 1, &item.scissor);
            vkCmdDraw(commandBuffer, 3, 1, 0, 0);
        };
        submitter.Submit(batch, bind, draw);
        vkCmdEndRendering(commandBuffer);
    }
}
