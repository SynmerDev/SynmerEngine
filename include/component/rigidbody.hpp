#ifndef RIGIDBODY_H
#define RIGIDBODY_H

#include <component.hpp>
#include <json_validation.hpp>
#include <utility>
#include <physics/shape.hpp>
#include <asset/asset_manager.hpp>
#include <asset/asset_ref.hpp>
#include <component/transform.hpp>
#include <Jolt/Physics/Body/BodyLock.h>
#include <math/glm_jolt.hpp>

namespace synmer::component
{
    struct RigidBodyData
    {
        synmer::common::AssetRef<synmer::physics::PhyscisShape> shape{synmer::common::BUILTIN_PHYSICS_SHAPE_BOX_ID};
        JPH::EMotionType motionType = JPH::EMotionType::Dynamic;
        JPH::EMotionQuality motionQuality = JPH::EMotionQuality::Discrete;
        JPH::ObjectLayer layer = synmer::physics::DefaultObjectLayers::MOVING;
        float friction = 0.2f;
        float restitution = 0.0f;
        float gravityFactor = 1.0f;
        bool interpolate = false;
        bool hasMassOverride = false;
        float mass = 0.0f;

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"shape", "motionType", "layer", "friction", "restitution"}).Unsigneds({"shape"}).Unsigneds({"motionType", "motionQuality"}, UINT8_MAX).Unsigneds({"layer"}, UINT32_MAX).Numbers({"friction", "restitution", "gravityFactor", "mass"}).Booleans({"interpolate"}).Result();
        }

        synmer::common::Result<void> Validate() const
        {
            if (motionType > JPH::EMotionType::Dynamic || motionQuality > JPH::EMotionQuality::LinearCast)
                return std::unexpected("invalid rigid body motion settings");
            if (!std::isfinite(friction) || friction < 0 || !std::isfinite(restitution) || restitution < 0 || restitution > 1 ||
                !std::isfinite(gravityFactor))
                return std::unexpected("invalid rigid body friction, restitution or gravity factor");
            if (hasMassOverride && (!std::isfinite(mass) || mass <= 0))
                return std::unexpected("rigidbody requires positive mass override");
            return {};
        }

        RigidBodyData() = default;
        RigidBodyData(const nlohmann::json &json)
            : shape(json["shape"].get<synmer::common::AssetHandle>()), motionType(json["motionType"]),
              motionQuality(json.value("motionQuality", JPH::EMotionQuality::Discrete)),
              layer(json["layer"]), friction(json["friction"]), restitution(json["restitution"]),
              gravityFactor(json.value("gravityFactor", 1.0f)), interpolate(json.value("interpolate", false)),
              hasMassOverride(json.contains("mass")),
              mass(hasMassOverride ? json["mass"].get<float>() : 0.0f) {}
        synmer::common::Result<void> ValidateAssets() const
        {
            return shape.Get() ? synmer::common::Result<void>{} : synmer::common::AssetManager::ValidatePhysicsShape(shape.Handle());
        }
        void ConstructAssetLoadBatch(synmer::common::LoadBatch &batch) const
        {
            if (!shape.Get())
                batch[synmer::common::ASSET_PHYSICS_SHAPE].insert(shape.Handle());
        }
        synmer::common::Result<void> LoadAssets()
        {
            if (!shape.Get())
            {
                auto loaded = synmer::common::AssetManager::LoadPhysicsShape(shape.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                shape.Resolve(std::move(*loaded));
            }
            return validateResolvedAssets();
        }
        synmer::common::Result<void> ResolveAssets(const synmer::common::BatchResult &loaded)
        {
            if (!shape.Get())
                shape.Resolve(*loaded.physicsShapes.at(shape.Handle()));
            return validateResolvedAssets();
        }

        nlohmann::json ToJSON() const
        {
            nlohmann::json json = {{"type", synmer::common::component_info::RigidBody.jsonName},
                                   {"motionType", motionType},
                                   {"motionQuality", motionQuality},
                                   {"layer", (int)layer},
                                   {"friction", friction},
                                   {"restitution", restitution},
                                   {"gravityFactor", gravityFactor},
                                   {"shape", shape.Handle()},
                                   {"interpolate", interpolate}};
            if (hasMassOverride)
                json["mass"] = mass;
            return json;
        }

    private:
        synmer::common::Result<void> validateResolvedAssets() const
        {
            const auto &value = shape.Get()->shapeRef;
            if (motionType != JPH::EMotionType::Static && !synmer::physics::IsMovingBodyShape(*value))
                return std::unexpected("shape is incompatible with a moving rigid body");
            return {};
        }
    };

    class RigidBody
    {
        RigidBody() = default;

    public:
        JPH::BodyID bodyID;
        std::shared_ptr<synmer::physics::PhyscisShape> shapeAsset;

        RigidBody(const RigidBody &) = delete;
        RigidBody &operator=(const RigidBody &) = delete;

        RigidBody(RigidBody &&other) noexcept
            : bodyID(std::exchange(other.bodyID, JPH::BodyID{})), shapeAsset(std::move(other.shapeAsset)),
              hasMassOverride(other.hasMassOverride),
              mass(other.mass),
              staticMotionQuality(other.staticMotionQuality),
              staticGravityFactor(other.staticGravityFactor), interpolation(other.interpolation) {}

        RigidBody &operator=(RigidBody &&other) noexcept
        {
            if (this != &other)
            {
                Unload();
                bodyID = std::exchange(other.bodyID, JPH::BodyID{});
                shapeAsset = std::move(other.shapeAsset);
                hasMassOverride = other.hasMassOverride;
                mass = other.mass;
                staticMotionQuality = other.staticMotionQuality;
                staticGravityFactor = other.staticGravityFactor;
                interpolation = other.interpolation;
            }
            return *this;
        }

        static synmer::common::Result<RigidBody> Create(entt::entity entity, const synmer::common::Transform &transform,
                                                        const RigidBodyData &data)
        {
            RigidBody body;
            body.shapeAsset = data.shape.Get();
            const glm::vec3 position = transform.GetGlobalPosition();
            const glm::quat rotation = transform.GetGlobalRotation();
            JPH::BodyCreationSettings settings(body.shapeAsset->shapeRef,
                                               synmer::math::ToJoltRVec3(position),
                                               synmer::math::ToJoltQuat(rotation), data.motionType, data.layer);
            settings.mUserData = static_cast<uint64_t>(entity);
            settings.mFriction = data.friction;
            settings.mRestitution = data.restitution;
            settings.mMotionQuality = data.motionQuality;
            settings.mGravityFactor = data.gravityFactor;
            body.hasMassOverride = data.hasMassOverride;
            body.mass = data.mass;
            body.staticMotionQuality = data.motionQuality;
            body.staticGravityFactor = data.gravityFactor;
            body.interpolation.enabled = data.interpolate;
            body.ResetInterpolation(position, rotation);
            body.applyMassOverride(settings);
            body.bodyID = synmer::physics::PhysicsManager::GetBodyInterface().CreateAndAddBody(settings, JPH::EActivation::Activate);
            if (body.bodyID.IsInvalid())
                return std::unexpected("physics body capacity exceeded");
            return body;
        }

        // A transient snapshot for export/editor use, with authoring intent restored.
        JPH::BodyCreationSettings GetSettings() const
        {
            JPH::BodyLockRead lock(synmer::physics::PhysicsManager::GetPhysicsSystem().GetBodyLockInterface(), bodyID);
            SYNMER_FATAL_IF(!lock.Succeeded(), "RigidBody is not loaded")
            auto settings = lock.GetBody().GetBodyCreationSettings();
            if (!settings.mAllowDynamicOrKinematic)
            {
                settings.mMotionQuality = staticMotionQuality;
                settings.mGravityFactor = staticGravityFactor;
            }
            applyMassOverride(settings);
            return settings;
        }

        void FillData(RigidBodyData &data) const
        {
            const auto settings = GetSettings();
            data.motionType = settings.mMotionType;
            data.motionQuality = settings.mMotionQuality;
            data.layer = settings.mObjectLayer;
            data.friction = settings.mFriction;
            data.restitution = settings.mRestitution;
            data.gravityFactor = settings.mGravityFactor;
            data.interpolate = interpolation.enabled;
            data.hasMassOverride = hasMassOverride;
            data.mass = mass;
            data.shape.SetAsset(shapeAsset);
        }

        bool IsInterpolationEnabled() const { return interpolation.enabled; }

        void SetInterpolationEnabled(bool enabled)
        {
            interpolation.enabled = enabled;
            JPH::RVec3 position;
            JPH::Quat rotation;
            synmer::physics::PhysicsManager::GetBodyInterface().GetPositionAndRotation(bodyID, position, rotation);
            ResetInterpolation(synmer::math::ToGlm(position), synmer::math::ToGlm(rotation));
        }

        // Call after a teleport, including native changes made directly through Jolt.
        void ResetInterpolation(const glm::vec3 &position, const glm::quat &rotation)
        {
            interpolation.previousPosition = interpolation.currentPosition = position;
            interpolation.previousRotation = interpolation.currentRotation = rotation;
        }

        void RecordPhysicsPose(const glm::vec3 &position, const glm::quat &rotation)
        {
            if (!interpolation.enabled)
                return;
            interpolation.previousPosition = interpolation.currentPosition;
            interpolation.previousRotation = interpolation.currentRotation;
            interpolation.currentPosition = position;
            interpolation.currentRotation = rotation;
        }

        glm::mat4 GetPresentationMatrix(const synmer::common::Transform &transform, float alpha) const
        {
            if (!interpolation.enabled)
                return transform.model;
            const auto position = glm::mix(interpolation.previousPosition, interpolation.currentPosition, alpha);
            const auto rotation = glm::slerp(interpolation.previousRotation, interpolation.currentRotation, alpha);
            // Apply a world-space rigid offset, preserving the model's scale and shear.
            return glm::translate(glm::mat4(1.0f), position) *
                   glm::mat4_cast(rotation * glm::inverse(transform.GetGlobalRotation())) *
                   glm::translate(glm::mat4(1.0f), -transform.GetGlobalPosition()) * transform.model;
        }

        synmer::common::Result<void> SetShape(const JPH::ShapeRefC &shape)
        {
            auto settings = GetSettings();
            if (settings.GetShape() == shape.GetPtr())
                return {};

            const bool hasVolume = synmer::physics::IsMovingBodyShape(*shape);
            if (settings.mMotionType != JPH::EMotionType::Static && !hasVolume)
                return std::unexpected("Shape is incompatible with this rigid body");

            const auto entity = static_cast<entt::entity>(settings.mUserData);
            synmer::physics::PhysicsManager::SuspendBodyJoints(entity);
            synmer::physics::PhysicsManager::GetBodyInterface().SetShape(bodyID, shape.GetPtr(), false, JPH::EActivation::Activate);
            if (hasVolume && settings.mAllowDynamicOrKinematic)
            {
                settings.SetShape(shape.GetPtr());
                applyMassProperties(settings);
            }
            synmer::physics::PhysicsManager::RefreshBodyJoints(entity);
            return {};
        }

        bool HasMassOverride() const { return hasMassOverride; }
        float GetMassOverride() const { return mass; }

        void SetMassOverride(bool enabled, float value)
        {
            hasMassOverride = enabled;
            mass = value;
            const auto settings = GetSettings();
            if (settings.mMotionType != JPH::EMotionType::Static)
                applyMassProperties(settings);
        }

        void SetGravityFactor(float factor)
        {
            staticGravityFactor = factor;
            synmer::physics::PhysicsManager::GetBodyInterface().SetGravityFactor(bodyID, factor);
        }

        void SetMotionQuality(JPH::EMotionQuality quality)
        {
            staticMotionQuality = quality;
            synmer::physics::PhysicsManager::GetBodyInterface().SetMotionQuality(bodyID, quality);
        }

        synmer::common::Result<void> SetShapeAsset(std::shared_ptr<synmer::physics::PhyscisShape> shape)
        {
            if (auto result = SetShape(shape->shapeRef); !result)
                return result;
            shapeAsset = std::move(shape);
            return {};
        }

        void Unload()
        {
            if (bodyID.IsInvalid())
                return;
            auto &interface = synmer::physics::PhysicsManager::GetBodyInterface();
            synmer::physics::PhysicsManager::SuspendBodyJoints(static_cast<entt::entity>(interface.GetUserData(bodyID)));
            interface.RemoveBody(bodyID);
            interface.DestroyBody(bodyID);
            bodyID = JPH::BodyID();
        }

        void OnTransformed(const synmer::common::Transform &transform)
        {
            if (bodyID.IsInvalid() || synmer::physics::PhysicsManager::GetInstance() == nullptr)
                return;
            const glm::vec3 position = transform.GetGlobalPosition();
            const glm::quat rotation = transform.GetGlobalRotation();
            ResetInterpolation(position, rotation);
            auto &interface = synmer::physics::PhysicsManager::GetBodyInterface();
            if (interface.IsAdded(bodyID))
                interface.SetPositionAndRotationWhenChanged(bodyID,
                                                            synmer::math::ToJoltRVec3(position),
                                                            synmer::math::ToJoltQuat(rotation), JPH::EActivation::Activate);
        }

    private:
        // Jolt stores the resulting mass, not whether it was explicitly overridden.
        bool hasMassOverride = false;
        float mass = 0.0f;

        // Initially static bodies have no MotionProperties in Jolt. Preserve these
        // settings for serialization even though they do not affect a static body.
        JPH::EMotionQuality staticMotionQuality = JPH::EMotionQuality::Discrete;
        float staticGravityFactor = 1.0f;

        struct InterpolationState
        {
            bool enabled = false;
            glm::vec3 previousPosition{0.0f};
            glm::vec3 currentPosition{0.0f};
            glm::quat previousRotation{1.0f, 0.0f, 0.0f, 0.0f};
            glm::quat currentRotation{1.0f, 0.0f, 0.0f, 0.0f};
        } interpolation;

        void applyMassProperties(const JPH::BodyCreationSettings &settings)
        {
            JPH::BodyLockWrite lock(synmer::physics::PhysicsManager::GetPhysicsSystem().GetBodyLockInterface(), bodyID);
            if (lock.Succeeded())
                lock.GetBody().GetMotionPropertiesUnchecked()->SetMassProperties(settings.mAllowedDOFs, settings.GetMassProperties());
        }

        void applyMassOverride(JPH::BodyCreationSettings &settings) const
        {
            settings.mOverrideMassProperties = hasMassOverride
                                                   ? JPH::EOverrideMassProperties::CalculateInertia
                                                   : JPH::EOverrideMassProperties::CalculateMassAndInertia;
            if (hasMassOverride)
                settings.mMassPropertiesOverride.mMass = mass;
        }
    };
}

#endif
