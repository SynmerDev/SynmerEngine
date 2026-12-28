#ifndef PIPELINE_H
#define PIPELINE_H

#include <render/shader.hpp>
#include <glm/vec3.hpp>

namespace synmer::render
{
    class Pipeline
    {
    public:
        Pipeline(std::shared_ptr<ShaderModuleSet> shaderSet,
                 const std::vector<uint32_t> &vertexAttributeSizes,
                 VkVertexInputRate vertexInputRate,
                 VkGraphicsPipelineCreateInfo pipelineInfo);

        explicit Pipeline(std::shared_ptr<ShaderModuleSet> shaderSet);

        Pipeline(const Pipeline &) = delete;
        Pipeline &operator=(const Pipeline &) = delete;

        ~Pipeline()
        {
            vkDestroyPipeline(globalLogicalDevice, pipeline, nullptr);
        }

        VkPipelineLayout GetPipelineLayout() const
        {
            return shader->pipelineLayout;
        }

        VkDescriptorSet CreateDescriptorSet(uint32_t setID) const
        {
            return shader->CreateDescriptorSet(setID);
        }

        void CreateDescriptorSets(std::vector<VkDescriptorSet> &descriptorSets) const
        {
            shader->CreateDescriptorSets(descriptorSets);
        }

        void Bind(VkCommandBuffer commandBuffer) const
        {
            vkCmdBindPipeline(commandBuffer, bindPoint, pipeline);
        }

        void Dispatch(VkCommandBuffer commandBuffer, const std::vector<VkDescriptorSet> &descriptorSets, glm::ivec3 dim3) const
        {
            Dispatch(commandBuffer, descriptorSets, nullptr, dim3);
        }

        void Dispatch(VkCommandBuffer commandBuffer, const std::vector<VkDescriptorSet> &descriptorSets,
                      const void *constants, glm::ivec3 dim3) const;

    private:
        std::shared_ptr<ShaderModuleSet> shader;
        VkPipelineBindPoint bindPoint;
        VkPipeline pipeline = VK_NULL_HANDLE;
    };
}

#endif
