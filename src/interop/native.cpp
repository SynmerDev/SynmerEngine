#include <interop/entity_access.hpp>
#include <script.hpp>
#include <component/transform.hpp>
#include <component/character_controller.hpp>
#include <input.hpp>
#include <time.hpp>
#include <engine_state.hpp>
#include <interop/native.hpp>
#include <logger.hpp>
#include <scene.hpp>
#include <math/glm_interop.hpp>

namespace synmer::interop
{
    using synmer::math::ToGlm;
    using synmer::math::ToInterop;

    static inline entt::entity GetEntity(uint32_t entity)
    {
        entt::entity ent = static_cast<entt::entity>(entity);
        return ent;
    }

    static synmer::common::Transform &GetTransform(uint32_t entity)
    {
        return synmer::common::SceneManager::GetInstance()->registry.get<synmer::common::Transform>(GetEntity(entity));
    }

    static void SYNMER_INTEROP_CDECL GetTransformLocalPosition(uint32_t entity, Vector3<float> *position)
    {
        if (!IsEntityValid(entity))
        {
            if (position)
                *position = {};
            return;
        }

        *position = ToInterop(GetTransform(entity).localPosition);
    }

    static void SYNMER_INTEROP_CDECL SetTransformLocalPosition(uint32_t entity, const Vector3<float> *position)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        synmer::common::SceneManager::GetInstance()->transformSystem.SetLocalPosition(GetEntity(entity), ToGlm(*position), SYNMER_TRANSFORM_UPDATE_ALL);
    }

    static void SYNMER_INTEROP_CDECL GetTransformLocalRotation(uint32_t entity, Quaternion<float> *rotation)
    {
        if (!IsEntityValid(entity))
        {
            if (rotation)
                *rotation = {};
            return;
        }

        *rotation = ToInterop(GetTransform(entity).localRotation);
    }

    static void SYNMER_INTEROP_CDECL SetTransformLocalRotation(uint32_t entity, const Quaternion<float> *rotation)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        synmer::common::SceneManager::GetInstance()->transformSystem.SetLocalRotation(GetEntity(entity), ToGlm(*rotation), SYNMER_TRANSFORM_UPDATE_ALL);
    }

    static void SYNMER_INTEROP_CDECL GetTransformLocalScale(uint32_t entity, Vector3<float> *scale)
    {
        if (!IsEntityValid(entity))
        {
            if (scale)
                *scale = {};
            return;
        }

        *scale = ToInterop(GetTransform(entity).localScale);
    }

    static void SYNMER_INTEROP_CDECL SetTransformLocalScale(uint32_t entity, const Vector3<float> *scale)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        synmer::common::SceneManager::GetInstance()->transformSystem.SetLocalScale(GetEntity(entity), ToGlm(*scale), SYNMER_TRANSFORM_UPDATE_ALL);
    }

    static void SYNMER_INTEROP_CDECL TranslateTransformLocal(uint32_t entity, const Vector3<float> *det)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        synmer::common::SceneManager::GetInstance()->transformSystem.TranslateLocal(GetEntity(entity), ToGlm(*det), SYNMER_TRANSFORM_UPDATE_ALL);
    }

    static void SYNMER_INTEROP_CDECL TranslateTransformGlobal(uint32_t entity, const Vector3<float> *det)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        synmer::common::SceneManager::GetInstance()->transformSystem.TranslateGlobal(GetEntity(entity), ToGlm(*det), SYNMER_TRANSFORM_UPDATE_ALL);
    }

    static void SYNMER_INTEROP_CDECL RotateTransformLocal(uint32_t entity, float det, const Vector3<float> *axis)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        synmer::common::SceneManager::GetInstance()->transformSystem.RotateLocal(GetEntity(entity), det, ToGlm(*axis), SYNMER_TRANSFORM_UPDATE_ALL);
    }

    static void SYNMER_INTEROP_CDECL RotateTransformGlobal(uint32_t entity, float det, const Vector3<float> *axis)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        synmer::common::SceneManager::GetInstance()->transformSystem.RotateGlobal(GetEntity(entity), det, ToGlm(*axis), SYNMER_TRANSFORM_UPDATE_ALL);
    }

    static void SYNMER_INTEROP_CDECL ScaleTransform(uint32_t entity, const Vector3<float> *scale)
    {
        if (!IsEntityValid(entity))
        {
            return;
        }

        synmer::common::SceneManager::GetInstance()->transformSystem.Scale(GetEntity(entity), ToGlm(*scale), SYNMER_TRANSFORM_UPDATE_ALL);
    }

    static int32_t SYNMER_INTEROP_CDECL IsKeyDown(int32_t key)
    {
        return synmer::common::InputManager::IsKeyDown(key) ? 1 : 0;
    }

    static int32_t SYNMER_INTEROP_CDECL IsKeyPressed(int32_t key)
    {
        return synmer::common::InputManager::IsKeyPressed(key) ? 1 : 0;
    }

    static int32_t SYNMER_INTEROP_CDECL IsKeyReleased(int32_t key)
    {
        return synmer::common::InputManager::IsKeyReleased(key) ? 1 : 0;
    }

    static int32_t SYNMER_INTEROP_CDECL IsMouseButtonDown(int32_t button)
    {
        return synmer::common::InputManager::IsMouseButtonDown(button) ? 1 : 0;
    }

    static int32_t SYNMER_INTEROP_CDECL IsMouseButtonPressed(int32_t button)
    {
        return synmer::common::InputManager::IsMouseButtonPressed(button) ? 1 : 0;
    }

    static int32_t SYNMER_INTEROP_CDECL IsMouseButtonReleased(int32_t button)
    {
        return synmer::common::InputManager::IsMouseButtonReleased(button) ? 1 : 0;
    }

    static void SYNMER_INTEROP_CDECL GetMousePosition(Vector2<float> *position)
    {
        *position = ToInterop(synmer::common::InputManager::GetMousePosition());
    }

    static void SYNMER_INTEROP_CDECL GetMouseDelta(Vector2<float> *delta)
    {
        *delta = ToInterop(synmer::common::InputManager::GetMouseDelta());
    }

    static void SYNMER_INTEROP_CDECL GetMouseScrollDelta(Vector2<float> *delta)
    {
        *delta = ToInterop(synmer::common::InputManager::GetScrollDelta());
    }

    static void SYNMER_INTEROP_CDECL SetCursorMode(int32_t mode)
    {
        synmer::common::InputManager::SetCursorMode(mode);
    }

    static int32_t SYNMER_INTEROP_CDECL GetCursorMode()
    {
        return synmer::common::InputManager::GetCursorMode();
    }

    static float SYNMER_INTEROP_CDECL GetTime()
    {
        return synmer::common::TimeManager::GetTime();
    }

    static float SYNMER_INTEROP_CDECL GetDeltaTime()
    {
        return synmer::common::TimeManager::GetDeltaTime();
    }

    static float SYNMER_INTEROP_CDECL GetPreviousFrameTime()
    {
        return synmer::common::TimeManager::GetPreviousFrameTime();
    }

    static void SYNMER_INTEROP_CDECL SetEngineState(int32_t state)
    {
        synmer::common::EngineStateManager::SetState(static_cast<synmer::common::EngineState>(state));
    }

    static int32_t SYNMER_INTEROP_CDECL HasComponent(uint32_t entity, int32_t componentType)
    {
        return synmer::common::SceneManager::GetInstance()->HasComponent(
                   GetEntity(entity), static_cast<synmer::common::ComponentType>(componentType))
                   ? 1
                   : 0;
    }

    static synmer::component::CharacterController *GetCharacterController(uint32_t entity)
    {
        auto *scene = synmer::common::SceneManager::GetInstance();
        entt::entity ent = GetEntity(entity);
        if (!scene->registry.valid(ent) || !scene->registry.all_of<synmer::component::CharacterController>(ent))
            return nullptr;

        return &scene->registry.get<synmer::component::CharacterController>(ent);
    }

    static void SYNMER_INTEROP_CDECL SetCharacterControllerVelocity(uint32_t entity, const Vector3<float> *velocity)
    {
        synmer::component::CharacterController *controller = GetCharacterController(entity);
        if (controller == nullptr)
            return;

        controller->SetDesiredVelocity(ToGlm(*velocity));
    }

    static void SYNMER_INTEROP_CDECL GetCharacterControllerVelocity(uint32_t entity, Vector3<float> *velocity)
    {
        synmer::component::CharacterController *controller = GetCharacterController(entity);
        *velocity = controller == nullptr ? Vector3<float>{0.0f, 0.0f, 0.0f} : ToInterop(controller->GetLinearVelocity());
    }

    static int32_t SYNMER_INTEROP_CDECL IsCharacterControllerGrounded(uint32_t entity)
    {
        synmer::component::CharacterController *controller = GetCharacterController(entity);
        return controller != nullptr && controller->IsGrounded() ? 1 : 0;
    }
    static int32_t SYNMER_INTEROP_CDECL InstantiatePrefab(uint64_t prefab,
                                                          const Vector3<float> *position, const Quaternion<float> *rotation,
                                                          const Vector3<float> *scale, uint32_t parent)
    {
        if (!position || !rotation || !scale)
            return 0;
        synmer::common::InstantiateOptions options;
        options.parent = static_cast<entt::entity>(parent);
        options.rootTransform = synmer::common::TransformData{};
        options.rootTransform->localPosition = ToGlm(*position);
        options.rootTransform->localRotation = glm::normalize(ToGlm(*rotation));
        options.rootTransform->localScale = ToGlm(*scale);
        auto result = synmer::common::SceneManager::RequestInstantiate(prefab, options);
        if (!result)
            SYNMER_LOG_ERROR("Prefab request rejected: {}", result.error());
        return result ? 1 : 0;
    }

    static void SYNMER_INTEROP_CDECL DestroyEntity(uint32_t entity)
    {
        synmer::common::SceneManager::GetInstance()->DestroyEntity(static_cast<entt::entity>(entity));
    }

    static int32_t SYNMER_INTEROP_CDECL IsEntityPendingDestroy(uint32_t entity)
    {
        return synmer::common::SceneManager::GetInstance()->IsPendingDestroy(static_cast<entt::entity>(entity)) ? 1 : 0;
    }

}

namespace synmer::common
{

    void ScriptManager::registerNativeFunctions()
    {
        synmer::interop::NativeFunctions nativeFunctions{
            &synmer::interop::ReleaseNativeReference,
            &synmer::interop::GetTransformLocalPosition,
            &synmer::interop::SetTransformLocalPosition,
            &synmer::interop::GetTransformLocalRotation,
            &synmer::interop::SetTransformLocalRotation,
            &synmer::interop::GetTransformLocalScale,
            &synmer::interop::SetTransformLocalScale,
            &synmer::interop::TranslateTransformLocal,
            &synmer::interop::TranslateTransformGlobal,
            &synmer::interop::RotateTransformLocal,
            &synmer::interop::RotateTransformGlobal,
            &synmer::interop::ScaleTransform,
            &synmer::interop::IsKeyDown,
            &synmer::interop::IsKeyPressed,
            &synmer::interop::IsKeyReleased,
            &synmer::interop::IsMouseButtonDown,
            &synmer::interop::IsMouseButtonPressed,
            &synmer::interop::IsMouseButtonReleased,
            &synmer::interop::GetMousePosition,
            &synmer::interop::GetMouseDelta,
            &synmer::interop::GetMouseScrollDelta,
            &synmer::interop::SetCursorMode,
            &synmer::interop::GetCursorMode,
            &synmer::interop::GetTime,
            &synmer::interop::GetDeltaTime,
            &synmer::interop::GetPreviousFrameTime,
            &synmer::interop::SetEngineState,
            &synmer::interop::HasComponent,
            &synmer::interop::GetSkeletonAnimatorAnimationCount,
            &synmer::interop::AddSkeletonAnimatorIK,
            &synmer::interop::RemoveSkeletonAnimatorIK,
            &synmer::interop::ClearSkeletonAnimatorIK,
            &synmer::interop::GetSkeletonAnimatorIKCount,
            &synmer::interop::GetSkeletonAnimatorIK,
            &synmer::interop::SetSkeletonAnimatorTwoBoneIK,
            &synmer::interop::SetSkeletonAnimatorAimIK,
            &synmer::interop::GetSkeletonAnimatorJointModelPosition,
            &synmer::interop::GetSkeletonAnimatorJointCount,
            &synmer::interop::FindSkeletonAnimatorJoint,
            &synmer::interop::SetSkeletonAnimatorJointWeight,
            &synmer::interop::SetSkeletonAnimatorSubtreeWeight,
            &synmer::interop::SetSkeletonAnimatorJointWeights,
            &synmer::interop::ResetSkeletonAnimatorJointWeights,
            &synmer::interop::GetSkeletonAnimatorJointWeight,
            &synmer::interop::SetSkeletonAnimatorAnimationSpeed,
            &synmer::interop::GetSkeletonAnimatorAnimationSpeed,
            &synmer::interop::SetSkeletonAnimatorAnimationTimeRatio,
            &synmer::interop::GetSkeletonAnimatorAnimationTimeRatio,
            &synmer::interop::SetSkeletonAnimatorAnimationLoop,
            &synmer::interop::GetSkeletonAnimatorAnimationLoop,
            &synmer::interop::SetSkeletonAnimatorAnimationPlaying,
            &synmer::interop::GetSkeletonAnimatorAnimationPlaying,
            &synmer::interop::SetSkeletonAnimatorAnimationWeight,
            &synmer::interop::GetSkeletonAnimatorAnimationWeight,
            &synmer::interop::SetSkeletonAnimatorBlendWeights,
            &synmer::interop::GetSkeletonAnimatorRootMotionDeltaPosition,
            &synmer::interop::GetSkeletonAnimatorRootMotionDeltaRotation,
            &synmer::interop::AddAnimationEvent,
            &synmer::interop::UpdateAnimationEvent,
            &synmer::interop::RemoveAnimationEvent,
            &synmer::interop::ClearAnimationEvents,
            &synmer::interop::ReadAnimationEvents,
            &synmer::interop::SetAnimationEventsEnabled,
            &synmer::interop::GetAnimationEventsEnabled,
            &synmer::interop::DrainAnimationNotifications,
            &synmer::interop::GetDirectionalLightColor,
            &synmer::interop::SetDirectionalLightColor,
            &synmer::interop::GetDirectionalLightIntensity,
            &synmer::interop::SetDirectionalLightIntensity,
            &synmer::interop::GetPointLightColor,
            &synmer::interop::SetPointLightColor,
            &synmer::interop::GetPointLightIntensity,
            &synmer::interop::SetPointLightIntensity,
            &synmer::interop::GetPointLightRadius,
            &synmer::interop::SetPointLightRadius,
            &synmer::interop::GetSpotLightColor,
            &synmer::interop::SetSpotLightColor,
            &synmer::interop::GetSpotLightIntensity,
            &synmer::interop::SetSpotLightIntensity,
            &synmer::interop::GetSpotLightRadius,
            &synmer::interop::SetSpotLightRadius,
            &synmer::interop::GetSpotLightInnerCone,
            &synmer::interop::SetSpotLightInnerCone,
            &synmer::interop::GetSpotLightOuterCone,
            &synmer::interop::SetSpotLightOuterCone,
            &synmer::interop::SetCharacterControllerVelocity,
            &synmer::interop::GetCharacterControllerVelocity,
            &synmer::interop::IsCharacterControllerGrounded,
            &synmer::interop::GetRigidBodyBodyID,
            &synmer::interop::GetSensorBodyID,
            &synmer::interop::ActivateBody,
            &synmer::interop::DeactivateBody,
            &synmer::interop::IsBodyActive,
            &synmer::interop::SetBodyObjectLayer,
            &synmer::interop::GetBodyObjectLayer,
            &synmer::interop::SetBodyRestitution,
            &synmer::interop::GetBodyRestitution,
            &synmer::interop::SetBodyFriction,
            &synmer::interop::GetBodyFriction,
            &synmer::interop::SetBodyGravityFactor,
            &synmer::interop::GetBodyGravityFactor,
            &synmer::interop::GetBodyCenterOfMassPosition,
            &synmer::interop::MoveKinematicBody,
            &synmer::interop::SetBodyLinearAndAngularVelocity,
            &synmer::interop::GetBodyLinearAndAngularVelocity,
            &synmer::interop::SetBodyLinearVelocity,
            &synmer::interop::GetBodyLinearVelocity,
            &synmer::interop::AddBodyLinearVelocity,
            &synmer::interop::AddBodyLinearAndAngularVelocity,
            &synmer::interop::SetBodyAngularVelocity,
            &synmer::interop::GetBodyAngularVelocity,
            &synmer::interop::GetBodyPointVelocity,
            &synmer::interop::AddBodyForce,
            &synmer::interop::AddBodyForceAtPoint,
            &synmer::interop::AddBodyTorque,
            &synmer::interop::AddBodyForceAndTorque,
            &synmer::interop::AddBodyImpulse,
            &synmer::interop::AddBodyImpulseAtPoint,
            &synmer::interop::AddBodyAngularImpulse,
            &synmer::interop::ApplyBodyBuoyancyImpulse,
            &synmer::interop::SetBodyMotionType,
            &synmer::interop::GetBodyMotionType,
            &synmer::interop::SetBodyMotionQuality,
            &synmer::interop::GetBodyMotionQuality,
            &synmer::interop::GetPhysicsObjectLayerCount,
            &synmer::interop::GetPhysicsBroadPhaseLayerCount,
            &synmer::interop::GetPhysicsObjectLayerBroadPhaseLayer,
            &synmer::interop::SetPhysicsObjectLayerCollision,
            &synmer::interop::GetPhysicsObjectLayerCollision,
            &synmer::interop::SetPhysicsObjectVsBroadPhaseLayerCollision,
            &synmer::interop::GetPhysicsObjectVsBroadPhaseLayerCollision,
            &synmer::interop::GetPhysicsContactEventCount,
            &synmer::interop::GetPhysicsContactEvents,
            &synmer::interop::GetMouseRay,
            &synmer::interop::PhysicsRaycast,
            &synmer::interop::PhysicsRaycastAll,
            &synmer::interop::PhysicsCollidePoint,
            &synmer::interop::CreatePhysicsShape,
            &synmer::interop::GetSphereRadius,
            &synmer::interop::GetBoxHalfExtent,
            &synmer::interop::GetCapsuleHalfHeight,
            &synmer::interop::GetCapsuleRadius,
            &synmer::interop::GetCylinderHalfHeight,
            &synmer::interop::GetCylinderRadius,
            &synmer::interop::GetTriangleVertex1,
            &synmer::interop::GetTriangleVertex2,
            &synmer::interop::GetTriangleVertex3,
            &synmer::interop::GetPlaneNormal,
            &synmer::interop::GetPlaneConstant,
            &synmer::interop::CreateCompoundShape,
            &synmer::interop::GetCompoundChildCount,
            &synmer::interop::GetCompoundChild,
            &synmer::interop::GetBodyShape,
            &synmer::interop::SetRigidBodyShape,
            &synmer::interop::PhysicsCollideShape,
            &synmer::interop::PhysicsCastShape,
            &synmer::interop::GetJointInfo,
            &synmer::interop::SetJointEnabled,
            &synmer::interop::GetJointMotor,
            &synmer::interop::SetJointMotor,
            &synmer::interop::GetJointSettings,
            &synmer::interop::ConfigureJoint,
            &synmer::interop::GetJointConstraintPriority,
            &synmer::interop::SetJointConstraintPriority,
            &synmer::interop::GetJointNumVelocityStepsOverride,
            &synmer::interop::SetJointNumVelocityStepsOverride,
            &synmer::interop::GetJointNumPositionStepsOverride,
            &synmer::interop::SetJointNumPositionStepsOverride,
            &synmer::interop::GetJointDrawConstraintSize,
            &synmer::interop::SetJointDrawConstraintSize,
            &synmer::interop::GetJointUserData,
            &synmer::interop::SetJointUserData,
            &synmer::interop::GetJointPoint1,
            &synmer::interop::SetJointPoint1,
            &synmer::interop::GetJointPoint2,
            &synmer::interop::SetJointPoint2,
            &synmer::interop::GetJointLimits,
            &synmer::interop::SetJointLimits,
            &synmer::interop::GetJointDistance,
            &synmer::interop::SetJointDistance,
            &synmer::interop::GetJointLength,
            &synmer::interop::SetJointLength,
            &synmer::interop::GetJointLimitsSpringSettings,
            &synmer::interop::SetJointLimitsSpringSettings,
            &synmer::interop::GetJointMaxFrictionTorque,
            &synmer::interop::SetJointMaxFrictionTorque,
            &synmer::interop::GetJointMaxFrictionForce,
            &synmer::interop::SetJointMaxFrictionForce,
            &synmer::interop::GetJointMotorSettings,
            &synmer::interop::SetJointMotorSettings,
            &synmer::interop::GetJointSwingMotorSettings,
            &synmer::interop::SetJointSwingMotorSettings,
            &synmer::interop::GetJointTwistMotorSettings,
            &synmer::interop::SetJointTwistMotorSettings,
            &synmer::interop::GetJointHalfConeAngle,
            &synmer::interop::SetJointHalfConeAngle,
            &synmer::interop::GetJointNormalHalfConeAngle,
            &synmer::interop::SetJointNormalHalfConeAngle,
            &synmer::interop::GetJointPlaneHalfConeAngle,
            &synmer::interop::SetJointPlaneHalfConeAngle,
            &synmer::interop::GetJointTwistLimits,
            &synmer::interop::SetJointTwistLimits,
            &synmer::interop::GetJointTranslationLimits,
            &synmer::interop::SetJointTranslationLimits,
            &synmer::interop::GetJointRotationLimits,
            &synmer::interop::SetJointRotationLimits,
            &synmer::interop::GetJointAxisLimitsSpringSettings,
            &synmer::interop::SetJointAxisLimitsSpringSettings,
            &synmer::interop::GetJointMaxFriction,
            &synmer::interop::SetJointMaxFriction,
            &synmer::interop::GetJointAxisMotorSettings,
            &synmer::interop::SetJointAxisMotorSettings,
            &synmer::interop::GetJointMotorState,
            &synmer::interop::SetJointMotorState,
            &synmer::interop::GetJointSwingMotorState,
            &synmer::interop::SetJointSwingMotorState,
            &synmer::interop::GetJointTwistMotorState,
            &synmer::interop::SetJointTwistMotorState,
            &synmer::interop::GetJointAxisMotorState,
            &synmer::interop::SetJointAxisMotorState,
            &synmer::interop::GetJointTargetAngle,
            &synmer::interop::SetJointTargetAngle,
            &synmer::interop::GetJointTargetAngularVelocity,
            &synmer::interop::SetJointTargetAngularVelocity,
            &synmer::interop::GetJointTargetPosition,
            &synmer::interop::SetJointTargetPosition,
            &synmer::interop::GetJointTargetVelocity,
            &synmer::interop::SetJointTargetVelocity,
            &synmer::interop::GetJointTargetPositionCS,
            &synmer::interop::SetJointTargetPositionCS,
            &synmer::interop::GetJointTargetVelocityCS,
            &synmer::interop::SetJointTargetVelocityCS,
            &synmer::interop::GetJointTargetAngularVelocityCS,
            &synmer::interop::SetJointTargetAngularVelocityCS,
            &synmer::interop::GetJointTargetOrientationCS,
            &synmer::interop::SetJointTargetOrientationCS,
            &synmer::interop::SetJointBodies,
            &synmer::interop::SetJointConstraints,
            &synmer::interop::AudioSourcePlay,
            &synmer::interop::AudioSourceReplay,
            &synmer::interop::AudioSourceStop,
            &synmer::interop::AudioSourcePause,
            &synmer::interop::AudioSourceGetIsPlaying,
            &synmer::interop::AudioSourceSetLooping,
            &synmer::interop::AudioSourceGetLooping,
            &synmer::interop::AudioSourceSetVolume,
            &synmer::interop::AudioSourceGetVolume,
            &synmer::interop::AudioSourceSetPitch,
            &synmer::interop::AudioSourceGetPitch,
            &synmer::interop::AudioSourceSetTime,
            &synmer::interop::AudioSourceGetTime,
            &synmer::interop::AudioSourceSetSpatializationEnabled,
            &synmer::interop::AudioSourceGetSpatializationEnabled,
            &synmer::interop::AudioSourceSetAttenuationModel,
            &synmer::interop::AudioSourceGetAttenuationModel,
            &synmer::interop::AudioSourceSetRolloff,
            &synmer::interop::AudioSourceGetRolloff,
            &synmer::interop::AudioSourceSetMinDistance,
            &synmer::interop::AudioSourceGetMinDistance,
            &synmer::interop::AudioSourceSetMaxDistance,
            &synmer::interop::AudioSourceGetMaxDistance,
            &synmer::interop::AudioSourceSetDopplerFactor,
            &synmer::interop::AudioSourceGetDopplerFactor,
            &synmer::interop::AudioListenerSetEnabled,
            &synmer::interop::AudioListenerGetEnabled,
            &synmer::interop::DestroyEntity,
            &synmer::interop::IsEntityPendingDestroy,
            &synmer::interop::InstantiatePrefab,
            &synmer::interop::GetUIType,
            &synmer::interop::FindUIChild,
            &synmer::interop::GetUIChildCount,
            &synmer::interop::GetUIChild,
            &synmer::interop::CreateUINode,
            &synmer::interop::RemoveUINode,
            &synmer::interop::SetUIParent,
            &synmer::interop::SetUISiblingIndex,
            &synmer::interop::GetUIRectTransform,
            &synmer::interop::SetUIRectTransform,
            &synmer::interop::GetUIResolvedSize,
            &synmer::interop::GetCanvasReferenceResolution,
            &synmer::interop::SetCanvasReferenceResolution,
            &synmer::interop::GetCanvasSortOrder,
            &synmer::interop::SetCanvasSortOrder,
            &synmer::interop::GetUITextLength,
            &synmer::interop::GetUITextText,
            &synmer::interop::SetUITextText,
            &synmer::interop::GetUITextColor,
            &synmer::interop::SetUITextColor,
            &synmer::interop::GetUIImageTexture,
            &synmer::interop::SetUIImageTexture,
            &synmer::interop::GetUIImageColor,
            &synmer::interop::SetUIImageColor,
            &synmer::interop::GetUIImageUVRect,
            &synmer::interop::SetUIImageUVRect,
            &synmer::interop::GetUIImagePreserveAspect,
            &synmer::interop::SetUIImagePreserveAspect,
            &synmer::interop::GetUIInteraction,
            &synmer::interop::SetUIInteraction,
            &synmer::interop::GetUIButtonColor,
            &synmer::interop::SetUIButtonColor,
            &synmer::interop::GetUITextLayoutOptions,
            &synmer::interop::SetUITextLayoutOptions,
            &synmer::interop::MeasureUIText,
            &synmer::interop::GetUITextSize,
            &synmer::interop::GetUISelfLayout,
            &synmer::interop::SetUISelfLayout,
            &synmer::interop::GetUIGroupLayout,
            &synmer::interop::SetUIGroupLayout,
            &synmer::interop::CreateNavQueryFilter,
            &synmer::interop::GetNavAreaCost,
            &synmer::interop::SetNavAreaCost,
            &synmer::interop::GetNavIncludeFlags,
            &synmer::interop::SetNavIncludeFlags,
            &synmer::interop::GetNavExcludeFlags,
            &synmer::interop::SetNavExcludeFlags,
            &synmer::interop::GetNavPathStatus,
            &synmer::interop::GetNavPathPointCount,
            &synmer::interop::GetNavPathPoint,
            &synmer::interop::GetNavPathTraversalCount,
            &synmer::interop::GetNavPathTraversal,
            &synmer::interop::NavFindPath,
            &synmer::interop::NavAgentSetDestination,
            &synmer::interop::NavAgentStop,
            &synmer::interop::NavAgentGetMoveState,
            &synmer::interop::NavAgentGetPosition,
            &synmer::interop::NavAgentGetMaxSpeed,
            &synmer::interop::NavAgentSetMaxSpeed,
            &synmer::interop::NavAgentGetMaxAcceleration,
            &synmer::interop::NavAgentSetMaxAcceleration,
            &synmer::interop::NavAgentGetStoppingDistance,
            &synmer::interop::NavAgentSetStoppingDistance,
            &synmer::interop::NavAgentGetAvoidanceEnabled,
            &synmer::interop::NavAgentSetAvoidanceEnabled,
            &synmer::interop::NavSamplePosition,
            &synmer::interop::NavRaycast,
            &synmer::interop::NavAddObstacle,
            &synmer::interop::NavRemoveObstacle,
            &synmer::interop::NavSetLinkEnabled,
            &synmer::interop::NavGetObstacleEnabled,
            &synmer::interop::NavSetObstacleEnabled};
        csharpExports.registerNativeFunctions(&nativeFunctions);
    }
}
