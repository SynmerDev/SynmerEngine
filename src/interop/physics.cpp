#include <component/joint.hpp>
#include <component/rigidbody.hpp>
#include <component/sensor.hpp>
#include <interop/physics.hpp>
#include <input.hpp>
#include <physics/physics.hpp>
#include <physics/shape.hpp>
#include <render/camera_manager.hpp>
#include <scene.hpp>
#include <algorithm>
#include <vector>
#include <math/glm_interop.hpp>
#include <math/jolt_interop.hpp>

namespace synmer::interop
{
    using synmer::math::ToInterop;
    using synmer::math::ToJoltQuat;
    using synmer::math::ToJoltRVec3;
    using synmer::math::ToJoltVec3;

    static JPH::BodyID ToBodyID(uint32_t bodyID)
    {
        return JPH::BodyID(bodyID);
    }

    static JPH::EActivation ToActivation(int32_t activation)
    {
        return activation == 0 ? JPH::EActivation::Activate : JPH::EActivation::DontActivate;
    }

    static JPH::ShapeRefC CreateJoltShape(int32_t shapeType, const void *shapeParams)
    {
        if (shapeParams == nullptr)
            return nullptr;

        switch (static_cast<synmer::physics::PhyscisShapeType>(shapeType))
        {
        case synmer::physics::PHYSICS_SHAPE_SPHERE:
        {
            const auto *shape = static_cast<const NativeSphereShape *>(shapeParams);
            return new JPH::SphereShape(shape->Radius);
        }
        case synmer::physics::PHYSICS_SHAPE_BOX:
        {
            const auto *shape = static_cast<const NativeBoxShape *>(shapeParams);
            const auto extent = ToJoltVec3(shape->HalfExtent);
            return new JPH::BoxShape(extent, std::min(JPH::cDefaultConvexRadius, extent.ReduceMin()));
        }
        case synmer::physics::PHYSICS_SHAPE_CAPSULE:
        {
            const auto *shape = static_cast<const NativeCapsuleShape *>(shapeParams);
            if (shape->HalfHeight == 0)
                return new JPH::SphereShape(shape->Radius);
            return new JPH::CapsuleShape(shape->HalfHeight, shape->Radius);
        }
        case synmer::physics::PHYSICS_SHAPE_CYLINDER:
        {
            const auto *shape = static_cast<const NativeCylinderShape *>(shapeParams);
            const float convexRadius = std::min({JPH::cDefaultConvexRadius, shape->HalfHeight, shape->Radius});
            return new JPH::CylinderShape(shape->HalfHeight, shape->Radius, convexRadius);
        }
        case synmer::physics::PHYSICS_SHAPE_TRIANGLE:
        {
            const auto *shape = static_cast<const NativeTriangleShape *>(shapeParams);
            return new JPH::TriangleShape(ToJoltVec3(shape->V1), ToJoltVec3(shape->V2), ToJoltVec3(shape->V3));
        }
        case synmer::physics::PHYSICS_SHAPE_PLANE:
        {
            const auto *shape = static_cast<const NativePlaneShape *>(shapeParams);
            return new JPH::PlaneShape(JPH::Plane(ToJoltVec3(shape->Normal), shape->Constant));
        }
        default:
            return nullptr;
        }
    }

    ShapeReference *SYNMER_INTEROP_CDECL CreatePhysicsShape(int32_t shapeType, const void *parameters)
    {
        return ShapeReference::Create(CreateJoltShape(shapeType, parameters));
    }

    float SYNMER_INTEROP_CDECL GetSphereRadius(const ShapeReference *reference)
    {
        return static_cast<const JPH::SphereShape *>((*reference)->GetPtr())->GetRadius();
    }

    void SYNMER_INTEROP_CDECL GetBoxHalfExtent(const ShapeReference *reference, Vector3<float> *value)
    {
        *value = ToInterop(static_cast<const JPH::BoxShape *>((*reference)->GetPtr())->GetHalfExtent());
    }

    float SYNMER_INTEROP_CDECL GetCapsuleHalfHeight(const ShapeReference *reference)
    {
        // Jolt represents a capsule with zero half-height as a sphere.
        if ((**reference)->GetSubType() == JPH::EShapeSubType::Sphere)
            return 0.0f;
        return static_cast<const JPH::CapsuleShape *>((*reference)->GetPtr())->GetHalfHeightOfCylinder();
    }

    float SYNMER_INTEROP_CDECL GetCapsuleRadius(const ShapeReference *reference)
    {
        if ((**reference)->GetSubType() == JPH::EShapeSubType::Sphere)
            return GetSphereRadius(reference);
        return static_cast<const JPH::CapsuleShape *>((*reference)->GetPtr())->GetRadius();
    }

    float SYNMER_INTEROP_CDECL GetCylinderHalfHeight(const ShapeReference *reference)
    {
        return static_cast<const JPH::CylinderShape *>((*reference)->GetPtr())->GetHalfHeight();
    }

    float SYNMER_INTEROP_CDECL GetCylinderRadius(const ShapeReference *reference)
    {
        return static_cast<const JPH::CylinderShape *>((*reference)->GetPtr())->GetRadius();
    }

    void SYNMER_INTEROP_CDECL GetTriangleVertex1(const ShapeReference *reference, Vector3<float> *value)
    {
        *value = ToInterop(static_cast<const JPH::TriangleShape *>((*reference)->GetPtr())->GetVertex1());
    }

    void SYNMER_INTEROP_CDECL GetTriangleVertex2(const ShapeReference *reference, Vector3<float> *value)
    {
        *value = ToInterop(static_cast<const JPH::TriangleShape *>((*reference)->GetPtr())->GetVertex2());
    }

    void SYNMER_INTEROP_CDECL GetTriangleVertex3(const ShapeReference *reference, Vector3<float> *value)
    {
        *value = ToInterop(static_cast<const JPH::TriangleShape *>((*reference)->GetPtr())->GetVertex3());
    }

    void SYNMER_INTEROP_CDECL GetPlaneNormal(const ShapeReference *reference, Vector3<float> *value)
    {
        *value = ToInterop(static_cast<const JPH::PlaneShape *>((*reference)->GetPtr())->GetPlane().GetNormal());
    }

    float SYNMER_INTEROP_CDECL GetPlaneConstant(const ShapeReference *reference)
    {
        return static_cast<const JPH::PlaneShape *>((*reference)->GetPtr())->GetPlane().GetConstant();
    }

    ShapeReference *SYNMER_INTEROP_CDECL CreateCompoundShape(const NativeCompoundChild *children, uint32_t count)
    {
        if (!children || count < 2)
            return nullptr;
        JPH::StaticCompoundShapeSettings settings;
        for (uint32_t i = 0; i < count; ++i)
        {
            if (!children[i].Shape || !(**children[i].Shape))
                return nullptr;
            const auto rotation = ToJoltQuat(children[i].Rotation);
            if (!std::isfinite(rotation.LengthSq()) || rotation.LengthSq() < 1.0e-12f ||
                !std::isfinite(children[i].Position.x) || !std::isfinite(children[i].Position.y) || !std::isfinite(children[i].Position.z))
                return nullptr;
            settings.AddShape(ToJoltVec3(children[i].Position), rotation.Normalized(), (**children[i].Shape).GetPtr());
        }
        auto result = settings.Create();
        return result.HasError() ? nullptr : ShapeReference::Create(result.Get());
    }

    uint32_t SYNMER_INTEROP_CDECL GetCompoundChildCount(const ShapeReference *reference)
    {
        return static_cast<const JPH::CompoundShape *>((*reference)->GetPtr())->GetNumSubShapes();
    }

    ShapeReference *SYNMER_INTEROP_CDECL GetCompoundChild(const ShapeReference *reference, uint32_t index, Vector3<float> *position, Quaternion<float> *rotation, int32_t *type)
    {
        const auto *compound = static_cast<const JPH::CompoundShape *>((*reference)->GetPtr());
        if (index >= compound->GetNumSubShapes())
            return nullptr;
        const auto &child = compound->GetSubShape(index);
        const auto q = child.GetRotation();
        *position = ToInterop(child.GetPositionCOM() + compound->GetCenterOfMass() - q * child.mShape->GetCenterOfMass());
        *rotation = ToInterop(q);
        const auto shapeType = synmer::physics::GetPhysicsShapeType(child.mShape->GetSubType());
        *type = shapeType ? static_cast<int32_t>(*shapeType) : -1;
        return ShapeReference::Create(child.mShape);
    }

    ShapeReference *SYNMER_INTEROP_CDECL GetBodyShape(uint32_t bodyID, int32_t *shapeType)
    {
        const auto shape = synmer::physics::PhysicsManager::GetBodyInterface().GetShape(ToBodyID(bodyID));
        if (shape == nullptr)
            return nullptr;
        const auto type = synmer::physics::GetPhysicsShapeType(shape->GetSubType());
        *shapeType = type ? static_cast<int32_t>(*type) : -1;
        return ShapeReference::Create(shape);
    }

    int32_t SYNMER_INTEROP_CDECL SetRigidBodyShape(uint32_t entity, uint32_t bodyID, const ShapeReference *reference)
    {
        auto *body = synmer::common::SceneManager::GetInstance()->registry.try_get<synmer::component::RigidBody>(static_cast<entt::entity>(entity));
        if (!body || body->bodyID != ToBodyID(bodyID))
            return 0;
        return body->SetShape(**reference) ? 1 : 0;
    }

    uint32_t SYNMER_INTEROP_CDECL GetRigidBodyBodyID(uint32_t entity)
    {
        auto *scene = synmer::common::SceneManager::GetInstance();
        entt::entity ent = static_cast<entt::entity>(entity);
        if (!scene->registry.valid(ent) || !scene->registry.all_of<synmer::component::RigidBody>(ent))
            return JPH::BodyID::cInvalidBodyID;

        return scene->registry.get<synmer::component::RigidBody>(ent).bodyID.GetIndexAndSequenceNumber();
    }

    uint32_t SYNMER_INTEROP_CDECL GetSensorBodyID(uint32_t entity)
    {
        auto *scene = synmer::common::SceneManager::GetInstance();
        entt::entity ent = static_cast<entt::entity>(entity);
        if (!scene->registry.valid(ent) || !scene->registry.all_of<synmer::component::Sensor>(ent))
            return JPH::BodyID::cInvalidBodyID;

        return scene->registry.get<synmer::component::Sensor>(ent).bodyID.GetIndexAndSequenceNumber();
    }

    void SYNMER_INTEROP_CDECL ActivateBody(uint32_t bodyID)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().ActivateBody(ToBodyID(bodyID));
    }

    void SYNMER_INTEROP_CDECL DeactivateBody(uint32_t bodyID)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().DeactivateBody(ToBodyID(bodyID));
    }

    int32_t SYNMER_INTEROP_CDECL IsBodyActive(uint32_t bodyID)
    {
        return synmer::physics::PhysicsManager::GetBodyInterface().IsActive(ToBodyID(bodyID)) ? 1 : 0;
    }

    void SYNMER_INTEROP_CDECL SetBodyObjectLayer(uint32_t bodyID, uint32_t objectLayer)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().SetObjectLayer(ToBodyID(bodyID), static_cast<JPH::ObjectLayer>(objectLayer));
    }

    uint32_t SYNMER_INTEROP_CDECL GetBodyObjectLayer(uint32_t bodyID)
    {
        return synmer::physics::PhysicsManager::GetBodyInterface().GetObjectLayer(ToBodyID(bodyID));
    }

    void SYNMER_INTEROP_CDECL SetBodyRestitution(uint32_t bodyID, float restitution)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().SetRestitution(ToBodyID(bodyID), restitution);
    }

    float SYNMER_INTEROP_CDECL GetBodyRestitution(uint32_t bodyID)
    {
        return synmer::physics::PhysicsManager::GetBodyInterface().GetRestitution(ToBodyID(bodyID));
    }

    void SYNMER_INTEROP_CDECL SetBodyFriction(uint32_t bodyID, float friction)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().SetFriction(ToBodyID(bodyID), friction);
    }

    float SYNMER_INTEROP_CDECL GetBodyFriction(uint32_t bodyID)
    {
        return synmer::physics::PhysicsManager::GetBodyInterface().GetFriction(ToBodyID(bodyID));
    }

    void SYNMER_INTEROP_CDECL SetBodyGravityFactor(uint32_t bodyID, float gravityFactor)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().SetGravityFactor(ToBodyID(bodyID), gravityFactor);
    }

    float SYNMER_INTEROP_CDECL GetBodyGravityFactor(uint32_t bodyID)
    {
        return synmer::physics::PhysicsManager::GetBodyInterface().GetGravityFactor(ToBodyID(bodyID));
    }

    void SYNMER_INTEROP_CDECL GetBodyCenterOfMassPosition(uint32_t bodyID, Vector3<float> *position)
    {
        const JPH::RVec3 value = synmer::physics::PhysicsManager::GetBodyInterface().GetCenterOfMassPosition(ToBodyID(bodyID));
        *position = ToInterop(JPH::Vec3(value));
    }

    void SYNMER_INTEROP_CDECL MoveKinematicBody(uint32_t bodyID, const Vector3<float> *targetPosition, const Quaternion<float> *targetRotation, float deltaTime)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().MoveKinematic(ToBodyID(bodyID), ToJoltRVec3(*targetPosition), ToJoltQuat(*targetRotation).Normalized(), deltaTime);
    }

    void SYNMER_INTEROP_CDECL SetBodyLinearAndAngularVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity, const Vector3<float> *angularVelocity)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().SetLinearAndAngularVelocity(ToBodyID(bodyID), ToJoltVec3(*linearVelocity), ToJoltVec3(*angularVelocity));
    }

    void SYNMER_INTEROP_CDECL GetBodyLinearAndAngularVelocity(uint32_t bodyID, Vector3<float> *linearVelocity, Vector3<float> *angularVelocity)
    {
        JPH::Vec3 linear;
        JPH::Vec3 angular;
        synmer::physics::PhysicsManager::GetBodyInterface().GetLinearAndAngularVelocity(ToBodyID(bodyID), linear, angular);
        *linearVelocity = ToInterop(linear);
        *angularVelocity = ToInterop(angular);
    }

    void SYNMER_INTEROP_CDECL SetBodyLinearVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().SetLinearVelocity(ToBodyID(bodyID), ToJoltVec3(*linearVelocity));
    }

    void SYNMER_INTEROP_CDECL GetBodyLinearVelocity(uint32_t bodyID, Vector3<float> *linearVelocity)
    {
        *linearVelocity = ToInterop(synmer::physics::PhysicsManager::GetBodyInterface().GetLinearVelocity(ToBodyID(bodyID)));
    }

    void SYNMER_INTEROP_CDECL AddBodyLinearVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().AddLinearVelocity(ToBodyID(bodyID), ToJoltVec3(*linearVelocity));
    }

    void SYNMER_INTEROP_CDECL AddBodyLinearAndAngularVelocity(uint32_t bodyID, const Vector3<float> *linearVelocity, const Vector3<float> *angularVelocity)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().AddLinearAndAngularVelocity(ToBodyID(bodyID), ToJoltVec3(*linearVelocity), ToJoltVec3(*angularVelocity));
    }

    void SYNMER_INTEROP_CDECL SetBodyAngularVelocity(uint32_t bodyID, const Vector3<float> *angularVelocity)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().SetAngularVelocity(ToBodyID(bodyID), ToJoltVec3(*angularVelocity));
    }

    void SYNMER_INTEROP_CDECL GetBodyAngularVelocity(uint32_t bodyID, Vector3<float> *angularVelocity)
    {
        *angularVelocity = ToInterop(synmer::physics::PhysicsManager::GetBodyInterface().GetAngularVelocity(ToBodyID(bodyID)));
    }

    void SYNMER_INTEROP_CDECL GetBodyPointVelocity(uint32_t bodyID, const Vector3<float> *point, Vector3<float> *velocity)
    {
        *velocity = ToInterop(synmer::physics::PhysicsManager::GetBodyInterface().GetPointVelocity(ToBodyID(bodyID), ToJoltRVec3(*point)));
    }

    void SYNMER_INTEROP_CDECL AddBodyForce(uint32_t bodyID, const Vector3<float> *force, int32_t activation)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().AddForce(ToBodyID(bodyID), ToJoltVec3(*force), ToActivation(activation));
    }

    void SYNMER_INTEROP_CDECL AddBodyForceAtPoint(uint32_t bodyID, const Vector3<float> *force, const Vector3<float> *point, int32_t activation)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().AddForce(ToBodyID(bodyID), ToJoltVec3(*force), ToJoltRVec3(*point), ToActivation(activation));
    }

    void SYNMER_INTEROP_CDECL AddBodyTorque(uint32_t bodyID, const Vector3<float> *torque, int32_t activation)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().AddTorque(ToBodyID(bodyID), ToJoltVec3(*torque), ToActivation(activation));
    }

    void SYNMER_INTEROP_CDECL AddBodyForceAndTorque(uint32_t bodyID, const Vector3<float> *force, const Vector3<float> *torque, int32_t activation)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().AddForceAndTorque(ToBodyID(bodyID), ToJoltVec3(*force), ToJoltVec3(*torque), ToActivation(activation));
    }

    void SYNMER_INTEROP_CDECL AddBodyImpulse(uint32_t bodyID, const Vector3<float> *impulse)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().AddImpulse(ToBodyID(bodyID), ToJoltVec3(*impulse));
    }

    void SYNMER_INTEROP_CDECL AddBodyImpulseAtPoint(uint32_t bodyID, const Vector3<float> *impulse, const Vector3<float> *point)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().AddImpulse(ToBodyID(bodyID), ToJoltVec3(*impulse), ToJoltRVec3(*point));
    }

    void SYNMER_INTEROP_CDECL AddBodyAngularImpulse(uint32_t bodyID, const Vector3<float> *angularImpulse)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().AddAngularImpulse(ToBodyID(bodyID), ToJoltVec3(*angularImpulse));
    }

    int32_t SYNMER_INTEROP_CDECL ApplyBodyBuoyancyImpulse(uint32_t bodyID, const Vector3<float> *surfacePosition, const Vector3<float> *surfaceNormal, float buoyancy, float linearDrag, float angularDrag, const Vector3<float> *fluidVelocity, const Vector3<float> *gravity, float deltaTime)
    {
        return synmer::physics::PhysicsManager::GetBodyInterface().ApplyBuoyancyImpulse(ToBodyID(bodyID), ToJoltRVec3(*surfacePosition), ToJoltVec3(*surfaceNormal), buoyancy, linearDrag, angularDrag, ToJoltVec3(*fluidVelocity), ToJoltVec3(*gravity), deltaTime) ? 1 : 0;
    }

    int32_t SYNMER_INTEROP_CDECL SetBodyMotionType(uint32_t bodyID, int32_t motionType, int32_t activation)
    {
        return synmer::physics::PhysicsManager::SetMotionType(ToBodyID(bodyID), static_cast<JPH::EMotionType>(motionType), ToActivation(activation)) ? 1 : 0;
    }

    int32_t SYNMER_INTEROP_CDECL GetBodyMotionType(uint32_t bodyID)
    {
        return static_cast<int32_t>(synmer::physics::PhysicsManager::GetBodyInterface().GetMotionType(ToBodyID(bodyID)));
    }

    void SYNMER_INTEROP_CDECL SetBodyMotionQuality(uint32_t bodyID, int32_t motionQuality)
    {
        synmer::physics::PhysicsManager::GetBodyInterface().SetMotionQuality(ToBodyID(bodyID), static_cast<JPH::EMotionQuality>(motionQuality));
    }

    int32_t SYNMER_INTEROP_CDECL GetBodyMotionQuality(uint32_t bodyID)
    {
        return static_cast<int32_t>(synmer::physics::PhysicsManager::GetBodyInterface().GetMotionQuality(ToBodyID(bodyID)));
    }

    uint32_t SYNMER_INTEROP_CDECL GetPhysicsObjectLayerCount()
    {
        return synmer::physics::PhysicsManager::GetConfig().objectLayerCount;
    }

    uint32_t SYNMER_INTEROP_CDECL GetPhysicsBroadPhaseLayerCount()
    {
        return synmer::physics::PhysicsManager::GetConfig().broadPhaseLayerCount;
    }

    uint32_t SYNMER_INTEROP_CDECL GetPhysicsObjectLayerBroadPhaseLayer(uint32_t objectLayer)
    {
        const synmer::physics::PhysicsConfig &config = synmer::physics::PhysicsManager::GetConfig();
        if (objectLayer >= config.objectLayerCount)
            return 0;

        return config.objectToBroadPhase[objectLayer].GetValue();
    }

    void SYNMER_INTEROP_CDECL SetPhysicsObjectLayerCollision(uint32_t layer1, uint32_t layer2, int32_t shouldCollide)
    {
        synmer::physics::PhysicsManager::SetObjectLayerCollision(static_cast<JPH::ObjectLayer>(layer1), static_cast<JPH::ObjectLayer>(layer2), shouldCollide != 0);
    }

    int32_t SYNMER_INTEROP_CDECL GetPhysicsObjectLayerCollision(uint32_t layer1, uint32_t layer2)
    {
        const synmer::physics::PhysicsConfig &config = synmer::physics::PhysicsManager::GetConfig();
        if (layer1 >= config.objectLayerCount || layer2 >= config.objectLayerCount)
            return 0;

        return config.objectLayerPairs[layer1][layer2] ? 1 : 0;
    }

    void SYNMER_INTEROP_CDECL SetPhysicsObjectVsBroadPhaseLayerCollision(uint32_t objectLayer, uint32_t broadPhaseLayer, int32_t shouldCollide)
    {
        synmer::physics::PhysicsManager::SetObjectVsBroadPhaseLayerCollision(static_cast<JPH::ObjectLayer>(objectLayer), JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(broadPhaseLayer)), shouldCollide != 0);
    }

    int32_t SYNMER_INTEROP_CDECL GetPhysicsObjectVsBroadPhaseLayerCollision(uint32_t objectLayer, uint32_t broadPhaseLayer)
    {
        const synmer::physics::PhysicsConfig &config = synmer::physics::PhysicsManager::GetConfig();
        if (objectLayer >= config.objectLayerCount || broadPhaseLayer >= config.broadPhaseLayerCount)
            return 0;

        return config.objectVsBroadPhaseLayerPairs[objectLayer][broadPhaseLayer] ? 1 : 0;
    }

    static ContactEvent ToInterop(const synmer::physics::ContactEvent &event)
    {
        return ContactEvent{
            static_cast<int32_t>(event.type),
            event.entity1,
            event.entity2,
            event.bodyID1.GetIndexAndSequenceNumber(),
            event.bodyID2.GetIndexAndSequenceNumber(),
            event.subShapeID1.GetValue(),
            event.subShapeID2.GetValue(),
            ToInterop(JPH::Vec3(event.point1)),
            ToInterop(JPH::Vec3(event.point2)),
            ToInterop(event.normal),
            event.penetrationDepth,
            event.isSensor ? 1 : 0};
    }

    uint32_t SYNMER_INTEROP_CDECL GetPhysicsContactEventCount()
    {
        return synmer::physics::PhysicsManager::GetContactEventCount();
    }

    uint32_t SYNMER_INTEROP_CDECL GetPhysicsContactEvents(ContactEvent *events, uint32_t maxEvents)
    {
        if (events == nullptr || maxEvents == 0)
            return 0;

        std::vector<synmer::physics::ContactEvent> physicsEvents(maxEvents);
        const uint32_t eventCount = synmer::physics::PhysicsManager::GetContactEvents(physicsEvents.data(), maxEvents);
        for (uint32_t i = 0; i < eventCount; ++i)
            events[i] = ToInterop(physicsEvents[i]);

        return eventCount;
    }

    static RaycastHit ToInterop(const synmer::physics::RaycastHit &hit)
    {
        const uint32_t bodyID = hit.bodyID.GetIndexAndSequenceNumber();
        return RaycastHit{
            hit.entity,
            bodyID,
            hit.subShapeID.GetValue(),
            ToInterop(JPH::Vec3(hit.point)),
            ToInterop(hit.normal),
            hit.distance,
            hit.fraction,
            hit.isSensor ? 1 : 0};
    }

    static CollidePointHit ToInterop(const synmer::physics::CollidePointHit &hit)
    {
        const uint32_t bodyID = hit.bodyID.GetIndexAndSequenceNumber();
        return CollidePointHit{
            hit.entity,
            bodyID,
            hit.subShapeID.GetValue(),
            hit.isSensor ? 1 : 0};
    }

    static CollideShapeHit ToInterop(const synmer::physics::CollideShapeHit &hit)
    {
        const uint32_t bodyID = hit.bodyID.GetIndexAndSequenceNumber();
        return CollideShapeHit{
            hit.entity,
            bodyID,
            hit.subShapeID1.GetValue(),
            hit.subShapeID2.GetValue(),
            ToInterop(hit.contactPointOn1),
            ToInterop(hit.contactPointOn2),
            ToInterop(hit.penetrationAxis),
            hit.penetrationDepth,
            hit.isSensor ? 1 : 0};
    }

    static ShapeCastHit ToInterop(const synmer::physics::ShapeCastHit &hit)
    {
        const uint32_t bodyID = hit.bodyID.GetIndexAndSequenceNumber();
        return ShapeCastHit{
            hit.entity,
            bodyID,
            hit.subShapeID1.GetValue(),
            hit.subShapeID2.GetValue(),
            ToInterop(hit.contactPointOn1),
            ToInterop(hit.contactPointOn2),
            ToInterop(hit.penetrationAxis),
            hit.penetrationDepth,
            hit.distance,
            hit.fraction,
            hit.isBackFaceHit ? 1 : 0,
            hit.isSensor ? 1 : 0};
    }

    int32_t SYNMER_INTEROP_CDECL GetMouseRay(Vector3<float> *origin, Vector3<float> *direction)
    {
        *origin = {};
        *direction = {};
        const auto mouse = synmer::common::InputManager::GetMouseViewportPosition();
        if (!mouse)
            return 0;
        const auto camera = synmer::render::CameraManager::GetInstance()->GetLogicalCameraInfo();
        auto point = camera.invProjection * glm::vec4(2 * mouse->x - 1, 2 * mouse->y - 1, 0, 1);
        point /= point.w;
        const auto ray = glm::normalize(glm::vec3(camera.invView * glm::vec4(glm::vec3(point), 0)));
        *origin = ToInterop(glm::vec3(camera.viewPos));
        *direction = ToInterop(ray);
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL PhysicsRaycast(const Vector3<float> *origin, const Vector3<float> *direction, float maxDistance, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, uint32_t ignoreEntity, int32_t includeSensors, RaycastHit *hit)
    {
        if (origin == nullptr || direction == nullptr || hit == nullptr)
            return 0;

        synmer::physics::RaycastHit physicsHit;
        if (!synmer::physics::PhysicsManager::Raycast(ToJoltRVec3(*origin), ToJoltVec3(*direction), maxDistance, physicsHit, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors != 0))
            return 0;

        *hit = ToInterop(physicsHit);
        return 1;
    }

    uint32_t SYNMER_INTEROP_CDECL PhysicsRaycastAll(const Vector3<float> *origin, const Vector3<float> *direction, float maxDistance, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, uint32_t ignoreEntity, int32_t includeSensors, RaycastHit *hits, uint32_t maxHits)
    {
        if (origin == nullptr || direction == nullptr || hits == nullptr || maxHits == 0)
            return 0;

        std::vector<synmer::physics::RaycastHit> physicsHits(maxHits);
        const uint32_t hitCount = synmer::physics::PhysicsManager::RaycastAll(ToJoltRVec3(*origin), ToJoltVec3(*direction), maxDistance, physicsHits.data(), maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors != 0);
        for (uint32_t i = 0; i < hitCount; ++i)
            hits[i] = ToInterop(physicsHits[i]);

        return hitCount;
    }

    uint32_t SYNMER_INTEROP_CDECL PhysicsCollidePoint(const Vector3<float> *point, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, uint32_t ignoreEntity, int32_t includeSensors, CollidePointHit *hits, uint32_t maxHits)
    {
        if (point == nullptr || hits == nullptr || maxHits == 0)
            return 0;

        std::vector<synmer::physics::CollidePointHit> physicsHits(maxHits);
        const uint32_t hitCount = synmer::physics::PhysicsManager::CollidePoint(ToJoltRVec3(*point), physicsHits.data(), maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors != 0);
        for (uint32_t i = 0; i < hitCount; ++i)
            hits[i] = ToInterop(physicsHits[i]);

        return hitCount;
    }

    uint32_t SYNMER_INTEROP_CDECL PhysicsCollideShape(const ShapeReference *shape, const Vector3<float> *position, const Quaternion<float> *rotation, const Vector3<float> *scale, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, uint32_t ignoreEntity, int32_t includeSensors, CollideShapeHit *hits, uint32_t maxHits)
    {
        if (shape == nullptr || position == nullptr || rotation == nullptr || scale == nullptr || hits == nullptr || maxHits == 0)
            return 0;

        std::vector<synmer::physics::CollideShapeHit> physicsHits(maxHits);
        const uint32_t hitCount = synmer::physics::PhysicsManager::CollideShape((*shape)->GetPtr(), ToJoltVec3(*scale), ToJoltRVec3(*position), ToJoltQuat(*rotation).Normalized(), physicsHits.data(), maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors != 0);
        for (uint32_t i = 0; i < hitCount; ++i)
            hits[i] = ToInterop(physicsHits[i]);

        return hitCount;
    }

    uint32_t SYNMER_INTEROP_CDECL PhysicsCastShape(const ShapeReference *shape, const Vector3<float> *position, const Quaternion<float> *rotation, const Vector3<float> *scale, const Vector3<float> *direction, float maxDistance, uint32_t broadPhaseLayerMask, uint32_t objectLayerMask, uint32_t ignoreEntity, int32_t includeSensors, ShapeCastHit *hits, uint32_t maxHits)
    {
        if (shape == nullptr || position == nullptr || rotation == nullptr || scale == nullptr || direction == nullptr || hits == nullptr || maxHits == 0)
            return 0;

        std::vector<synmer::physics::ShapeCastHit> physicsHits(maxHits);
        const uint32_t hitCount = synmer::physics::PhysicsManager::CastShape((*shape)->GetPtr(), ToJoltVec3(*scale), ToJoltRVec3(*position), ToJoltQuat(*rotation).Normalized(), ToJoltVec3(*direction), maxDistance, physicsHits.data(), maxHits, broadPhaseLayerMask, objectLayerMask, ignoreEntity, includeSensors != 0);
        for (uint32_t i = 0; i < hitCount; ++i)
            hits[i] = ToInterop(physicsHits[i]);

        return hitCount;
    }

    static synmer::component::Joint *FindJoint(uint32_t entity, int32_t type)
    {
        return synmer::component::FindJoint(synmer::common::SceneManager::GetInstance()->registry,
                                            static_cast<entt::entity>(entity), static_cast<synmer::common::ComponentType>(type));
    }

    int32_t SYNMER_INTEROP_CDECL GetJointInfo(uint32_t entity, int32_t type, JointInfo *info)
    {
        auto *joint = FindJoint(entity, type);
        if (!joint || !info)
            return 0;
        const auto &data = joint->GetReferences();
        *info = {type, joint->GetCommonSettings().mEnabled, joint->GetConstraint() != nullptr,
                 static_cast<uint32_t>(data.body1), static_cast<uint32_t>(data.body2),
                 static_cast<uint32_t>(data.joint1), static_cast<uint32_t>(data.joint2)};
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL SetJointEnabled(uint32_t entity, int32_t type, int32_t enabled)
    {
        auto *joint = FindJoint(entity, type);
        if (!joint)
            return 0;
        joint->SetEnabled(enabled != 0);
        return 1;
    }

    template <typename Visitor>
    static int32_t VisitJoint(uint32_t entity, int32_t type, Visitor &&visit)
    {
        return synmer::component::VisitJoint<int32_t>(synmer::common::SceneManager::GetInstance()->registry,
                                                      static_cast<entt::entity>(entity), static_cast<synmer::common::ComponentType>(type), visit);
    }

    template <typename Visitor>
    static int32_t VisitMotorJoint(uint32_t entity, int32_t type, Visitor &&visit)
    {
        return VisitJoint(entity, type, [&]<typename Joint>(Joint &joint) -> int32_t
                          {
            if constexpr (Joint::SettingsType::HasMotor)
                return visit(joint);
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointMotor(uint32_t entity, int32_t type, JointMotor *motor)
    {
        if (!motor)
            return 0;
        return VisitMotorJoint(entity, type, [&](auto &joint)
                               {
            const auto &m = joint.GetData().GetMotor();
            for (int i = 0; i < 6; ++i) motor->states[i] = static_cast<int32_t>(m.states[i]);
            motor->targetPosition = ToInterop(m.targetPosition);
            motor->targetOrientation = ToInterop(m.targetOrientation);
            motor->targetVelocity = ToInterop(m.targetVelocity);
            motor->targetAngularVelocity = ToInterop(m.targetAngularVelocity);
            return 1; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointMotor(uint32_t entity, int32_t type, const JointMotor *motor)
    {
        if (!motor)
            return 0;
        return VisitMotorJoint(entity, type, [&](auto &joint)
                               {
            synmer::component::JointMotorData m;
            for (int i = 0; i < 6; ++i) m.states[i] = static_cast<JPH::EMotorState>(motor->states[i]);
            m.targetPosition = ToJoltVec3(motor->targetPosition);
            m.targetOrientation = ToJoltQuat(motor->targetOrientation);
            m.targetVelocity = ToJoltVec3(motor->targetVelocity);
            m.targetAngularVelocity = ToJoltVec3(motor->targetAngularVelocity);
            return int32_t(joint.SetMotor(m).has_value()); });
    }

    static JointCommonSettings ToInterop(const synmer::component::JointCommonSettings &s)
    {
        return {s.mEnabled, s.mConstraintPriority, s.mNumVelocityStepsOverride,
                s.mNumPositionStepsOverride, s.mDrawConstraintSize, s.mUserData};
    }

    static synmer::component::JointCommonSettings ToNative(const JointCommonSettings &s)
    {
        synmer::component::JointCommonSettings value;
        value.mEnabled = s.enabled != 0;
        value.mConstraintPriority = s.constraintPriority;
        value.mNumVelocityStepsOverride = s.numVelocityStepsOverride;
        value.mNumPositionStepsOverride = s.numPositionStepsOverride;
        value.mDrawConstraintSize = s.drawConstraintSize;
        value.mUserData = s.userData;
        return value;
    }

    static JointSpringSettings ToInterop(const JPH::SpringSettings &s)
    {
        return {static_cast<int32_t>(s.mMode), s.mFrequency, s.mDamping};
    }
    static JPH::SpringSettings ToNative(const JointSpringSettings &s)
    {
        return {static_cast<JPH::ESpringMode>(s.mode), s.frequency, s.damping};
    }
    static JointMotorSettings ToInterop(const JPH::MotorSettings &s)
    {
        return {ToInterop(s.mSpringSettings), s.mMinForceLimit, s.mMaxForceLimit, s.mMinTorqueLimit, s.mMaxTorqueLimit};
    }
    static JPH::MotorSettings ToNative(const JointMotorSettings &s)
    {
        JPH::MotorSettings value;
        value.mSpringSettings = ToNative(s.springSettings);
        value.mMinForceLimit = s.minForceLimit;
        value.mMaxForceLimit = s.maxForceLimit;
        value.mMinTorqueLimit = s.minTorqueLimit;
        value.mMaxTorqueLimit = s.maxTorqueLimit;
        return value;
    }

    static FixedJointSettings ReadSettings(const synmer::component::FixedJointData &data)
    {
        FixedJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = ToInterop(s.mPoint1);
        out.axisX1 = ToInterop(s.mAxisX1);
        out.axisY1 = ToInterop(s.mAxisY1);
        out.point2 = ToInterop(s.mPoint2);
        out.axisX2 = ToInterop(s.mAxisX2);
        out.axisY2 = ToInterop(s.mAxisY2);
        return out;
    }

    static void WriteSettings(const FixedJointSettings &value, synmer::component::FixedJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = ToJoltRVec3(value.point1);
        s.mAxisX1 = ToJoltVec3(value.axisX1);
        s.mAxisY1 = ToJoltVec3(value.axisY1);
        s.mPoint2 = ToJoltRVec3(value.point2);
        s.mAxisX2 = ToJoltVec3(value.axisX2);
        s.mAxisY2 = ToJoltVec3(value.axisY2);
    }

    static PointJointSettings ReadSettings(const synmer::component::PointJointData &data)
    {
        PointJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = ToInterop(s.mPoint1);
        out.point2 = ToInterop(s.mPoint2);
        return out;
    }

    static void WriteSettings(const PointJointSettings &value, synmer::component::PointJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = ToJoltRVec3(value.point1);
        s.mPoint2 = ToJoltRVec3(value.point2);
    }

    static HingeJointSettings ReadSettings(const synmer::component::HingeJointData &data)
    {
        HingeJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = ToInterop(s.mPoint1);
        out.hingeAxis1 = ToInterop(s.mHingeAxis1);
        out.normalAxis1 = ToInterop(s.mNormalAxis1);
        out.point2 = ToInterop(s.mPoint2);
        out.hingeAxis2 = ToInterop(s.mHingeAxis2);
        out.normalAxis2 = ToInterop(s.mNormalAxis2);
        out.limitsMin = s.mLimitsMin;
        out.limitsMax = s.mLimitsMax;
        out.limitsSpringSettings = ToInterop(s.mLimitsSpringSettings);
        out.maxFrictionTorque = s.mMaxFrictionTorque;
        out.motorSettings = ToInterop(s.mMotorSettings);
        return out;
    }

    static void WriteSettings(const HingeJointSettings &value, synmer::component::HingeJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = ToJoltRVec3(value.point1);
        s.mHingeAxis1 = ToJoltVec3(value.hingeAxis1);
        s.mNormalAxis1 = ToJoltVec3(value.normalAxis1);
        s.mPoint2 = ToJoltRVec3(value.point2);
        s.mHingeAxis2 = ToJoltVec3(value.hingeAxis2);
        s.mNormalAxis2 = ToJoltVec3(value.normalAxis2);
        s.mLimitsMin = value.limitsMin;
        s.mLimitsMax = value.limitsMax;
        s.mLimitsSpringSettings = ToNative(value.limitsSpringSettings);
        s.mMaxFrictionTorque = value.maxFrictionTorque;
        s.mMotorSettings = ToNative(value.motorSettings);
    }

    static SliderJointSettings ReadSettings(const synmer::component::SliderJointData &data)
    {
        SliderJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = ToInterop(s.mPoint1);
        out.sliderAxis1 = ToInterop(s.mSliderAxis1);
        out.normalAxis1 = ToInterop(s.mNormalAxis1);
        out.point2 = ToInterop(s.mPoint2);
        out.sliderAxis2 = ToInterop(s.mSliderAxis2);
        out.normalAxis2 = ToInterop(s.mNormalAxis2);
        out.limitsMin = s.mLimitsMin;
        out.limitsMax = s.mLimitsMax;
        out.limitsSpringSettings = ToInterop(s.mLimitsSpringSettings);
        out.maxFrictionForce = s.mMaxFrictionForce;
        out.motorSettings = ToInterop(s.mMotorSettings);
        return out;
    }

    static void WriteSettings(const SliderJointSettings &value, synmer::component::SliderJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = ToJoltRVec3(value.point1);
        s.mSliderAxis1 = ToJoltVec3(value.sliderAxis1);
        s.mNormalAxis1 = ToJoltVec3(value.normalAxis1);
        s.mPoint2 = ToJoltRVec3(value.point2);
        s.mSliderAxis2 = ToJoltVec3(value.sliderAxis2);
        s.mNormalAxis2 = ToJoltVec3(value.normalAxis2);
        s.mLimitsMin = value.limitsMin;
        s.mLimitsMax = value.limitsMax;
        s.mLimitsSpringSettings = ToNative(value.limitsSpringSettings);
        s.mMaxFrictionForce = value.maxFrictionForce;
        s.mMotorSettings = ToNative(value.motorSettings);
    }

    static DistanceJointSettings ReadSettings(const synmer::component::DistanceJointData &data)
    {
        DistanceJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = ToInterop(s.mPoint1);
        out.point2 = ToInterop(s.mPoint2);
        out.minDistance = s.mMinDistance;
        out.maxDistance = s.mMaxDistance;
        out.limitsSpringSettings = ToInterop(s.mLimitsSpringSettings);
        return out;
    }

    static void WriteSettings(const DistanceJointSettings &value, synmer::component::DistanceJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = ToJoltRVec3(value.point1);
        s.mPoint2 = ToJoltRVec3(value.point2);
        s.mMinDistance = value.minDistance;
        s.mMaxDistance = value.maxDistance;
        s.mLimitsSpringSettings = ToNative(value.limitsSpringSettings);
    }

    static ConeJointSettings ReadSettings(const synmer::component::ConeJointData &data)
    {
        ConeJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.point1 = ToInterop(s.mPoint1);
        out.twistAxis1 = ToInterop(s.mTwistAxis1);
        out.point2 = ToInterop(s.mPoint2);
        out.twistAxis2 = ToInterop(s.mTwistAxis2);
        out.halfConeAngle = s.mHalfConeAngle;
        return out;
    }

    static void WriteSettings(const ConeJointSettings &value, synmer::component::ConeJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPoint1 = ToJoltRVec3(value.point1);
        s.mTwistAxis1 = ToJoltVec3(value.twistAxis1);
        s.mPoint2 = ToJoltRVec3(value.point2);
        s.mTwistAxis2 = ToJoltVec3(value.twistAxis2);
        s.mHalfConeAngle = value.halfConeAngle;
    }

    static SwingTwistJointSettings ReadSettings(const synmer::component::SwingTwistJointData &data)
    {
        SwingTwistJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.position1 = ToInterop(s.mPosition1);
        out.twistAxis1 = ToInterop(s.mTwistAxis1);
        out.planeAxis1 = ToInterop(s.mPlaneAxis1);
        out.position2 = ToInterop(s.mPosition2);
        out.twistAxis2 = ToInterop(s.mTwistAxis2);
        out.planeAxis2 = ToInterop(s.mPlaneAxis2);
        out.swingType = static_cast<int32_t>(s.mSwingType);
        out.normalHalfConeAngle = s.mNormalHalfConeAngle;
        out.planeHalfConeAngle = s.mPlaneHalfConeAngle;
        out.twistMinAngle = s.mTwistMinAngle;
        out.twistMaxAngle = s.mTwistMaxAngle;
        out.maxFrictionTorque = s.mMaxFrictionTorque;
        out.swingMotorSettings = ToInterop(s.mSwingMotorSettings);
        out.twistMotorSettings = ToInterop(s.mTwistMotorSettings);
        return out;
    }

    static void WriteSettings(const SwingTwistJointSettings &value, synmer::component::SwingTwistJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPosition1 = ToJoltRVec3(value.position1);
        s.mTwistAxis1 = ToJoltVec3(value.twistAxis1);
        s.mPlaneAxis1 = ToJoltVec3(value.planeAxis1);
        s.mPosition2 = ToJoltRVec3(value.position2);
        s.mTwistAxis2 = ToJoltVec3(value.twistAxis2);
        s.mPlaneAxis2 = ToJoltVec3(value.planeAxis2);
        s.mSwingType = static_cast<JPH::ESwingType>(value.swingType);
        s.mNormalHalfConeAngle = value.normalHalfConeAngle;
        s.mPlaneHalfConeAngle = value.planeHalfConeAngle;
        s.mTwistMinAngle = value.twistMinAngle;
        s.mTwistMaxAngle = value.twistMaxAngle;
        s.mMaxFrictionTorque = value.maxFrictionTorque;
        s.mSwingMotorSettings = ToNative(value.swingMotorSettings);
        s.mTwistMotorSettings = ToNative(value.twistMotorSettings);
    }

    static SixDOFJointSettings ReadSettings(const synmer::component::SixDOFJointData &data)
    {
        SixDOFJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.position1 = ToInterop(s.mPosition1);
        out.axisX1 = ToInterop(s.mAxisX1);
        out.axisY1 = ToInterop(s.mAxisY1);
        out.position2 = ToInterop(s.mPosition2);
        out.axisX2 = ToInterop(s.mAxisX2);
        out.axisY2 = ToInterop(s.mAxisY2);
        for (int i = 0; i < 6; ++i)
            out.maxFriction[i] = s.mMaxFriction[i];
        out.swingType = static_cast<int32_t>(s.mSwingType);
        for (int i = 0; i < 6; ++i)
            out.limitMin[i] = s.mLimitMin[i];
        for (int i = 0; i < 6; ++i)
            out.limitMax[i] = s.mLimitMax[i];
        for (int i = 0; i < 3; ++i)
            out.limitsSpringSettings[i] = ToInterop(s.mLimitsSpringSettings[i]);
        for (int i = 0; i < 6; ++i)
            out.motorSettings[i] = ToInterop(s.mMotorSettings[i]);
        return out;
    }

    static void WriteSettings(const SixDOFJointSettings &value, synmer::component::SixDOFJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mPosition1 = ToJoltRVec3(value.position1);
        s.mAxisX1 = ToJoltVec3(value.axisX1);
        s.mAxisY1 = ToJoltVec3(value.axisY1);
        s.mPosition2 = ToJoltRVec3(value.position2);
        s.mAxisX2 = ToJoltVec3(value.axisX2);
        s.mAxisY2 = ToJoltVec3(value.axisY2);
        for (int i = 0; i < 6; ++i)
            s.mMaxFriction[i] = value.maxFriction[i];
        s.mSwingType = static_cast<JPH::ESwingType>(value.swingType);
        for (int i = 0; i < 6; ++i)
            s.mLimitMin[i] = value.limitMin[i];
        for (int i = 0; i < 6; ++i)
            s.mLimitMax[i] = value.limitMax[i];
        for (int i = 0; i < 3; ++i)
            s.mLimitsSpringSettings[i] = ToNative(value.limitsSpringSettings[i]);
        for (int i = 0; i < 6; ++i)
            s.mMotorSettings[i] = ToNative(value.motorSettings[i]);
    }

    static GearJointSettings ReadSettings(const synmer::component::GearJointData &data)
    {
        GearJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        out.joint1 = static_cast<uint32_t>(data.joint1);
        out.joint2 = static_cast<uint32_t>(data.joint2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.hingeAxis1 = ToInterop(s.mHingeAxis1);
        out.hingeAxis2 = ToInterop(s.mHingeAxis2);
        out.ratio = s.mRatio;
        return out;
    }

    static void WriteSettings(const GearJointSettings &value, synmer::component::GearJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        data.joint1 = static_cast<entt::entity>(value.joint1);
        data.joint2 = static_cast<entt::entity>(value.joint2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mHingeAxis1 = ToJoltVec3(value.hingeAxis1);
        s.mHingeAxis2 = ToJoltVec3(value.hingeAxis2);
        s.mRatio = value.ratio;
    }

    static RackAndPinionJointSettings ReadSettings(const synmer::component::RackAndPinionJointData &data)
    {
        RackAndPinionJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        out.joint1 = static_cast<uint32_t>(data.joint1);
        out.joint2 = static_cast<uint32_t>(data.joint2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.hingeAxis = ToInterop(s.mHingeAxis);
        out.sliderAxis = ToInterop(s.mSliderAxis);
        out.ratio = s.mRatio;
        return out;
    }

    static void WriteSettings(const RackAndPinionJointSettings &value, synmer::component::RackAndPinionJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        data.joint1 = static_cast<entt::entity>(value.joint1);
        data.joint2 = static_cast<entt::entity>(value.joint2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mHingeAxis = ToJoltVec3(value.hingeAxis);
        s.mSliderAxis = ToJoltVec3(value.sliderAxis);
        s.mRatio = value.ratio;
    }

    static PulleyJointSettings ReadSettings(const synmer::component::PulleyJointData &data)
    {
        PulleyJointSettings out{};
        out.body1 = static_cast<uint32_t>(data.body1);
        out.body2 = static_cast<uint32_t>(data.body2);
        const auto &s = data.settings;
        out.common = ToInterop(s);
        out.bodyPoint1 = ToInterop(s.mBodyPoint1);
        out.fixedPoint1 = ToInterop(s.mFixedPoint1);
        out.bodyPoint2 = ToInterop(s.mBodyPoint2);
        out.fixedPoint2 = ToInterop(s.mFixedPoint2);
        out.ratio = s.mRatio;
        out.minLength = s.mMinLength;
        out.maxLength = s.mMaxLength;
        return out;
    }

    static void WriteSettings(const PulleyJointSettings &value, synmer::component::PulleyJointData &data)
    {
        data.body1 = static_cast<entt::entity>(value.body1);
        data.body2 = static_cast<entt::entity>(value.body2);
        auto &s = data.settings;
        static_cast<synmer::component::JointCommonSettings &>(s) = ToNative(value.common);
        s.mBodyPoint1 = ToJoltRVec3(value.bodyPoint1);
        s.mFixedPoint1 = ToJoltRVec3(value.fixedPoint1);
        s.mBodyPoint2 = ToJoltRVec3(value.bodyPoint2);
        s.mFixedPoint2 = ToJoltRVec3(value.fixedPoint2);
        s.mRatio = value.ratio;
        s.mMinLength = value.minLength;
        s.mMaxLength = value.maxLength;
    }

    int32_t SYNMER_INTEROP_CDECL GetJointSettings(uint32_t entity, int32_t type, void *settings)
    {
        if (!settings)
            return 0;
        return VisitJoint(entity, type, [&](const auto &joint)
                          {
            using Settings = decltype(ReadSettings(joint.GetData()));
            *static_cast<Settings *>(settings) = ReadSettings(joint.GetData());
            return 1; });
    }

    int32_t SYNMER_INTEROP_CDECL ConfigureJoint(uint32_t entity, int32_t type, const void *settings)
    {
        if (!settings)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint)
                          {
            auto data = joint.GetData();
            using Settings = decltype(ReadSettings(data));
            WriteSettings(*static_cast<const Settings *>(settings), data);
            return joint.ApplyData(data).has_value(); });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointConstraintPriority(uint32_t entity, int32_t type, uint32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetConstraintPriority(); })
            {
                const auto result = joint.GetConstraintPriority();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointConstraintPriority(uint32_t entity, int32_t type, uint32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetConstraintPriority(value); })
                return joint.SetConstraintPriority(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointNumVelocityStepsOverride(uint32_t entity, int32_t type, uint32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetNumVelocityStepsOverride(); })
            {
                const auto result = joint.GetNumVelocityStepsOverride();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointNumVelocityStepsOverride(uint32_t entity, int32_t type, uint32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetNumVelocityStepsOverride(value); })
                return joint.SetNumVelocityStepsOverride(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointNumPositionStepsOverride(uint32_t entity, int32_t type, uint32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetNumPositionStepsOverride(); })
            {
                const auto result = joint.GetNumPositionStepsOverride();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointNumPositionStepsOverride(uint32_t entity, int32_t type, uint32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetNumPositionStepsOverride(value); })
                return joint.SetNumPositionStepsOverride(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointDrawConstraintSize(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetDrawConstraintSize(); })
            {
                const auto result = joint.GetDrawConstraintSize();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointDrawConstraintSize(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetDrawConstraintSize(value); })
                return joint.SetDrawConstraintSize(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointUserData(uint32_t entity, int32_t type, uint64_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetUserData(); })
            {
                const auto result = joint.GetUserData();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointUserData(uint32_t entity, int32_t type, uint64_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetUserData(value); })
                return joint.SetUserData(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointPoint1(uint32_t entity, int32_t type, Vector3<double> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetPoint1(); })
            {
                *value = ToInterop(joint.GetPoint1());
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointPoint1(uint32_t entity, int32_t type, const Vector3<double> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetPoint1(ToJoltRVec3(*value)); })
                return joint.SetPoint1(ToJoltRVec3(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointPoint2(uint32_t entity, int32_t type, Vector3<double> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetPoint2(); })
            {
                *value = ToInterop(joint.GetPoint2());
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointPoint2(uint32_t entity, int32_t type, const Vector3<double> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetPoint2(ToJoltRVec3(*value)); })
                return joint.SetPoint2(ToJoltRVec3(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointLimits(uint32_t entity, int32_t type, JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetLimits(); })
            {
                const auto result = joint.GetLimits();
                *value = {result.first, result.second};
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointLimits(uint32_t entity, int32_t type, const JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetLimits(value->min, value->max); })
                return joint.SetLimits(value->min, value->max).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointDistance(uint32_t entity, int32_t type, JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetDistance(); })
            {
                const auto result = joint.GetDistance();
                *value = {result.first, result.second};
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointDistance(uint32_t entity, int32_t type, const JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetDistance(value->min, value->max); })
                return joint.SetDistance(value->min, value->max).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointLength(uint32_t entity, int32_t type, JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetLength(); })
            {
                const auto result = joint.GetLength();
                *value = {result.first, result.second};
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointLength(uint32_t entity, int32_t type, const JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetLength(value->min, value->max); })
                return joint.SetLength(value->min, value->max).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointLimitsSpringSettings(uint32_t entity, int32_t type, JointSpringSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetLimitsSpringSettings(); })
            {
                const auto result = joint.GetLimitsSpringSettings();
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointLimitsSpringSettings(uint32_t entity, int32_t type, const JointSpringSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetLimitsSpringSettings(ToNative(*value)); })
                return joint.SetLimitsSpringSettings(ToNative(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointMaxFrictionTorque(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMaxFrictionTorque(); })
            {
                const auto result = joint.GetMaxFrictionTorque();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointMaxFrictionTorque(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMaxFrictionTorque(value); })
                return joint.SetMaxFrictionTorque(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointMaxFrictionForce(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMaxFrictionForce(); })
            {
                const auto result = joint.GetMaxFrictionForce();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointMaxFrictionForce(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMaxFrictionForce(value); })
                return joint.SetMaxFrictionForce(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointMotorSettings(uint32_t entity, int32_t type, JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMotorSettings(); })
            {
                const auto result = joint.GetMotorSettings();
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointMotorSettings(uint32_t entity, int32_t type, const JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMotorSettings(ToNative(*value)); })
                return joint.SetMotorSettings(ToNative(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointSwingMotorSettings(uint32_t entity, int32_t type, JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetSwingMotorSettings(); })
            {
                const auto result = joint.GetSwingMotorSettings();
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointSwingMotorSettings(uint32_t entity, int32_t type, const JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetSwingMotorSettings(ToNative(*value)); })
                return joint.SetSwingMotorSettings(ToNative(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTwistMotorSettings(uint32_t entity, int32_t type, JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTwistMotorSettings(); })
            {
                const auto result = joint.GetTwistMotorSettings();
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTwistMotorSettings(uint32_t entity, int32_t type, const JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTwistMotorSettings(ToNative(*value)); })
                return joint.SetTwistMotorSettings(ToNative(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointHalfConeAngle(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetHalfConeAngle(); })
            {
                const auto result = joint.GetHalfConeAngle();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointHalfConeAngle(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetHalfConeAngle(value); })
                return joint.SetHalfConeAngle(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointNormalHalfConeAngle(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetNormalHalfConeAngle(); })
            {
                const auto result = joint.GetNormalHalfConeAngle();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointNormalHalfConeAngle(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetNormalHalfConeAngle(value); })
                return joint.SetNormalHalfConeAngle(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointPlaneHalfConeAngle(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetPlaneHalfConeAngle(); })
            {
                const auto result = joint.GetPlaneHalfConeAngle();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointPlaneHalfConeAngle(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetPlaneHalfConeAngle(value); })
                return joint.SetPlaneHalfConeAngle(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTwistLimits(uint32_t entity, int32_t type, JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTwistLimits(); })
            {
                const auto result = joint.GetTwistLimits();
                *value = {result.first, result.second};
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTwistLimits(uint32_t entity, int32_t type, const JointLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTwistLimits(value->min, value->max); })
                return joint.SetTwistLimits(value->min, value->max).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTranslationLimits(uint32_t entity, int32_t type, JointVectorLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTranslationLimits(); })
            {
                const auto result = joint.GetTranslationLimits();
                *value = {ToInterop(result.first), ToInterop(result.second)};
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTranslationLimits(uint32_t entity, int32_t type, const JointVectorLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTranslationLimits(ToJoltVec3(value->min), ToJoltVec3(value->max)); })
                return joint.SetTranslationLimits(ToJoltVec3(value->min), ToJoltVec3(value->max)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointRotationLimits(uint32_t entity, int32_t type, JointVectorLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetRotationLimits(); })
            {
                const auto result = joint.GetRotationLimits();
                *value = {ToInterop(result.first), ToInterop(result.second)};
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointRotationLimits(uint32_t entity, int32_t type, const JointVectorLimits *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetRotationLimits(ToJoltVec3(value->min), ToJoltVec3(value->max)); })
                return joint.SetRotationLimits(ToJoltVec3(value->min), ToJoltVec3(value->max)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointAxisLimitsSpringSettings(uint32_t entity, int32_t type, uint32_t axis, JointSpringSettings *value)
    {
        if (!value)
            return 0;
        if (axis >= 3)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetLimitsSpringSettings(axis); })
            {
                const auto result = joint.GetLimitsSpringSettings(axis);
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointAxisLimitsSpringSettings(uint32_t entity, int32_t type, uint32_t axis, const JointSpringSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetLimitsSpringSettings(axis, ToNative(*value)); })
                return joint.SetLimitsSpringSettings(axis, ToNative(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointMaxFriction(uint32_t entity, int32_t type, uint32_t axis, float *value)
    {
        if (!value)
            return 0;
        if (axis >= 6)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMaxFriction(axis); })
            {
                const auto result = joint.GetMaxFriction(axis);
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointMaxFriction(uint32_t entity, int32_t type, uint32_t axis, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMaxFriction(axis, value); })
                return joint.SetMaxFriction(axis, value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointAxisMotorSettings(uint32_t entity, int32_t type, uint32_t axis, JointMotorSettings *value)
    {
        if (!value)
            return 0;
        if (axis >= 6)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMotorSettings(axis); })
            {
                const auto result = joint.GetMotorSettings(axis);
                *value = ToInterop(result);
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointAxisMotorSettings(uint32_t entity, int32_t type, uint32_t axis, const JointMotorSettings *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMotorSettings(axis, ToNative(*value)); })
                return joint.SetMotorSettings(axis, ToNative(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointMotorState(uint32_t entity, int32_t type, int32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMotorState(); })
            {
                const auto result = joint.GetMotorState();
                *value = static_cast<int32_t>(result);
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointMotorState(uint32_t entity, int32_t type, int32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMotorState(static_cast<JPH::EMotorState>(value)); })
                return joint.SetMotorState(static_cast<JPH::EMotorState>(value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointSwingMotorState(uint32_t entity, int32_t type, int32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetSwingMotorState(); })
            {
                const auto result = joint.GetSwingMotorState();
                *value = static_cast<int32_t>(result);
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointSwingMotorState(uint32_t entity, int32_t type, int32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetSwingMotorState(static_cast<JPH::EMotorState>(value)); })
                return joint.SetSwingMotorState(static_cast<JPH::EMotorState>(value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTwistMotorState(uint32_t entity, int32_t type, int32_t *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTwistMotorState(); })
            {
                const auto result = joint.GetTwistMotorState();
                *value = static_cast<int32_t>(result);
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTwistMotorState(uint32_t entity, int32_t type, int32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTwistMotorState(static_cast<JPH::EMotorState>(value)); })
                return joint.SetTwistMotorState(static_cast<JPH::EMotorState>(value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointAxisMotorState(uint32_t entity, int32_t type, uint32_t axis, int32_t *value)
    {
        if (!value)
            return 0;
        if (axis >= 6)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetMotorState(axis); })
            {
                const auto result = joint.GetMotorState(axis);
                *value = static_cast<int32_t>(result);
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointAxisMotorState(uint32_t entity, int32_t type, uint32_t axis, int32_t value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetMotorState(axis, static_cast<JPH::EMotorState>(value)); })
                return joint.SetMotorState(axis, static_cast<JPH::EMotorState>(value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTargetAngle(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetAngle(); })
            {
                const auto result = joint.GetTargetAngle();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTargetAngle(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetAngle(value); })
                return joint.SetTargetAngle(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTargetAngularVelocity(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetAngularVelocity(); })
            {
                const auto result = joint.GetTargetAngularVelocity();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTargetAngularVelocity(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetAngularVelocity(value); })
                return joint.SetTargetAngularVelocity(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTargetPosition(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetPosition(); })
            {
                const auto result = joint.GetTargetPosition();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTargetPosition(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetPosition(value); })
                return joint.SetTargetPosition(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTargetVelocity(uint32_t entity, int32_t type, float *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetVelocity(); })
            {
                const auto result = joint.GetTargetVelocity();
                *value = result;
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTargetVelocity(uint32_t entity, int32_t type, float value)
    {
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetVelocity(value); })
                return joint.SetTargetVelocity(value).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTargetPositionCS(uint32_t entity, int32_t type, Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetPositionCS(); })
            {
                *value = ToInterop(joint.GetTargetPositionCS());
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTargetPositionCS(uint32_t entity, int32_t type, const Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetPositionCS(ToJoltVec3(*value)); })
                return joint.SetTargetPositionCS(ToJoltVec3(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTargetVelocityCS(uint32_t entity, int32_t type, Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetVelocityCS(); })
            {
                *value = ToInterop(joint.GetTargetVelocityCS());
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTargetVelocityCS(uint32_t entity, int32_t type, const Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetVelocityCS(ToJoltVec3(*value)); })
                return joint.SetTargetVelocityCS(ToJoltVec3(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTargetAngularVelocityCS(uint32_t entity, int32_t type, Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetAngularVelocityCS(); })
            {
                *value = ToInterop(joint.GetTargetAngularVelocityCS());
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTargetAngularVelocityCS(uint32_t entity, int32_t type, const Vector3<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetAngularVelocityCS(ToJoltVec3(*value)); })
                return joint.SetTargetAngularVelocityCS(ToJoltVec3(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL GetJointTargetOrientationCS(uint32_t entity, int32_t type, Quaternion<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.GetTargetOrientationCS(); })
            {
                *value = ToInterop(joint.GetTargetOrientationCS());
                return 1;
            }
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointTargetOrientationCS(uint32_t entity, int32_t type, const Quaternion<float> *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetTargetOrientationCS(ToJoltQuat(*value)); })
                return joint.SetTargetOrientationCS(ToJoltQuat(*value)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointBodies(uint32_t entity, int32_t type, const JointEntityPair *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetBodies(static_cast<entt::entity>(value->first), static_cast<entt::entity>(value->second)); }) return joint.SetBodies(static_cast<entt::entity>(value->first), static_cast<entt::entity>(value->second)).has_value();
            return 0; });
    }

    int32_t SYNMER_INTEROP_CDECL SetJointConstraints(uint32_t entity, int32_t type, const JointEntityPair *value)
    {
        if (!value)
            return 0;
        return VisitJoint(entity, type, [&](auto &joint) -> int32_t
                          {
            if constexpr (requires { joint.SetConstraints(static_cast<entt::entity>(value->first), static_cast<entt::entity>(value->second)); }) return joint.SetConstraints(static_cast<entt::entity>(value->first), static_cast<entt::entity>(value->second)).has_value();
            return 0; });
    }

}
