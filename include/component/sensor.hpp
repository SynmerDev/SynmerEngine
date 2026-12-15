#ifndef SENSOR_H
#define SENSOR_H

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
    struct SensorData
    {
        synmer::common::AssetRef<synmer::physics::PhyscisShape> shape{synmer::common::BUILTIN_PHYSICS_SHAPE_BOX_ID};
        bool isStatic = true;
        JPH::EMotionQuality motionQuality = JPH::EMotionQuality::Discrete;
        JPH::ObjectLayer layer = synmer::physics::DefaultObjectLayers::NON_MOVING;

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"shape", "layer"}).Unsigneds({"shape"}).Booleans({"isStatic"}).Unsigneds({"motionQuality"}, UINT8_MAX).Unsigneds({"layer"}, UINT32_MAX).Result();
        }

        synmer::common::Result<void> Validate() const
        {
            if (motionQuality > JPH::EMotionQuality::LinearCast)
                return std::unexpected("invalid sensor motion quality");
            return {};
        }

        SensorData() = default;
        SensorData(const nlohmann::json &json)
            : shape(json["shape"].get<synmer::common::AssetHandle>()),
              isStatic(json.value("isStatic", true)),
              motionQuality(json.value("motionQuality", JPH::EMotionQuality::Discrete)),
              layer(json["layer"]) {}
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
            return {{"type", synmer::common::component_info::Sensor.jsonName},
                    {"isStatic", isStatic},
                    {"motionQuality", motionQuality},
                    {"layer", (int)layer},
                    {"shape", shape.Handle()}};
        }

    private:
        synmer::common::Result<void> validateResolvedAssets() const
        {
            if (!isStatic && shape.Get()->shapeRef->MustBeStatic())
                return std::unexpected("shape requires a static sensor");
            return {};
        }
    };

    class Sensor
    {
        Sensor() = default;

    public:
        JPH::BodyID bodyID;
        std::shared_ptr<synmer::physics::PhyscisShape> shapeAsset;

        Sensor(const Sensor &) = delete;
        Sensor &operator=(const Sensor &) = delete;

        Sensor(Sensor &&other) noexcept
            : bodyID(std::exchange(other.bodyID, JPH::BodyID{})), shapeAsset(std::move(other.shapeAsset)) {}

        Sensor &operator=(Sensor &&other) noexcept
        {
            if (this != &other)
            {
                Unload();
                bodyID = std::exchange(other.bodyID, JPH::BodyID{});
                shapeAsset = std::move(other.shapeAsset);
            }
            return *this;
        }

        static synmer::common::Result<Sensor> Create(entt::entity entity, const synmer::common::Transform &transform,
                                                     const SensorData &data)
        {
            Sensor body;
            body.shapeAsset = data.shape.Get();
            const glm::vec3 position = transform.GetGlobalPosition();
            const glm::quat rotation = transform.GetGlobalRotation();
            JPH::BodyCreationSettings settings(body.shapeAsset->shapeRef,
                                               synmer::math::ToJoltRVec3(position),
                                               synmer::math::ToJoltQuat(rotation),
                                               data.isStatic ? JPH::EMotionType::Static : JPH::EMotionType::Kinematic, data.layer);
            settings.mUserData = static_cast<uint64_t>(entity);
            settings.mIsSensor = true;
            settings.mAllowDynamicOrKinematic = true;
            // Sensors do not use mass for simulation; some shapes have no volume.
            settings.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
            settings.mMassPropertiesOverride.SetMassAndInertiaOfSolidBox(JPH::Vec3::sReplicate(1.0f), 1.0f);
            settings.mMotionQuality = data.motionQuality;
            body.bodyID = synmer::physics::PhysicsManager::GetBodyInterface().CreateAndAddBody(settings, JPH::EActivation::Activate);
            if (body.bodyID.IsInvalid())
                return std::unexpected("physics body capacity exceeded");
            return body;
        }

        JPH::BodyCreationSettings GetSettings() const
        {
            JPH::BodyLockRead lock(synmer::physics::PhysicsManager::GetPhysicsSystem().GetBodyLockInterface(), bodyID);
            SYNMER_FATAL_IF(!lock.Succeeded(), "Sensor is not loaded")
            return lock.GetBody().GetBodyCreationSettings();
        }

        void FillData(SensorData &data) const
        {
            const auto settings = GetSettings();
            data.isStatic = settings.mMotionType == JPH::EMotionType::Static;
            data.motionQuality = settings.mMotionQuality;
            data.layer = settings.mObjectLayer;
            data.shape.SetAsset(shapeAsset);
        }

        void SetShape(const JPH::ShapeRefC &shape)
        {
            synmer::physics::PhysicsManager::GetBodyInterface().SetShape(bodyID, shape.GetPtr(), false, JPH::EActivation::Activate);
        }

        void SetShapeAsset(std::shared_ptr<synmer::physics::PhyscisShape> shape)
        {
            SetShape(shape->shapeRef);
            shapeAsset = std::move(shape);
        }

        void Unload()
        {
            if (bodyID.IsInvalid())
                return;
            auto &interface = synmer::physics::PhysicsManager::GetBodyInterface();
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
            auto &interface = synmer::physics::PhysicsManager::GetBodyInterface();
            if (interface.IsAdded(bodyID))
                interface.SetPositionAndRotationWhenChanged(bodyID,
                                                            synmer::math::ToJoltRVec3(position),
                                                            synmer::math::ToJoltQuat(rotation), JPH::EActivation::Activate);
        }
    };
}

#endif
