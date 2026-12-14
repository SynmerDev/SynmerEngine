#ifndef INTEROP_LIGHT_H
#define INTEROP_LIGHT_H

#include <cstdint>
#include <interop/interop.hpp>
#include <interop/math.hpp>

namespace synmer::interop
{
    using GetDirectionalLightColorFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, Vector3<float> *);
    using SetDirectionalLightColorFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, const Vector3<float> *);
    using GetDirectionalLightIntensityFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using SetDirectionalLightIntensityFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);

    using GetPointLightColorFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, Vector3<float> *);
    using SetPointLightColorFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, const Vector3<float> *);
    using GetPointLightIntensityFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using SetPointLightIntensityFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using GetPointLightRadiusFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using SetPointLightRadiusFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);

    using GetSpotLightColorFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, Vector3<float> *);
    using SetSpotLightColorFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, const Vector3<float> *);
    using GetSpotLightIntensityFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using SetSpotLightIntensityFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using GetSpotLightRadiusFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using SetSpotLightRadiusFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using GetSpotLightInnerConeFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using SetSpotLightInnerConeFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using GetSpotLightOuterConeFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using SetSpotLightOuterConeFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);

    void SYNMER_INTEROP_CDECL GetDirectionalLightColor(uint32_t entity, Vector3<float> *color);
    void SYNMER_INTEROP_CDECL SetDirectionalLightColor(uint32_t entity, const Vector3<float> *color);
    float SYNMER_INTEROP_CDECL GetDirectionalLightIntensity(uint32_t entity);
    void SYNMER_INTEROP_CDECL SetDirectionalLightIntensity(uint32_t entity, float intensity);

    void SYNMER_INTEROP_CDECL GetPointLightColor(uint32_t entity, Vector3<float> *color);
    void SYNMER_INTEROP_CDECL SetPointLightColor(uint32_t entity, const Vector3<float> *color);
    float SYNMER_INTEROP_CDECL GetPointLightIntensity(uint32_t entity);
    void SYNMER_INTEROP_CDECL SetPointLightIntensity(uint32_t entity, float intensity);
    float SYNMER_INTEROP_CDECL GetPointLightRadius(uint32_t entity);
    void SYNMER_INTEROP_CDECL SetPointLightRadius(uint32_t entity, float radius);

    void SYNMER_INTEROP_CDECL GetSpotLightColor(uint32_t entity, Vector3<float> *color);
    void SYNMER_INTEROP_CDECL SetSpotLightColor(uint32_t entity, const Vector3<float> *color);
    float SYNMER_INTEROP_CDECL GetSpotLightIntensity(uint32_t entity);
    void SYNMER_INTEROP_CDECL SetSpotLightIntensity(uint32_t entity, float intensity);
    float SYNMER_INTEROP_CDECL GetSpotLightRadius(uint32_t entity);
    void SYNMER_INTEROP_CDECL SetSpotLightRadius(uint32_t entity, float radius);
    float SYNMER_INTEROP_CDECL GetSpotLightInnerCone(uint32_t entity);
    void SYNMER_INTEROP_CDECL SetSpotLightInnerCone(uint32_t entity, float radians);
    float SYNMER_INTEROP_CDECL GetSpotLightOuterCone(uint32_t entity);
    void SYNMER_INTEROP_CDECL SetSpotLightOuterCone(uint32_t entity, float radians);
}

#endif
