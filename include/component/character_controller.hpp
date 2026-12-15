#ifndef CHARACTER_CONTROLLER_H
#define CHARACTER_CONTROLLER_H

#include <component.hpp>
#include <json_validation.hpp>
#include <physics/shape.hpp>
#include <asset/asset_manager.hpp>
#include <asset/asset_ref.hpp>
#include <component/transform.hpp>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/ShapeFilter.h>
#include <memory>
#include <math/glm_jolt.hpp>

namespace synmer::component
{
    struct CharacterControllerData
    {
        synmer::common::AssetRef<synmer::physics::PhyscisShape> shape{synmer::common::BUILTIN_PHYSICS_SHAPE_CAPSULE_ID};
        JPH::ObjectLayer layer = synmer::physics::DefaultObjectLayers::MOVING;
        float mass = 70.0f;
        float maxStrength = 100.0f;
        float maxSlopeAngleRadians = glm::radians(50.0f);
        float predictiveContactDistance = 0.1f;
        float characterPadding = 0.02f;
        bool createInnerBody = true;

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"shape"}).Unsigneds({"shape"}).Unsigneds({"layer"}, UINT32_MAX).Numbers({"mass", "maxStrength", "maxSlopeAngle", "predictiveContactDistance", "characterPadding"}).Booleans({"createInnerBody"}).Result();
        }

        synmer::common::Result<void> Validate() const
        {
            if (!std::isfinite(mass) || mass <= 0 || !std::isfinite(maxStrength) || maxStrength < 0 ||
                !std::isfinite(maxSlopeAngleRadians) || maxSlopeAngleRadians < 0 || maxSlopeAngleRadians > glm::half_pi<float>() ||
                !std::isfinite(predictiveContactDistance) || predictiveContactDistance < 0 ||
                !std::isfinite(characterPadding) || characterPadding < 0)
                return std::unexpected("invalid character controller settings");
            return {};
        }

        CharacterControllerData() = default;
        CharacterControllerData(const nlohmann::json &json)
            : shape(json["shape"].get<synmer::common::AssetHandle>()),
              layer(json.value("layer", synmer::physics::DefaultObjectLayers::MOVING))
        {
            mass = json.value("mass", mass);
            maxStrength = json.value("maxStrength", maxStrength);
            maxSlopeAngleRadians =
                glm::radians(json.value("maxSlopeAngle",
                                        glm::degrees(maxSlopeAngleRadians)));
            predictiveContactDistance = json.value("predictiveContactDistance", predictiveContactDistance);
            characterPadding = json.value("characterPadding", characterPadding);
            createInnerBody = json.value("createInnerBody", true);
        }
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
            return {{"type", synmer::common::component_info::CharacterController.jsonName},
                    {"layer", (int)layer},
                    {"mass", mass},
                    {"maxStrength", maxStrength},
                    {"maxSlopeAngle", glm::degrees(maxSlopeAngleRadians)},
                    {"predictiveContactDistance", predictiveContactDistance},
                    {"characterPadding", characterPadding},
                    {"createInnerBody", createInnerBody},
                    {"shape", shape.Handle()}};
        }

    private:
        synmer::common::Result<void> validateResolvedAssets() const
        {
            const auto &value = shape.Get()->shapeRef;
            if (!synmer::physics::IsMovingBodyShape(*value))
                return std::unexpected("shape is incompatible with a character controller");
            return {};
        }
    };

    class CharacterController
    {
        explicit CharacterController(const CharacterControllerData &componentData)
            : shapeAsset(componentData.shape.Get()),
              settings(new JPH::CharacterVirtualSettings()),
              layer(componentData.layer),
              desiredVelocity(JPH::Vec3::sZero()), verticalVelocity(0.0f)
        {
            settings->mMass = componentData.mass;
            settings->mMaxStrength = componentData.maxStrength;
            settings->mMaxSlopeAngle = componentData.maxSlopeAngleRadians;
            settings->mPredictiveContactDistance = componentData.predictiveContactDistance;
            settings->mCharacterPadding = componentData.characterPadding;
            if (componentData.createInnerBody)
                settings->mInnerBodyShape = shapeAsset->shapeRef;
            settings->mShape = shapeAsset->shapeRef;
            settings->mInnerBodyLayer = layer;
        }

    public:
        std::shared_ptr<synmer::physics::PhyscisShape> shapeAsset;
        JPH::Ref<JPH::CharacterVirtualSettings> settings;
        JPH::Ref<JPH::CharacterVirtual> character;
        JPH::ObjectLayer layer;
        JPH::Vec3 desiredVelocity;
        float verticalVelocity;

        CharacterController(const CharacterController &) = delete;
        CharacterController &operator=(const CharacterController &) = delete;
        CharacterController(CharacterController &&) noexcept = default;
        CharacterController &operator=(CharacterController &&) noexcept = default;

        static synmer::common::Result<CharacterController> Create(entt::entity entity, const synmer::common::Transform &transform,
                                                                  const CharacterControllerData &data)
        {
            CharacterController controller(data);
            controller.character = new JPH::CharacterVirtual(controller.settings,
                                                             synmer::math::ToJoltRVec3(transform.GetGlobalPosition()),
                                                             synmer::math::ToJoltQuat(transform.GetGlobalRotation()),
                                                             static_cast<uint64_t>(entity),
                                                             &synmer::physics::PhysicsManager::GetPhysicsSystem());
            if (data.createInnerBody && controller.character->GetInnerBodyID().IsInvalid())
                return std::unexpected("cannot create character inner body: physics body capacity exceeded");
            return controller;
        }

        ~CharacterController() {}

        void FillData(CharacterControllerData &data) const
        {
            data.layer = layer;
            data.mass = settings->mMass;
            data.maxStrength = settings->mMaxStrength;
            data.maxSlopeAngleRadians = settings->mMaxSlopeAngle;
            data.predictiveContactDistance = settings->mPredictiveContactDistance;
            data.characterPadding = settings->mCharacterPadding;
            data.createInnerBody = settings->mInnerBodyShape != nullptr;
            data.shape.SetAsset(shapeAsset);
        }

        void Unload()
        {
            character = nullptr;
        }

        void SetDesiredVelocity(const glm::vec3 &velocity)
        {
            if (velocity.y > 0.0f && desiredVelocity.GetY() <= 0.0f)
                verticalVelocity = velocity.y;
            desiredVelocity = synmer::math::ToJoltVec3(velocity);
        }

        glm::vec3 GetLinearVelocity() const
        {
            if (character == nullptr)
                return glm::vec3(0.0f);

            const JPH::Vec3 velocity = character->GetLinearVelocity();
            return synmer::math::ToGlm(velocity);
        }

        bool IsGrounded() const
        {
            return character != nullptr && character->GetGroundState() == JPH::CharacterBase::EGroundState::OnGround;
        }

        void FixedUpdate(float deltaTime)
        {
            if (character == nullptr)
                return;

            const JPH::Vec3 gravity = synmer::physics::PhysicsManager::GetPhysicsSystem().GetGravity();
            verticalVelocity += gravity.GetY() * deltaTime;
            if (IsGrounded() && verticalVelocity < 0.0f)
                verticalVelocity = 0.0f;

            JPH::Vec3 velocity(desiredVelocity.GetX(),
                               verticalVelocity,
                               desiredVelocity.GetZ());
            character->SetLinearVelocity(velocity);

            JPH::PhysicsSystem &physicsSystem = synmer::physics::PhysicsManager::GetPhysicsSystem();
            JPH::DefaultBroadPhaseLayerFilter broadPhaseFilter = physicsSystem.GetDefaultBroadPhaseLayerFilter(layer);
            JPH::DefaultObjectLayerFilter objectLayerFilter = physicsSystem.GetDefaultLayerFilter(layer);
            JPH::BodyFilter bodyFilter;
            JPH::ShapeFilter shapeFilter;
            character->Update(deltaTime, gravity, broadPhaseFilter, objectLayerFilter, bodyFilter, shapeFilter,
                              synmer::physics::PhysicsManager::GetTempAllocator());

            // A ceiling collision must also consume the jump velocity kept between steps.
            if (verticalVelocity > 0.0f)
                for (const auto &contact : character->GetActiveContacts())
                    if (contact.mHadCollision && !contact.mWasDiscarded && contact.mContactNormal.GetY() < 0.0f)
                    {
                        verticalVelocity = 0.0f;
                        velocity.SetY(0.0f);
                        character->SetLinearVelocity(velocity);
                        break;
                    }
        }

        void OnTransformed(synmer::common::Transform &transform)
        {
            if (character == nullptr)
                return;

            const glm::vec3 position = transform.GetGlobalPosition();
            const glm::quat rotation = transform.GetGlobalRotation();
            character->SetPosition(synmer::math::ToJoltRVec3(position));
            character->SetRotation(synmer::math::ToJoltQuat(rotation));
        }
    };
}

#endif
