#ifndef SHADER_H
#define SHADER_H

#include <render/vulkan_resource_manager.hpp>
#include <span>
#include <initializer_list>
#include <utility>
#include <string>
#include <iostream>
#include <map>
#include <spirv_reflect.h>

namespace synmer::render
{
    class ShaderModule
    {
    public:
        VkShaderModule module;
        SpvReflectShaderModule reflectInfo{};

        ShaderModule() : module(nullptr) {}

        static synmer::common::Result<ShaderModule> Create(std::span<const char> code, VkShaderStageFlagBits stage);

        ShaderModule(const ShaderModule &) = delete;
        ShaderModule &operator=(const ShaderModule &) = delete;

        ShaderModule(ShaderModule &&ano)
        {
            if (this == &ano)
                return;
            module = ano.module;
            reflectInfo = ano.reflectInfo;
            ano.module = nullptr;
            ano.reflectInfo = {};
        }

        ShaderModule &operator=(ShaderModule &&ano)
        {
            if (this == &ano)
                return *this;
            dispose();

            module = ano.module;
            reflectInfo = ano.reflectInfo;
            ano.module = nullptr;
            ano.reflectInfo = {};

            return *this;
        }

        ~ShaderModule()
        {
            dispose();
        }

    private:
        void dispose()
        {
            if (module != nullptr)
                vkDestroyShaderModule(globalLogicalDevice, module, nullptr);
            spvReflectDestroyShaderModule(&reflectInfo);
        }
    };

    class ShaderModuleSet
    {
    public:
        std::vector<ShaderModule> modules;
        std::vector<VkPipelineShaderStageCreateInfo> stageCreateInfos;
        std::map<uint32_t, DescriptorSetInfo> descriptorSetInfoMap;
        std::map<uint32_t, std::vector<VkDescriptorSetLayoutBinding>> bindingInfoMap;
        std::map<std::string, VkPushConstantRange> pushConstantRangeMap;
        VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;

        ShaderModuleSet() = default;

        ShaderModuleSet(const ShaderModuleSet &) = delete;
        ShaderModuleSet &operator=(const ShaderModuleSet &) = delete;

        ShaderModuleSet(ShaderModuleSet &&ano)
        {
            *this = std::move(ano);
        }

        ShaderModuleSet &operator=(ShaderModuleSet &&ano)
        {
            if (this == &ano)
                return *this;
            dispose();
            pipelineLayout = std::exchange(ano.pipelineLayout, VK_NULL_HANDLE);
            modules = std::move(ano.modules);
            stageCreateInfos = std::move(ano.stageCreateInfos);
            descriptorSetInfoMap = std::move(ano.descriptorSetInfoMap);
            bindingInfoMap = std::move(ano.bindingInfoMap);
            pushConstantRangeMap = std::move(ano.pushConstantRangeMap);

            return *this;
        }

        ~ShaderModuleSet()
        {
            dispose();
        }

        static synmer::common::Result<std::unique_ptr<ShaderModuleSet>> Create(
            std::initializer_list<std::pair<VkShaderStageFlagBits, std::span<const char>>> shaders);

        VkDescriptorSet CreateDescriptorSet(uint32_t setID)
        {
            auto it = descriptorSetInfoMap.find(setID);
            SYNMER_FATAL_IF(it == descriptorSetInfoMap.end(), "Shader is missing required descriptor set {}", setID)
            return VulkanResourceManager::AllocateDescriptorSet(it->second);
        }

        void CreateDescriptorSets(std::vector<VkDescriptorSet> &descriptorSets)
        {
            for (auto &kv : descriptorSetInfoMap)
                descriptorSets.push_back(synmer::render::VulkanResourceManager::AllocateDescriptorSet(kv.second));
        }

    private:
        synmer::common::Result<void> constructDescriptorSetInfo(SpvReflectShaderModule &reflectInfo);
        void constructPushConstant(SpvReflectShaderModule &reflectInfo);
        std::vector<VkDescriptorSetLayout> constructDescriptorSetLayouts();

        void dispose()
        {
            if (pipelineLayout != VK_NULL_HANDLE)
                vkDestroyPipelineLayout(globalLogicalDevice, pipelineLayout, nullptr);
        }
    };
}

#endif