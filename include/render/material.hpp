#ifndef MATERIAL_H
#define MATERIAL_H

#include <render/pipeline.hpp>
#include <render/texture.hpp>
#include <render/push_constant.hpp>

namespace synmer::render
{
    struct TextureBindingInfo
    {
        uint32_t binding;
        uint32_t offset;
        uint32_t cnt;

        TextureBindingInfo() {}
        TextureBindingInfo(uint32_t binding, uint32_t offset, uint32_t cnt)
            : binding(binding), offset(offset), cnt(cnt) {}
    };

    class Material
    {
    public:
        explicit Material(synmer::common::AssetHandle hdl = 0) : handle(hdl) {}

        synmer::common::AssetHandle handle;
        std::shared_ptr<Pipeline> pipeline;
        std::vector<std::shared_ptr<Texture2D>> textures;
        std::shared_ptr<std::vector<TextureBindingInfo>> textureBindingInfos;
        std::shared_ptr<std::vector<PushConstantInfo>> pushConstantInfos;
        std::shared_ptr<std::vector<std::unique_ptr<uint32_t[]>>> pushConstantData;

        void UpdateDescriptorSet(VkDescriptorSet descriptorSet)
        {
            auto &bindingInfos = *textureBindingInfos;
            std::vector<VkWriteDescriptorSet> writes(bindingInfos.size());
            std::vector<VkDescriptorImageInfo> imageInfos(textures.size());
            int texOffset = 0, writeOffset = 0;
            for (auto &bindingInfo : bindingInfos)
            {
                VkDescriptorImageInfo *infop = imageInfos.data() + texOffset;
                for (int j = 0; j < bindingInfo.cnt; ++j, ++texOffset)
                {
                    std::shared_ptr<Texture2D> &texture = textures[texOffset];
                    imageInfos[texOffset] = {texture->textureSampler, texture->textureImageView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                }
                synmer::render::ConstructDescriptorSetWrite(writes[writeOffset++], descriptorSet, bindingInfo.binding,
                                                            VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, infop, bindingInfo.offset, bindingInfo.cnt);
            }
            vkUpdateDescriptorSets(globalLogicalDevice, writes.size(), writes.data(), 0, nullptr);
        }

        void SetPushConstants(VkCommandBuffer commandBuffer, VkPipelineLayout pipelineLayout)
        {
            if (pushConstantInfos == nullptr)
                return;
            for (auto &info : *pushConstantInfos)
                vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_ALL, info.offset, info.size, info.pValues);
        }
    };
}

#endif
