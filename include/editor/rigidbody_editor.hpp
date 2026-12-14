#ifndef EDITOR_RIGIDBODY_EDITOR_H
#define EDITOR_RIGIDBODY_EDITOR_H

#include <component/rigidbody.hpp>
#include <editor/physics_shape_editor.hpp>
#include <script.hpp>

namespace synmer::editor
{
    // Edit-mode mutation on the main thread. Failure preserves the existing body.
    inline synmer::common::Result<void> RebuildRigidBodyMotionType(
        synmer::component::RigidBody &body, JPH::EMotionType motionType)
    {
        auto settings = body.GetSettings();
        if (motionType != JPH::EMotionType::Static &&
            !synmer::physics::IsMovingBodyShape(*settings.GetShape()))
            return std::unexpected("Select a shape that supports moving bodies before changing motion type");

        if (!settings.mAllowDynamicOrKinematic)
        {
            // Static bodies have no stored damping or velocity limits. Use creation defaults.
            const JPH::BodyCreationSettings defaults;
            settings.mLinearDamping = defaults.mLinearDamping;
            settings.mAngularDamping = defaults.mAngularDamping;
            settings.mMaxLinearVelocity = defaults.mMaxLinearVelocity;
            settings.mMaxAngularVelocity = defaults.mMaxAngularVelocity;
        }
        settings.mMotionType = motionType;
        settings.mAllowDynamicOrKinematic = false;
        auto &bodyInterface = synmer::physics::PhysicsManager::GetBodyInterface();
        auto *replacement = bodyInterface.CreateBody(settings);
        if (replacement == nullptr)
            return std::unexpected("Could not allocate the replacement rigid body");

        const auto oldBodyID = body.bodyID;
        body.Unload();
        body.bodyID = replacement->GetID();
        bodyInterface.AddBody(body.bodyID, JPH::EActivation::Activate);
        body.SetGravityFactor(settings.mGravityFactor);
        body.SetMotionQuality(settings.mMotionQuality);
        synmer::physics::PhysicsManager::RefreshBodyJoints(static_cast<entt::entity>(settings.mUserData));
        synmer::common::ScriptManager::GetPhysicsFunctions().rebindRigidBody(
            oldBodyID.GetIndexAndSequenceNumber(), body.bodyID.GetIndexAndSequenceNumber());
        return {};
    }
}

#endif
