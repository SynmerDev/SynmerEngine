#include <interop/entity_access.hpp>
#include <interop/light.hpp>
#include <render/render.hpp>
#include <scene.hpp>
#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <math/glm_interop.hpp>

namespace synmer::interop
{
    using synmer::math::ToGlm;
    using synmer::math::ToInterop;

    static inline entt::entity ToEntity(uint32_t entity)
    {
        return static_cast<entt::entity>(entity);
    }

    template <synmer::render::AllowedLightType T>
    static T &GetLightWithoutCheckByEntity(uint32_t entity)
    {
        return synmer::render::Renderer::GetInstance()->lightManager->GetLightWithoutCheckByEntity<T>(ToEntity(entity));
    }

    template <synmer::render::AllowedLightType T>
    static void MarkLightDirty()
    {
        synmer::render::Renderer::GetInstance()->lightManager->MarkDirty<T>();
    }

    static void UpdateSpotLight(uint32_t entity, synmer::render::SpotLight &light)
    {
        auto *lightManager = synmer::render::Renderer::GetInstance()->lightManager.get();
        lightManager->MarkDirty<synmer::render::SpotLight>();
        if (light.CastShadow())
            lightManager->UpdateSpotShadow(ToEntity(entity));
    }

    template <synmer::render::AllowedLightType T>
    static void GetLightColor(uint32_t entity, Vector3<float> *color)
    {
        *color = ToInterop(glm::vec3(GetLightWithoutCheckByEntity<T>(entity).colorWithIntensity));
    }

    template <synmer::render::AllowedLightType T>
    static void SetLightColor(uint32_t entity, const Vector3<float> *color)
    {
        auto &light = GetLightWithoutCheckByEntity<T>(entity);
        glm::vec3 rgb = ToGlm(*color);
        light.colorWithIntensity = glm::vec4(rgb, light.colorWithIntensity.w);
        MarkLightDirty<T>();
    }

    template <synmer::render::AllowedLightType T>
    static float GetLightIntensity(uint32_t entity)
    {
        return GetLightWithoutCheckByEntity<T>(entity).colorWithIntensity.w;
    }

    template <synmer::render::AllowedLightType T>
    static void SetLightIntensity(uint32_t entity, float intensity)
    {
        GetLightWithoutCheckByEntity<T>(entity).colorWithIntensity.w = intensity;
        MarkLightDirty<T>();
    }

    void SYNMER_INTEROP_CDECL GetDirectionalLightColor(uint32_t entity, Vector3<float> *color)
    {
        if (!IsEntityValid(entity))
        {
            if (color)
                *color = {};
            return;
        }

        GetLightColor<synmer::render::DirectionalLight>(entity, color);
    }

    void SYNMER_INTEROP_CDECL SetDirectionalLightColor(uint32_t entity, const Vector3<float> *color)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        SetLightColor<synmer::render::DirectionalLight>(entity, color);
    }

    float SYNMER_INTEROP_CDECL GetDirectionalLightIntensity(uint32_t entity)
    {
        if (!IsEntityValid(entity))
        {
            return {};
        }

        return GetLightIntensity<synmer::render::DirectionalLight>(entity);
    }

    void SYNMER_INTEROP_CDECL SetDirectionalLightIntensity(uint32_t entity, float intensity)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        SetLightIntensity<synmer::render::DirectionalLight>(entity, intensity);
    }

    void SYNMER_INTEROP_CDECL GetPointLightColor(uint32_t entity, Vector3<float> *color)
    {
        if (!IsEntityValid(entity))
        {
            if (color)
                *color = {};
            return;
        }

        GetLightColor<synmer::render::PointLight>(entity, color);
    }

    void SYNMER_INTEROP_CDECL SetPointLightColor(uint32_t entity, const Vector3<float> *color)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        SetLightColor<synmer::render::PointLight>(entity, color);
    }

    float SYNMER_INTEROP_CDECL GetPointLightIntensity(uint32_t entity)
    {
        if (!IsEntityValid(entity))
        {
            return {};
        }

        return GetLightIntensity<synmer::render::PointLight>(entity);
    }

    void SYNMER_INTEROP_CDECL SetPointLightIntensity(uint32_t entity, float intensity)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        SetLightIntensity<synmer::render::PointLight>(entity, intensity);
    }

    float SYNMER_INTEROP_CDECL GetPointLightRadius(uint32_t entity)
    {
        if (!IsEntityValid(entity))
        {
            return {};
        }

        return GetLightWithoutCheckByEntity<synmer::render::PointLight>(entity).positionWithRadius.w;
    }

    void SYNMER_INTEROP_CDECL SetPointLightRadius(uint32_t entity, float radius)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        auto &light = GetLightWithoutCheckByEntity<synmer::render::PointLight>(entity);
        light.positionWithRadius.w = radius;
        MarkLightDirty<synmer::render::PointLight>();
        if (light.CastShadow())
            synmer::render::Renderer::GetInstance()->lightManager->UpdatePointShadow(ToEntity(entity));
    }

    void SYNMER_INTEROP_CDECL GetSpotLightColor(uint32_t entity, Vector3<float> *color)
    {
        if (!IsEntityValid(entity))
        {
            if (color)
                *color = {};
            return;
        }

        GetLightColor<synmer::render::SpotLight>(entity, color);
    }

    void SYNMER_INTEROP_CDECL SetSpotLightColor(uint32_t entity, const Vector3<float> *color)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        SetLightColor<synmer::render::SpotLight>(entity, color);
    }

    float SYNMER_INTEROP_CDECL GetSpotLightIntensity(uint32_t entity)
    {
        if (!IsEntityValid(entity))
        {
            return {};
        }

        return GetLightIntensity<synmer::render::SpotLight>(entity);
    }

    void SYNMER_INTEROP_CDECL SetSpotLightIntensity(uint32_t entity, float intensity)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        SetLightIntensity<synmer::render::SpotLight>(entity, intensity);
    }

    float SYNMER_INTEROP_CDECL GetSpotLightRadius(uint32_t entity)
    {
        if (!IsEntityValid(entity))
        {
            return {};
        }

        return GetLightWithoutCheckByEntity<synmer::render::SpotLight>(entity).positionWithRadius.w;
    }

    void SYNMER_INTEROP_CDECL SetSpotLightRadius(uint32_t entity, float radius)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        auto &light = GetLightWithoutCheckByEntity<synmer::render::SpotLight>(entity);
        light.positionWithRadius.w = radius;
        UpdateSpotLight(entity, light);
    }

    float SYNMER_INTEROP_CDECL GetSpotLightInnerCone(uint32_t entity)
    {
        if (!IsEntityValid(entity))
        {
            return {};
        }

        const float cosValue = GetLightWithoutCheckByEntity<synmer::render::SpotLight>(entity).cone.x;
        return glm::acos(glm::clamp(cosValue, -1.0f, 1.0f));
    }

    void SYNMER_INTEROP_CDECL SetSpotLightInnerCone(uint32_t entity, float radians)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        auto &light = GetLightWithoutCheckByEntity<synmer::render::SpotLight>(entity);
        light.cone.x = glm::cos(radians);
        UpdateSpotLight(entity, light);
    }

    float SYNMER_INTEROP_CDECL GetSpotLightOuterCone(uint32_t entity)
    {
        if (!IsEntityValid(entity))
        {
            return {};
        }

        const float cosValue = GetLightWithoutCheckByEntity<synmer::render::SpotLight>(entity).cone.y;
        return glm::acos(glm::clamp(cosValue, -1.0f, 1.0f));
    }

    void SYNMER_INTEROP_CDECL SetSpotLightOuterCone(uint32_t entity, float radians)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        auto &light = GetLightWithoutCheckByEntity<synmer::render::SpotLight>(entity);
        light.cone.y = glm::cos(radians);
        UpdateSpotLight(entity, light);
    }
}
