#ifndef RENDER_COMMON_H
#define RENDER_COMMON_H

#include <common.hpp>
#define SYNMER_VK_CHECK(op, ...)                                                                                   \
    {                                                                                                              \
        const VkResult synmerResult = (op);                                                                        \
        if (synmerResult != VK_SUCCESS)                                                                            \
            SYNMER_FATAL("{} (VkResult {})", spdlog::fmt_lib::format(__VA_ARGS__), static_cast<int>(synmerResult)) \
    }

#ifndef GLFW_INCLUDE_VULKAN
#define GLFW_INCLUDE_VULKAN
#endif
#include <GLFW/glfw3.h>

#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/common.hpp>

namespace synmer::render
{
    enum PassType
    {
        CUSTOM_RENDERER,
        GBUFFER_PASS,
        SHADOW_PASS,
        SSAO_PASS,
        DEFERRED_LIGHTING_PASS,
        SKYBOX_RENDERER,
        ATMOSPHERE_PASS,
        TRANSPARENT_PASS,
        BLOOM_PASS,
        TONE_MAPPING_PASS,
        DECAL_PASS,
        LAYERED_2D_RENDERER,
        TAA_PASS
    };

    struct AABB
    {
        glm::vec3 min{0.0f};
        glm::vec3 max{0.0f};

        AABB TransformBounds(const glm::mat4 &model) const
        {
            const glm::vec3 localCenter = (min + max) * 0.5f;
            const glm::vec3 localExtent = (max - min) * 0.5f;
            const glm::vec3 center = glm::vec3(model * glm::vec4(localCenter, 1.0f));
            const glm::vec3 extent = glm::abs(glm::vec3(model[0])) * localExtent.x +
                                     glm::abs(glm::vec3(model[1])) * localExtent.y +
                                     glm::abs(glm::vec3(model[2])) * localExtent.z;
            return {center - extent, center + extent};
        }

        bool Intersects(const AABB &other) const
        {
            return min.x <= other.max.x && max.x >= other.min.x &&
                   min.y <= other.max.y && max.y >= other.min.y &&
                   min.z <= other.max.z && max.z >= other.min.z;
        }
    };

    extern VkDevice globalLogicalDevice;
}

#endif
