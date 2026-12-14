#ifndef INTEROP_AUDIO_H
#define INTEROP_AUDIO_H

#include <cstdint>
#include <interop/interop.hpp>

namespace synmer::interop
{
    using AudioSourcePlayFn = void(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceStopFn = void(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourcePauseFn = void(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceGetIsPlayingFn = int32_t(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceSetLoopingFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, int32_t);
    using AudioSourceGetLoopingFn = int32_t(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceSetVolumeFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using AudioSourceGetVolumeFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceSetPitchFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using AudioSourceGetPitchFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceSetTimeFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using AudioSourceGetTimeFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceSetSpatializationEnabledFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, int32_t);
    using AudioSourceGetSpatializationEnabledFn = int32_t(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceSetAttenuationModelFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, int32_t);
    using AudioSourceGetAttenuationModelFn = int32_t(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceSetRolloffFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using AudioSourceGetRolloffFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceSetMinDistanceFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using AudioSourceGetMinDistanceFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceSetMaxDistanceFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using AudioSourceGetMaxDistanceFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceSetDopplerFactorFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, float);
    using AudioSourceGetDopplerFactorFn = float(SYNMER_INTEROP_CDECL *)(uint32_t);

    using AudioListenerSetEnabledFn = void(SYNMER_INTEROP_CDECL *)(uint32_t, int32_t);
    using AudioListenerGetEnabledFn = int32_t(SYNMER_INTEROP_CDECL *)(uint32_t);
    using AudioSourceReplayFn = void(SYNMER_INTEROP_CDECL *)(uint32_t);

    void SYNMER_INTEROP_CDECL AudioSourcePlay(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceReplay(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceStop(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourcePause(uint32_t entity);
    int32_t SYNMER_INTEROP_CDECL AudioSourceGetIsPlaying(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceSetLooping(uint32_t entity, int32_t looping);
    int32_t SYNMER_INTEROP_CDECL AudioSourceGetLooping(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceSetVolume(uint32_t entity, float volume);
    float SYNMER_INTEROP_CDECL AudioSourceGetVolume(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceSetPitch(uint32_t entity, float pitch);
    float SYNMER_INTEROP_CDECL AudioSourceGetPitch(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceSetTime(uint32_t entity, float time);
    float SYNMER_INTEROP_CDECL AudioSourceGetTime(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceSetSpatializationEnabled(uint32_t entity, int32_t enabled);
    int32_t SYNMER_INTEROP_CDECL AudioSourceGetSpatializationEnabled(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceSetAttenuationModel(uint32_t entity, int32_t model);
    int32_t SYNMER_INTEROP_CDECL AudioSourceGetAttenuationModel(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceSetRolloff(uint32_t entity, float factor);
    float SYNMER_INTEROP_CDECL AudioSourceGetRolloff(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceSetMinDistance(uint32_t entity, float distance);
    float SYNMER_INTEROP_CDECL AudioSourceGetMinDistance(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceSetMaxDistance(uint32_t entity, float distance);
    float SYNMER_INTEROP_CDECL AudioSourceGetMaxDistance(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioSourceSetDopplerFactor(uint32_t entity, float factor);
    float SYNMER_INTEROP_CDECL AudioSourceGetDopplerFactor(uint32_t entity);
    void SYNMER_INTEROP_CDECL AudioListenerSetEnabled(uint32_t entity, int32_t enabled);
    int32_t SYNMER_INTEROP_CDECL AudioListenerGetEnabled(uint32_t entity);
}

#endif
