#ifndef PHYSICS_SHAPE_H
#define PHYSICS_SHAPE_H

#include <json_validation.hpp>
#include <render/math_json.hpp>
#include <physics/physics.hpp>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/TriangleShape.h>
#include <Jolt/Physics/Collision/Shape/PlaneShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <vector>
#include <bit>
#include <optional>
#include <math/glm_jolt.hpp>

namespace synmer::physics
{
    enum PhyscisShapeType
    {
        PHYSICS_SHAPE_SPHERE,
        PHYSICS_SHAPE_BOX,
        PHYSICS_SHAPE_CAPSULE,
        PHYSICS_SHAPE_CYLINDER,
        PHYSICS_SHAPE_TRIANGLE,
        PHYSICS_SHAPE_PLANE,
        PHYSICS_SHAPE_COMPOUND,
        PHYSICS_SHAPE_MESH,
        PHYSICS_SHAPE_CONVEX,
    };

    struct PhyscisShapeData
    {
        PhyscisShapeType type = PHYSICS_SHAPE_BOX;
        float radius = 0.5f;
        float halfHeight = 0.5f;
        glm::vec3 halfExtent{0.5f};
        glm::vec3 v1{0.0f};
        glm::vec3 v2{0.0f};
        glm::vec3 v3{0.0f};
        glm::vec3 normal{0.0f, 1.0f, 0.0f};
        float c = 0.0f;
        glm::vec3 position{0.0f};
        glm::vec4 rotation{0.0f, 0.0f, 0.0f, 1.0f};
        std::vector<PhyscisShapeData> children;
        std::filesystem::path geometryPath;

        // Call before constructing from JSON; asset checks happen in LoadAssets where applicable.
        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json, unsigned int subShapeBits = 0)
        {
            using namespace synmer::common::json_validation;
            if (!json.is_object() || !json.contains("type") || !Unsigned(json["type"], PHYSICS_SHAPE_CONVEX))
                return std::unexpected("invalid physics shape type");
            const int type = json["type"].get<int>();
            for (const auto *key : {"radius", "halfHeight", "c"})
                if (json.contains(key) && !Number(json[key]))
                    return std::unexpected(std::string("invalid shape ") + key);
            for (const auto *key : {"halfExtent", "v1", "v2", "v3", "normal"})
                if (json.contains(key) && !Vector(json[key], 3))
                    return std::unexpected(std::string("invalid shape ") + key);
            if ((type == 0 || type == 2 || type == 3) && (!json.contains("radius") || json["radius"].get<float>() <= 0))
                return std::unexpected("shape requires positive radius");
            if ((type == 2 || type == 3) && (!json.contains("halfHeight") || json["halfHeight"].get<float>() < 0))
                return std::unexpected("shape requires nonnegative halfHeight");
            if (type == 1 && (!json.contains("halfExtent") || std::any_of(json["halfExtent"].begin(), json["halfExtent"].end(), [](const auto &x)
                                                                          { return x.template get<float>() <= 0; })))
                return std::unexpected("box requires positive halfExtent");
            if (type == 4 && (!json.contains("v1") || !json.contains("v2") || !json.contains("v3")))
                return std::unexpected("triangle requires v1, v2 and v3");
            if (type == 5 && (!json.contains("normal") || !json.contains("c")))
                return std::unexpected("plane requires normal and c");
            if (type == PHYSICS_SHAPE_MESH || type == PHYSICS_SHAPE_CONVEX)
            {
                auto path = Object(json).Require({"path"}).RelativePaths({"path"}).Result();
                if (!path || json["path"].get<std::string>().empty())
                    return std::unexpected("shape requires a relative geometry path");
            }
            if (type == PHYSICS_SHAPE_COMPOUND)
            {
                if (!json.contains("children") || !json["children"].is_array() || json["children"].size() < 2)
                    return std::unexpected("compound requires at least two children");
                subShapeBits += static_cast<unsigned int>(std::bit_width(json["children"].size() - 1));
                if (subShapeBits > JPH::SubShapeID::MaxBits)
                    return std::unexpected("compound hierarchy exceeds subshape ID capacity");
                for (const auto &child : json["children"])
                {
                    if (!child.is_object() || !child.contains("shape") || !child.contains("position") || !child.contains("rotation") ||
                        !Vector(child["position"], 3) || !Vector(child["rotation"], 4))
                        return std::unexpected("invalid compound child");
                    auto result = ValidateJSON(child["shape"], subShapeBits);
                    if (!result)
                        return result;
                    float length = 0.0f;
                    for (const auto &v : child["rotation"])
                        length += v.get<float>() * v.get<float>();
                    if (!std::isfinite(length) || length < 1.0e-12f)
                        return std::unexpected("invalid compound child rotation");
                }
            }
            return {};
        }

        PhyscisShapeData() = default;
        PhyscisShapeData(const nlohmann::json &json)
            : type(json["type"])
        {
            switch (type)
            {
            case PHYSICS_SHAPE_SPHERE:
                radius = json["radius"];
                break;
            case PHYSICS_SHAPE_BOX:
                json["halfExtent"].get_to(halfExtent);
                break;
            case PHYSICS_SHAPE_CAPSULE:
            case PHYSICS_SHAPE_CYLINDER:
                halfHeight = json["halfHeight"];
                radius = json["radius"];
                break;
            case PHYSICS_SHAPE_TRIANGLE:
                json["v1"].get_to(v1);
                json["v2"].get_to(v2);
                json["v3"].get_to(v3);
                break;
            case PHYSICS_SHAPE_PLANE:
                json["normal"].get_to(normal);
                c = json["c"];
                break;
            case PHYSICS_SHAPE_MESH:
            case PHYSICS_SHAPE_CONVEX:
                geometryPath = synmer::common::PathFromUTF8(json["path"].get<std::string>());
                break;
            case PHYSICS_SHAPE_COMPOUND:
                for (const auto &child : json["children"])
                {
                    PhyscisShapeData data(child["shape"]);
                    child["position"].get_to(data.position);
                    child["rotation"].get_to(data.rotation);
                    children.push_back(std::move(data));
                }
                break;
            default:
                break;
            }
        }

        nlohmann::json ToJSON() const
        {
            nlohmann::json json = {{"type", static_cast<int>(type)}};
            switch (type)
            {
            case PHYSICS_SHAPE_SPHERE:
                json["radius"] = radius;
                break;
            case PHYSICS_SHAPE_BOX:
                json["halfExtent"] = halfExtent;
                break;
            case PHYSICS_SHAPE_CAPSULE:
            case PHYSICS_SHAPE_CYLINDER:
                json["radius"] = radius;
                json["halfHeight"] = halfHeight;
                break;
            case PHYSICS_SHAPE_TRIANGLE:
                json["v1"] = v1;
                json["v2"] = v2;
                json["v3"] = v3;
                break;
            case PHYSICS_SHAPE_PLANE:
                json["normal"] = normal;
                json["c"] = c;
                break;
            case PHYSICS_SHAPE_MESH:
            case PHYSICS_SHAPE_CONVEX:
                json["path"] = synmer::common::PathToUTF8(geometryPath);
                break;
            case PHYSICS_SHAPE_COMPOUND:
                json["children"] = nlohmann::json::array();
                for (const auto &child : children)
                    json["children"].push_back({{"shape", child.ToJSON()}, {"position", child.position}, {"rotation", child.rotation}});
                break;
            default:
                break;
            }
            return json;
        }
    };

    inline std::optional<PhyscisShapeType> GetPhysicsShapeType(JPH::EShapeSubType subtype)
    {
        switch (subtype)
        {
        case JPH::EShapeSubType::Sphere:
            return PHYSICS_SHAPE_SPHERE;
        case JPH::EShapeSubType::Box:
            return PHYSICS_SHAPE_BOX;
        case JPH::EShapeSubType::Capsule:
            return PHYSICS_SHAPE_CAPSULE;
        case JPH::EShapeSubType::Cylinder:
            return PHYSICS_SHAPE_CYLINDER;
        case JPH::EShapeSubType::Triangle:
            return PHYSICS_SHAPE_TRIANGLE;
        case JPH::EShapeSubType::Plane:
            return PHYSICS_SHAPE_PLANE;
        case JPH::EShapeSubType::Mesh:
            return PHYSICS_SHAPE_MESH;
        case JPH::EShapeSubType::ConvexHull:
            return PHYSICS_SHAPE_CONVEX;
        case JPH::EShapeSubType::StaticCompound:
            return PHYSICS_SHAPE_COMPOUND;
        default:
            return std::nullopt;
        }
    }

    inline bool IsMovingBodyShape(const JPH::Shape &shape)
    {
        return !shape.MustBeStatic() && shape.GetMassProperties().mMass > 0.0f;
    }

    class PhyscisShape
    {
    public:
        PhyscisShapeType type = PHYSICS_SHAPE_BOX;
        synmer::common::AssetHandle handle = 0;
        JPH::ShapeRefC shapeRef;

        PhyscisShape() : shapeRef(nullptr) {}
        PhyscisShape(PhyscisShapeType type) : type(type), shapeRef(nullptr) {}

        explicit PhyscisShape(const JPH::Shape *shape) : shapeRef(shape)
        {
            SYNMER_FATAL_IF(shape == nullptr, "Physics shape is null")
            const auto shapeType = GetPhysicsShapeType(shape->GetSubType());
            SYNMER_FATAL_IF(!shapeType, "Unsupported physics shape subtype {}", static_cast<int>(shape->GetSubType()))
            type = *shapeType;
        }

        PhyscisShape(const PhyscisShapeData &data) : type(data.type)
        {
            switch (type)
            {
            case PHYSICS_SHAPE_SPHERE:
                shapeRef = new JPH::SphereShape(data.radius);
                break;
            case PHYSICS_SHAPE_BOX:
                shapeRef = new JPH::BoxShape(synmer::math::ToJoltVec3(data.halfExtent));
                break;
            case PHYSICS_SHAPE_CAPSULE:
                shapeRef = new JPH::CapsuleShape(data.halfHeight, data.radius);
                break;
            case PHYSICS_SHAPE_CYLINDER:
                shapeRef = new JPH::CylinderShape(data.halfHeight, data.radius);
                break;
            case PHYSICS_SHAPE_TRIANGLE:
                shapeRef = new JPH::TriangleShape(
                    synmer::math::ToJoltVec3(data.v1),
                    synmer::math::ToJoltVec3(data.v2),
                    synmer::math::ToJoltVec3(data.v3));
                break;
            case PHYSICS_SHAPE_PLANE:
                shapeRef = new JPH::PlaneShape(
                    JPH::Plane(synmer::math::ToJoltVec3(data.normal), data.c));
                break;
            case PHYSICS_SHAPE_COMPOUND:
            {
                JPH::StaticCompoundShapeSettings settings;
                for (const auto &child : data.children)
                {
                    PhyscisShape shape(child);
                    settings.AddShape(synmer::math::ToJoltVec3(child.position),
                                      synmer::math::ToJoltQuat(child.rotation).Normalized(), shape.shapeRef);
                }
                auto result = settings.Create();
                SYNMER_FATAL_IF(result.HasError(), "Failed to create compound shape: {}", result.GetError().c_str())
                shapeRef = result.Get();
                break;
            }
            default:
                break;
            }
        }

        void FillData(PhyscisShapeData &data) const
        {
            data = PhyscisShapeData{};
            data.type = type;
            if (shapeRef == nullptr)
                return;

            switch (type)
            {
            case PHYSICS_SHAPE_SPHERE:
                data.radius =
                    static_cast<const JPH::SphereShape *>(shapeRef.GetPtr())->GetRadius();
                break;
            case PHYSICS_SHAPE_BOX:
            {
                const JPH::Vec3 extent =
                    static_cast<const JPH::BoxShape *>(shapeRef.GetPtr())->GetHalfExtent();
                data.halfExtent = synmer::math::ToGlm(extent);
                break;
            }
            case PHYSICS_SHAPE_CAPSULE:
            {
                const auto *capsule =
                    static_cast<const JPH::CapsuleShape *>(shapeRef.GetPtr());
                data.radius = capsule->GetRadius();
                data.halfHeight = capsule->GetHalfHeightOfCylinder();
                break;
            }
            case PHYSICS_SHAPE_CYLINDER:
            {
                const auto *cylinder =
                    static_cast<const JPH::CylinderShape *>(shapeRef.GetPtr());
                data.radius = cylinder->GetRadius();
                data.halfHeight = cylinder->GetHalfHeight();
                break;
            }
            case PHYSICS_SHAPE_TRIANGLE:
            {
                const auto *triangle =
                    static_cast<const JPH::TriangleShape *>(shapeRef.GetPtr());
                data.v1 = synmer::math::ToGlm(triangle->GetVertex1());
                data.v2 = synmer::math::ToGlm(triangle->GetVertex2());
                data.v3 = synmer::math::ToGlm(triangle->GetVertex3());
                break;
            }
            case PHYSICS_SHAPE_PLANE:
            {
                const JPH::Plane plane =
                    static_cast<const JPH::PlaneShape *>(shapeRef.GetPtr())->GetPlane();
                data.normal = synmer::math::ToGlm(plane.GetNormal());
                data.c = plane.GetConstant();
                break;
            }
            case PHYSICS_SHAPE_COMPOUND:
            {
                const auto *compound = static_cast<const JPH::CompoundShape *>(shapeRef.GetPtr());
                for (const auto &child : compound->GetSubShapes())
                {
                    PhyscisShapeData childData;
                    PhyscisShape(child.mShape).FillData(childData);
                    const auto rotation = child.GetRotation();
                    const auto position = child.GetPositionCOM() + compound->GetCenterOfMass() - rotation * child.mShape->GetCenterOfMass();
                    childData.position = synmer::math::ToGlm(position);
                    childData.rotation = synmer::math::ToGlmVec4(rotation);
                    data.children.push_back(std::move(childData));
                }
                break;
            }
            default:
                break;
            }
        }
    };

}

#endif
