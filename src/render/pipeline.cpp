#include <render/pipeline.hpp>
#include <render/mesh.hpp>
#include <render/render.hpp>
#include <array>

namespace synmer::render
{
    namespace
    {
        struct PipelinePass
        {
            const char *name;
            void (*defaults)(PipelineConfig &, const RenderContext &);
        };

        constexpr auto passes = []
        {
            std::array<PipelinePass, TAA_PASS + 1> entries{};
            entries[GBUFFER_PASS] = {"gbuffer", GBufferPass::SetPipelineDefaults};
            entries[SHADOW_PASS] = {"shadow", ShadowPass::SetPipelineDefaults};
            entries[SSAO_PASS] = {"ssao", SSAOPass::SetPipelineDefaults};
            entries[DEFERRED_LIGHTING_PASS] = {"deferredLighting", DeferredLightingPass::SetPipelineDefaults};
            entries[SKYBOX_RENDERER] = {"skybox", SkyboxRenderer::SetPipelineDefaults};
            entries[ATMOSPHERE_PASS] = {"atmosphere", AtmospherePass::SetPipelineDefaults};
            entries[TRANSPARENT_PASS] = {"transparent", TransparentPass::SetPipelineDefaults};
            entries[BLOOM_PASS] = {"bloom", BloomPass::SetPipelineDefaults};
            entries[TONE_MAPPING_PASS] = {"toneMapping", ToneMappingPass::SetPipelineDefaults};
            entries[DECAL_PASS] = {"decal", DecalPass::SetPipelineDefaults};
            entries[LAYERED_2D_RENDERER] = {"layered2D", Layered2DRenderer::SetPipelineDefaults};
            entries[TAA_PASS] = {"taa", TAAPass::SetPipelineDefaults};
            return entries;
        }();
    }

    PassType ParsePipelinePass(std::string_view name)
    {
        for (size_t i = GBUFFER_PASS; i < passes.size(); ++i)
            if (passes[i].name == name)
                return static_cast<PassType>(i);
        return CUSTOM_RENDERER;
    }

    const char *GetPipelinePassName(PassType pass)
    {
        return passes[pass].name;
    }

    PipelineConfig PipelineConfig::ForPass(PassType pass, bool skinned)
    {
        PipelineConfig config;
        config.pass = pass;
        config.skinned = skinned;
        if (auto defaults = passes[pass].defaults)
            defaults(config, *Renderer::GetInstance()->context);
        return config;
    }

    void PipelineConfig::SetMeshInput()
    {
        if (skinned)
        {
            vertexStride = sizeof(SkinVertex);
            attributeOffsets = {offsetof(SkinVertex, pos), offsetof(SkinVertex, normal), offsetof(SkinVertex, tangent),
                                offsetof(SkinVertex, texCoord), offsetof(SkinVertex, weights), offsetof(SkinVertex, jointIDs)};
        }
        else
        {
            vertexStride = sizeof(Vertex);
            attributeOffsets = {offsetof(Vertex, pos), offsetof(Vertex, normal), offsetof(Vertex, tangent), offsetof(Vertex, texCoord)};
        }
    }

    static VkPipelineColorBlendAttachmentState makeBlendAttachment(BlendMode mode)
    {
        VkPipelineColorBlendAttachmentState blend{};
        const bool rgbOnly = mode == BlendMode::ALPHA_RGB || mode == BlendMode::ADDITIVE_RGB;
        blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT;
        if (!rgbOnly)
            blend.colorWriteMask |= VK_COLOR_COMPONENT_A_BIT;
        if (mode == BlendMode::DISABLED)
            return blend;

        blend.blendEnable = VK_TRUE;
        blend.colorBlendOp = VK_BLEND_OP_ADD;
        blend.alphaBlendOp = VK_BLEND_OP_ADD;
        blend.srcColorBlendFactor = mode == BlendMode::PREMULTIPLIED_ALPHA || mode == BlendMode::ADDITIVE_RGB
                                        ? VK_BLEND_FACTOR_ONE
                                        : VK_BLEND_FACTOR_SRC_ALPHA;
        blend.dstColorBlendFactor = mode == BlendMode::ADDITIVE || mode == BlendMode::ADDITIVE_RGB
                                        ? VK_BLEND_FACTOR_ONE
                                        : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend.srcAlphaBlendFactor = rgbOnly ? VK_BLEND_FACTOR_ZERO : VK_BLEND_FACTOR_ONE;
        blend.dstAlphaBlendFactor = rgbOnly ? VK_BLEND_FACTOR_ONE : blend.dstColorBlendFactor;
        return blend;
    }

    synmer::common::Result<std::unique_ptr<Pipeline>> Pipeline::Create(
        std::shared_ptr<ShaderModuleSet> shader, const PipelineConfig &config)
    {
        auto result = std::unique_ptr<Pipeline>(new Pipeline(std::move(shader), config));
        const auto &stages = result->shader->stageCreateInfos;
        if (config.isCompute)
        {
            VkComputePipelineCreateInfo info{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
            info.layout = result->GetPipelineLayout();
            info.stage = stages[0];
            const auto status = vkCreateComputePipelines(globalLogicalDevice, VK_NULL_HANDLE, 1, &info, nullptr, &result->pipeline);
            if (status != VK_SUCCESS)
                return std::unexpected("cannot create compute pipeline (VkResult " + std::to_string(status) + ")");
            return result;
        }

        const auto &vertex = result->shader->modules[0].reflectInfo;
        std::vector<VkVertexInputAttributeDescription> attributes;
        for (uint32_t i = 0; i < vertex.input_variable_count; ++i)
        {
            const auto &input = *vertex.input_variables[i];
            if (input.decoration_flags & SPV_REFLECT_DECORATION_BUILT_IN)
                continue;
            if (input.location >= config.attributeOffsets.size())
                return std::unexpected("vertex input location " + std::to_string(input.location) + " is outside the pipeline vertex layout");
            attributes.push_back({input.location, 0, static_cast<VkFormat>(input.format), config.attributeOffsets[input.location]});
        }
        VkVertexInputBindingDescription binding{0, config.vertexStride, config.vertexInputRate};
        VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        vertexInput.vertexBindingDescriptionCount = attributes.empty() ? 0 : 1;
        vertexInput.pVertexBindingDescriptions = &binding;
        vertexInput.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributes.size());
        vertexInput.pVertexAttributeDescriptions = attributes.data();

        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = config.topology;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = 1;
        viewport.scissorCount = 1;
        const VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_FRONT_FACE};
        VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamic.dynamicStateCount = config.dynamicFrontFace ? 3 : 2;
        dynamic.pDynamicStates = states;

        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.lineWidth = 1.0f;
        raster.cullMode = config.cullMode;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.depthBiasEnable = config.depthBiasSlopeFactor != 0.0f;
        raster.depthBiasSlopeFactor = config.depthBiasSlopeFactor;
        VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depth.depthTestEnable = config.depthTest;
        depth.depthWriteEnable = config.depthWrite;
        depth.depthCompareOp = config.depthCompareOp;

        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = static_cast<uint32_t>(config.colorFormats.size());
        rendering.pColorAttachmentFormats = config.colorFormats.data();
        rendering.depthAttachmentFormat = config.depthFormat;
        std::vector<VkPipelineColorBlendAttachmentState> attachments(config.colorFormats.size(), makeBlendAttachment(config.blendMode));
        VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        blend.attachmentCount = rendering.colorAttachmentCount;
        blend.pAttachments = attachments.data();

        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.pNext = &rendering;
        info.stageCount = static_cast<uint32_t>(stages.size());
        info.pStages = stages.data();
        info.pVertexInputState = &vertexInput;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &samples;
        info.pColorBlendState = &blend;
        info.pDepthStencilState = &depth;
        info.pDynamicState = &dynamic;
        info.layout = result->GetPipelineLayout();
        const auto status = vkCreateGraphicsPipelines(globalLogicalDevice, VK_NULL_HANDLE, 1, &info, nullptr, &result->pipeline);
        if (status != VK_SUCCESS)
            return std::unexpected("cannot create graphics pipeline (VkResult " + std::to_string(status) + ")");
        return result;
    }

    void Pipeline::Dispatch(VkCommandBuffer commandBuffer, const std::vector<VkDescriptorSet> &descriptorSets,
                            const void *constants, glm::ivec3 dim3) const
    {
        SYNMER_FATAL_IF(!isCompute, "Dispatch requires a compute pipeline")
        Bind(commandBuffer);
        const VkPipelineLayout layout = GetPipelineLayout();
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
        if (constants)
        {
            SYNMER_FATAL_IF(shader->pushConstantRangeMap.empty(), "Compute shader has no push constants")
            const auto &range = shader->pushConstantRangeMap.begin()->second;
            vkCmdPushConstants(commandBuffer, layout, range.stageFlags, range.offset, range.size, constants);
        }
        vkCmdDispatch(commandBuffer, dim3.x, dim3.y, dim3.z);
    }
}
