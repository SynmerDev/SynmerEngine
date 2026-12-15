#ifndef COMPONENT_LIGHT_H
#define COMPONENT_LIGHT_H

#include <component.hpp>
#include <json_validation.hpp>
#include <render/math_json.hpp>
#include <component/transform.hpp>
#include <render/render.hpp>

namespace synmer::component
{
    inline synmer::common::Result<void> validateLight(const glm::vec3 &color, float intensity)
    {
        if (!std::isfinite(color.r) || !std::isfinite(color.g) || !std::isfinite(color.b))
            return std::unexpected("light color must be finite");
        if (!std::isfinite(intensity) || intensity < 0)
            return std::unexpected("light intensity must be finite and nonnegative");
        return {};
    }

    struct DirectionalLightData
    {
        glm::vec3 color{1.0f};
        float intensity = 1.0f;
        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"color", "intensity"}).Vectors({"color"}, 3).Numbers({"intensity"}).Result();
        }

        synmer::common::Result<void> Validate() const
        {
            return validateLight(color, intensity);
        }

        DirectionalLightData() = default;
        DirectionalLightData(const nlohmann::json &json)
            : color(json["color"].get<glm::vec3>()), intensity(json["intensity"]) {}
        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::DirectionalLight.jsonName}, {"color", color}, {"intensity", intensity}};
        }
    };

    struct PointLightData
    {
        glm::vec3 color{1.0f};
        float radius = 5.0f;
        float intensity = 1.0f;
        bool castShadow = false;
        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"color", "intensity", "radius"}).Vectors({"color"}, 3).Numbers({"intensity", "radius"}).Booleans({"castShadow"}).Result();
        }

        synmer::common::Result<void> Validate() const
        {
            if (!std::isfinite(radius) || radius < 0)
                return std::unexpected("light radius must be finite and nonnegative");
            return validateLight(color, intensity);
        }

        PointLightData() = default;
        PointLightData(const nlohmann::json &json)
            : color(json["color"].get<glm::vec3>()),
              radius(json["radius"]), intensity(json["intensity"]), castShadow(json.value("castShadow", false)) {}
        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::PointLight.jsonName}, {"color", color}, {"radius", radius}, {"intensity", intensity}, {"castShadow", castShadow}};
        }
    };

    struct SpotLightData
    {
        glm::vec3 color{1.0f};
        float radius = 5.0f;
        float intensity = 1.0f;
        float innerConeCos = glm::cos(glm::radians(15.0f));
        float outerConeCos = glm::cos(glm::radians(30.0f));
        bool castShadow = false;
        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            auto result = Object(json).Require({"color", "intensity", "radius", "innerCone", "outerCone"}).Vectors({"color"}, 3).Numbers({"intensity", "radius", "innerCone", "outerCone"}).Booleans({"castShadow"}).Unsigneds({"shadowSlot"}, UINT32_MAX).Result();
            if (!result)
                return result;
            // Cosine storage cannot distinguish angles outside the principal interval.
            for (const char *field : {"innerCone", "outerCone"})
                if (json[field] < 0 || json[field] > 180)
                    return std::unexpected("spot light angles must be in [0, 180] degrees");
            return {};
        }

        synmer::common::Result<void> Validate() const
        {
            if (!std::isfinite(radius) || radius < 0)
                return std::unexpected("light radius must be finite and nonnegative");
            if (!std::isfinite(innerConeCos) || !std::isfinite(outerConeCos) ||
                innerConeCos > 1 || outerConeCos < -1 || innerConeCos < outerConeCos)
                return std::unexpected("invalid spot light cone angles");
            return validateLight(color, intensity);
        }

        SpotLightData() = default;
        SpotLightData(const nlohmann::json &json)
            : color(json["color"].get<glm::vec3>()),
              radius(json["radius"]), intensity(json["intensity"]),
              innerConeCos(glm::cos(glm::radians(json["innerCone"].get<float>()))),
              outerConeCos(glm::cos(glm::radians(json["outerCone"].get<float>()))),
              castShadow(json.value("castShadow", json.value("shadowSlot", 0u) != 0u)) {}
        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::SpotLight.jsonName}, {"color", color}, {"radius", radius}, {"intensity", intensity}, {"innerCone", glm::degrees(glm::acos(glm::clamp(innerConeCos, -1.0f, 1.0f)))}, {"outerCone", glm::degrees(glm::acos(glm::clamp(outerConeCos, -1.0f, 1.0f)))}, {"castShadow", castShadow}};
        }
    };

    // Runtime tags only. LightManager owns all mutable light parameters, keyed by entity.
    struct DirectionalLight
    {
        DirectionalLight(const DirectionalLight &) = delete;
        DirectionalLight &operator=(const DirectionalLight &) = delete;
        DirectionalLight(DirectionalLight &&) noexcept = default;
        DirectionalLight &operator=(DirectionalLight &&) noexcept = default;

        static synmer::common::Result<void> Create(entt::entity entity, const synmer::common::Transform &transform,
                                                   const DirectionalLightData &componentData)
        {
            glm::vec3 forward =
                transform.GetGlobalRotation() * glm::vec3(0.0f, 0.0f, -1.0f);
            return synmer::render::Renderer::GetInstance()->lightManager->AddLight<synmer::render::DirectionalLight>(
                entity,
                glm::vec4(glm::normalize(forward), 0.0f),
                glm::vec4(componentData.color, componentData.intensity));
        }

        static void Unload(entt::entity entity)
        {
            synmer::render::Renderer::GetInstance()->lightManager->RemoveLight<synmer::render::DirectionalLight>(entity);
        }

        static void FillData(entt::entity entity, DirectionalLightData &data)
        {
            const auto &light = synmer::render::Renderer::GetInstance()->lightManager->GetLightWithoutCheckByEntity<synmer::render::DirectionalLight>(entity);
            data.color = glm::vec3(light.colorWithIntensity);
            data.intensity = light.colorWithIntensity.w;
        }
    };

    struct PointLight
    {
        PointLight(const PointLight &) = delete;
        PointLight &operator=(const PointLight &) = delete;
        PointLight(PointLight &&) noexcept = default;
        PointLight &operator=(PointLight &&) noexcept = default;

        static synmer::common::Result<void> Create(entt::entity entity, const synmer::common::Transform &transform,
                                                   const PointLightData &componentData)
        {
            return synmer::render::Renderer::GetInstance()->lightManager->AddLight<synmer::render::PointLight>(
                entity,
                glm::vec4(transform.GetGlobalPosition(), componentData.radius),
                glm::vec4(componentData.color, componentData.intensity), componentData.castShadow);
        }

        static void Unload(entt::entity entity)
        {
            synmer::render::Renderer::GetInstance()->lightManager->RemoveLight<synmer::render::PointLight>(entity);
        }

        static void FillData(entt::entity entity, PointLightData &data)
        {
            const auto &light = synmer::render::Renderer::GetInstance()->lightManager->GetLightWithoutCheckByEntity<synmer::render::PointLight>(entity);
            data.color = glm::vec3(light.colorWithIntensity);
            data.radius = light.positionWithRadius.w;
            data.intensity = light.colorWithIntensity.w;
            data.castShadow = light.CastShadow();
        }
    };

    struct SpotLight
    {
        SpotLight(const SpotLight &) = delete;
        SpotLight &operator=(const SpotLight &) = delete;
        SpotLight(SpotLight &&) noexcept = default;
        SpotLight &operator=(SpotLight &&) noexcept = default;

        static synmer::common::Result<void> Create(entt::entity entity, const synmer::common::Transform &transform,
                                                   const SpotLightData &componentData)
        {
            glm::vec3 forward =
                transform.GetGlobalRotation() * glm::vec3(0.0f, 0.0f, -1.0f);
            return synmer::render::Renderer::GetInstance()->lightManager->AddLight<synmer::render::SpotLight>(
                entity,
                glm::vec4(transform.GetGlobalPosition(), componentData.radius),
                glm::vec4(glm::normalize(forward), 0.0f),
                glm::vec4(componentData.color, componentData.intensity),
                glm::vec4(componentData.innerConeCos, componentData.outerConeCos,
                          componentData.castShadow ? 1.0f : 0.0f, 0.0f));
        }

        static void Unload(entt::entity entity)
        {
            synmer::render::Renderer::GetInstance()->lightManager->RemoveLight<synmer::render::SpotLight>(entity);
        }

        static void FillData(entt::entity entity, SpotLightData &data)
        {
            const auto &light = synmer::render::Renderer::GetInstance()->lightManager->GetLightWithoutCheckByEntity<synmer::render::SpotLight>(entity);
            data.color = glm::vec3(light.colorWithIntensity);
            data.radius = light.positionWithRadius.w;
            data.intensity = light.colorWithIntensity.w;
            data.innerConeCos = light.cone.x;
            data.outerConeCos = light.cone.y;
            data.castShadow = light.CastShadow();
        }
    };
}

#endif
