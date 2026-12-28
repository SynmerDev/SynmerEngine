#ifndef PIPELINE_H
#define PIPELINE_H

#include <render/shader.hpp>
#include <glm/vec3.hpp>

namespace synmer::render
{
    class GraphicsPipeline
    {
    public:
        VkPipeline pipeline = VK_NULL_HANDLE;

        GraphicsPipeline() = default;

        GraphicsPipeline(std::shared_ptr<ShaderModuleSet> &shader,
                         const std::vector<uint32_t> &vertexAttributeSizes,
                         VkVertexInputRate vertexInputRate,
                         VkGraphicsPipelineCreateInfo &pipelineInfo) : shader(shader)
        {
            createPipeline(vertexAttributeSizes, vertexInputRate, pipelineInfo);
        }

        ~GraphicsPipeline()
        {
            if (pipeline != VK_NULL_HANDLE)
                vkDestroyPipeline(globalLogicalDevice, pipeline, nullptr);
        }

        void Bind(VkCommandBuffer commandBuffer)
        {
            vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        }

        VkPipelineLayout GetPipelineLayout() const
        {
            return shader->pipelineLayout;
        }

    private:
        std::shared_ptr<ShaderModuleSet> shader;
        void createPipeline(const std::vector<uint32_t> &vertexAttributeSizes,
                            VkVertexInputRate vertexInputRate,
                            VkGraphicsPipelineCreateInfo &pipelineInfo);
    };

    class ComputePipeline
    {
    public:
        std::shared_ptr<ShaderModuleSet> shader;

        ComputePipeline() = default;

        ComputePipeline(std::shared_ptr<ShaderModuleSet> &shader) : shader(shader)
        {
            createPipeline();
        }

        ComputePipeline(std::shared_ptr<ShaderModuleSet> &&shader) : shader(std::move(shader))
        {
            createPipeline();
        }

        ~ComputePipeline()
        {
            if (pipeline != VK_NULL_HANDLE)
                vkDestroyPipeline(globalLogicalDevice, pipeline, nullptr);
        }

        VkPipelineLayout GetPipelineLayout() const
        {
            return shader->pipelineLayout;
        }

        void Dispatch(VkCommandBuffer commandBuffer, const std::vector<VkDescriptorSet> &descriptorSets, glm::ivec3 dim3)
        {
            vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, GetPipelineLayout(), 0, descriptorSets.size(), descriptorSets.data(), 0, 0);
            vkCmdDispatch(commandBuffer, dim3.x, dim3.y, dim3.z);
        }

        void Dispatch(VkCommandBuffer commandBuffer, const std::vector<VkDescriptorSet> &descriptorSets, void *constants, glm::ivec3 dim3)
        {
            vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            const VkPipelineLayout layout = GetPipelineLayout();
            vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, descriptorSets.size(), descriptorSets.data(), 0, 0);
            vkCmdPushConstants(commandBuffer, layout, VK_SHADER_STAGE_ALL, 0, shader->pushConstantRangeMap.begin()->second.size, constants);
            vkCmdDispatch(commandBuffer, dim3.x, dim3.y, dim3.z);
        }

        void CreateDescriptorSets(std::vector<VkDescriptorSet> &descriptorSets)
        {
            shader->CreateDescriptorSets(descriptorSets);
        }

    private:
        VkPipeline pipeline = VK_NULL_HANDLE;

        void createPipeline();
    };
}

#endif