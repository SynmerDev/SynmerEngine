#ifndef PIPELINE_H
#define PIPELINE_H

#include <render/shader.hpp>
#include <glm/vec3.hpp>
#include <string_view>

namespace synmer::render
{
    enum class BlendMode
    {
        DISABLED,
        ALPHA,
        PREMULTIPLIED_ALPHA,
        ADDITIVE,
        ALPHA_RGB,
        ADDITIVE_RGB
    };

    PassType ParsePipelinePass(std::string_view name);
    const char *GetPipelinePassName(PassType pass);

    struct PipelineConfig
    {
        bool isCompute = false;
        PassType pass = CUSTOM_RENDERER;
        bool skinned = false;
        uint32_t vertexStride = 0;
        std::vector<uint32_t> attributeOffsets;
        VkVertexInputRate vertexInputRate = VK_VERTEX_INPUT_RATE_VERTEX;
        VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkCullModeFlags cullMode = VK_CULL_MODE_BACK_BIT;
        bool dynamicFrontFace = false;
        float depthBiasSlopeFactor = 0.0f;
        std::vector<VkFormat> colorFormats;
        VkFormat depthFormat = VK_FORMAT_UNDEFINED;
        bool depthTest = false;
        bool depthWrite = false;
        VkCompareOp depthCompareOp = VK_COMPARE_OP_LESS;
        BlendMode blendMode = BlendMode::DISABLED;

        static PipelineConfig ForPass(PassType pass, bool skinned);
        void SetMeshInput();
    };

    class Pipeline
    {
    public:
        const bool isCompute;
        const PassType pass;
        const bool skinned;
        const BlendMode blendMode;

        static synmer::common::Result<std::unique_ptr<Pipeline>> Create(
            std::shared_ptr<ShaderModuleSet> shader, const PipelineConfig &config);

        const ShaderModuleSet &GetShader() const { return *shader; }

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
            vkCmdBindPipeline(commandBuffer, isCompute ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        }

        void Dispatch(VkCommandBuffer commandBuffer, const std::vector<VkDescriptorSet> &descriptorSets, glm::ivec3 dim3) const
        {
            Dispatch(commandBuffer, descriptorSets, nullptr, dim3);
        }

        void Dispatch(VkCommandBuffer commandBuffer, const std::vector<VkDescriptorSet> &descriptorSets,
                      const void *constants, glm::ivec3 dim3) const;

    private:
        Pipeline(std::shared_ptr<ShaderModuleSet> shader, const PipelineConfig &config)
            : isCompute(config.isCompute), pass(config.pass), skinned(config.skinned), blendMode(config.blendMode),
              shader(std::move(shader)) {}

        std::shared_ptr<ShaderModuleSet> shader;
        VkPipeline pipeline = VK_NULL_HANDLE;
    };
}

#endif
