#include <editor/gizmo_renderer.hpp>
#include <editor/builtin_assets.hpp>
#include <asset/asset_manager.hpp>

namespace synmer::editor
{
    GizmoRenderer::GizmoRenderer(synmer::render::RenderContext *ctx)
        : context(ctx)
    {
        auto shaderResult = synmer::common::AssetManager::LoadVertFragShaderUnique(BUILTIN_VFSHADER_GIZMO_ID);
        SYNMER_FATAL_IF(!shaderResult, "{}", shaderResult.error())
        synmer::render::PipelineConfig config;
        config.colorFormats = {ctx->colorFormat};
        config.depthFormat = ctx->depthFormat;
        config.topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
        config.cullMode = VK_CULL_MODE_NONE;
        config.depthTest = true;
        config.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
        config.vertexStride = sizeof(glm::vec3);
        config.attributeOffsets = {0};
        auto created = synmer::render::Pipeline::Create(std::move(*shaderResult), config);
        SYNMER_FATAL_IF(!created, "{}", created.error())
        pipeline = std::move(*created);
    }

    void GizmoRenderer::Render(VkCommandBuffer commandBuffer, uint32_t currentFrame,
                               const glm::mat4 &viewProj, std::span<const glm::vec3> lines,
                               std::span<const GizmoBatch> batches)
    {
        size_t neededBytes = lines.size() * sizeof(glm::vec3);
        auto &buf = vertexBuffers[currentFrame];
        if (!buf || buf->bufferSize < neededBytes)
        {
            buf = std::make_unique<synmer::render::HostCoherentBuffer>(
                neededBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        }

        buf->ToBuffer(0, lines.data(), neededBytes);

        VkRenderingAttachmentInfo colorAttachment{};
        colorAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        colorAttachment.imageView = context->colorImageViews[currentFrame];
        colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

        VkRenderingAttachmentInfo depthAttachment{};
        depthAttachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        depthAttachment.imageView = context->depthImageViews[currentFrame];
        depthAttachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        // TODO: Revisit whether depth needs to be preserved after the final editor overlay.
        depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

        const VkExtent2D extent{context->width, context->height};
        VkRenderingInfo renderingInfo{};
        renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderingInfo.renderArea = {{0, 0}, extent};
        renderingInfo.layerCount = 1;
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pColorAttachments = &colorAttachment;
        renderingInfo.pDepthAttachment = &depthAttachment;

        vkCmdBeginRendering(commandBuffer, &renderingInfo);

        VkViewport viewport{0.0f, 0.0f, static_cast<float>(extent.width),
                            static_cast<float>(extent.height), 0.0f, 1.0f};
        VkRect2D scissor{{0, 0}, extent};
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
        vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

        PushConstants pc;
        pc.viewProj = viewProj;
        pipeline->Bind(commandBuffer);
        const VkPipelineLayout layout = pipeline->GetPipelineLayout();

        VkBuffer vkBuf = vertexBuffers[currentFrame]->buffer;
        VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vkBuf, &offset);
        for (const auto &batch : batches)
        {
            pc.color = batch.color;
            vkCmdPushConstants(commandBuffer, layout,
                               VK_SHADER_STAGE_ALL, 0, sizeof(PushConstants), &pc);
            vkCmdDraw(commandBuffer, batch.vertexCount, 1, batch.firstVertex, 0);
        }

        vkCmdEndRendering(commandBuffer);
    }
}
