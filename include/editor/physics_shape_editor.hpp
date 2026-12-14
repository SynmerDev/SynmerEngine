#ifndef EDITOR_PHYSICS_SHAPE_EDITOR_H
#define EDITOR_PHYSICS_SHAPE_EDITOR_H

#include <physics/shape.hpp>
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <math/glm_jolt.hpp>

namespace synmer::editor
{
    static JPH::ShapeRefC CreateEditorShape(synmer::physics::PhyscisShapeType type)
    {
        switch (type)
        {
        case synmer::physics::PHYSICS_SHAPE_SPHERE:
            return new JPH::SphereShape(0.5f);
        case synmer::physics::PHYSICS_SHAPE_BOX:
            return new JPH::BoxShape(JPH::Vec3(0.5f, 0.5f, 0.5f));
        case synmer::physics::PHYSICS_SHAPE_CAPSULE:
            return new JPH::CapsuleShape(0.5f, 0.25f);
        case synmer::physics::PHYSICS_SHAPE_CYLINDER:
            return new JPH::CylinderShape(0.5f, 0.25f);
        case synmer::physics::PHYSICS_SHAPE_TRIANGLE:
            return new JPH::TriangleShape(JPH::Vec3(0.0f, 0.0f, 0.0f), JPH::Vec3(1.0f, 0.0f, 0.0f), JPH::Vec3(0.0f, 1.0f, 0.0f));
        case synmer::physics::PHYSICS_SHAPE_PLANE:
            return new JPH::PlaneShape(JPH::Plane(JPH::Vec3(0.0f, 1.0f, 0.0f), 0.0f));
        case synmer::physics::PHYSICS_SHAPE_COMPOUND:
        {
            synmer::physics::PhyscisShapeData data;
            data.type = type;
            data.children.resize(2);
            data.children[0].position.x = -0.5f;
            data.children[1].position.x = 0.5f;
            return synmer::physics::PhyscisShape(data).shapeRef;
        }
        default:
            return nullptr;
        }
    }

    static bool IsDynamicBodyShape(synmer::physics::PhyscisShapeType type)
    {
        return type == synmer::physics::PHYSICS_SHAPE_SPHERE ||
               type == synmer::physics::PHYSICS_SHAPE_BOX ||
               type == synmer::physics::PHYSICS_SHAPE_CAPSULE ||
               type == synmer::physics::PHYSICS_SHAPE_CYLINDER ||
               type == synmer::physics::PHYSICS_SHAPE_COMPOUND ||
               type == synmer::physics::PHYSICS_SHAPE_CONVEX;
    }

    static JPH::ShapeRefC DrawPhysicsShapeEditor(const char *id, const JPH::Shape *currentShape,
                                                 bool allowStaticOnlyShapes = true)
    {
        synmer::physics::PhyscisShape shape(currentShape);
        ImGui::PushID(id);

        int shapeType = static_cast<int>(shape.type);
        const char *shapeTypeItems[] = {"Sphere", "Box", "Capsule", "Cylinder", "Triangle", "Plane", "Compound"};
        if (!allowStaticOnlyShapes && (!IsDynamicBodyShape(shape.type) || shape.shapeRef->MustBeStatic()))
        {
            shape.type = synmer::physics::PHYSICS_SHAPE_BOX;
            shape.shapeRef = CreateEditorShape(shape.type);
            shapeType = static_cast<int>(shape.type);
        }

        if (ImGui::BeginCombo("Shape Type", shapeTypeItems[shapeType]))
        {
            for (int i = 0; i < IM_ARRAYSIZE(shapeTypeItems); ++i)
            {
                if (!allowStaticOnlyShapes && !IsDynamicBodyShape(static_cast<synmer::physics::PhyscisShapeType>(i)))
                    continue;
                if (ImGui::Selectable(shapeTypeItems[i], i == shapeType))
                {
                    shape.type = static_cast<synmer::physics::PhyscisShapeType>(i);
                    shape.shapeRef = CreateEditorShape(shape.type);
                }
            }
            ImGui::EndCombo();
        }

        const auto type = shape.type;
        switch (type)
        {
        case synmer::physics::PHYSICS_SHAPE_SPHERE:
        {
            auto *sphere = static_cast<const JPH::SphereShape *>(shape.shapeRef.GetPtr());
            float radius = sphere->GetRadius();
            if (ImGui::InputFloat("Radius", &radius, 0.05f, 0.25f, "%.3f"))
            {
                radius = std::max(radius, 0.001f);
                shape.shapeRef = new JPH::SphereShape(radius);
            }
            break;
        }
        case synmer::physics::PHYSICS_SHAPE_BOX:
        {
            auto *box = static_cast<const JPH::BoxShape *>(shape.shapeRef.GetPtr());
            auto halfExtent = synmer::math::ToGlm(box->GetHalfExtent());
            if (ImGui::InputFloat3("Half Extent", &halfExtent.x, "%.3f"))
            {
                shape.shapeRef = new JPH::BoxShape(synmer::math::ToJoltVec3(glm::max(halfExtent, 0.001f)));
            }
            break;
        }
        case synmer::physics::PHYSICS_SHAPE_CAPSULE:
        {
            auto *capsule = static_cast<const JPH::CapsuleShape *>(shape.shapeRef.GetPtr());
            float halfHeight = capsule->GetHalfHeightOfCylinder();
            float radius = capsule->GetRadius();
            bool valueChanged = ImGui::InputFloat("Half Height", &halfHeight, 0.05f, 0.25f, "%.3f");
            valueChanged |= ImGui::InputFloat("Radius", &radius, 0.05f, 0.25f, "%.3f");
            if (valueChanged)
            {
                halfHeight = std::max(halfHeight, 0.001f);
                radius = std::max(radius, 0.001f);
                shape.shapeRef = new JPH::CapsuleShape(halfHeight, radius);
            }
            break;
        }
        case synmer::physics::PHYSICS_SHAPE_CYLINDER:
        {
            auto *cylinder = static_cast<const JPH::CylinderShape *>(shape.shapeRef.GetPtr());
            float halfHeight = cylinder->GetHalfHeight();
            float radius = cylinder->GetRadius();
            bool valueChanged = ImGui::InputFloat("Half Height", &halfHeight, 0.05f, 0.25f, "%.3f");
            valueChanged |= ImGui::InputFloat("Radius", &radius, 0.05f, 0.25f, "%.3f");
            if (valueChanged)
            {
                halfHeight = std::max(halfHeight, 0.001f);
                radius = std::max(radius, 0.001f);
                shape.shapeRef = new JPH::CylinderShape(halfHeight, radius);
            }
            break;
        }
        case synmer::physics::PHYSICS_SHAPE_TRIANGLE:
        {
            auto *triangle = static_cast<const JPH::TriangleShape *>(shape.shapeRef.GetPtr());
            auto v1 = synmer::math::ToGlm(triangle->GetVertex1());
            auto v2 = synmer::math::ToGlm(triangle->GetVertex2());
            auto v3 = synmer::math::ToGlm(triangle->GetVertex3());
            bool valueChanged = ImGui::InputFloat3("V1", &v1.x, "%.3f");
            valueChanged |= ImGui::InputFloat3("V2", &v2.x, "%.3f");
            valueChanged |= ImGui::InputFloat3("V3", &v3.x, "%.3f");
            if (valueChanged)
            {
                shape.shapeRef = new JPH::TriangleShape(synmer::math::ToJoltVec3(v1), synmer::math::ToJoltVec3(v2), synmer::math::ToJoltVec3(v3));
            }
            break;
        }
        case synmer::physics::PHYSICS_SHAPE_PLANE:
        {
            auto *planeShape = static_cast<const JPH::PlaneShape *>(shape.shapeRef.GetPtr());
            const JPH::Plane &plane = planeShape->GetPlane();
            auto normal = synmer::math::ToGlm(plane.GetNormal());
            float constant = plane.GetConstant();
            bool valueChanged = ImGui::InputFloat3("Normal", &normal.x, "%.3f");
            valueChanged |= ImGui::InputFloat("Constant", &constant, 0.05f, 0.25f, "%.3f");
            if (valueChanged)
            {
                const float length = glm::length(normal);
                normal = length < 0.0001f ? glm::vec3(0, 1, 0) : normal / length;
                shape.shapeRef = new JPH::PlaneShape(JPH::Plane(synmer::math::ToJoltVec3(normal), constant));
            }
            break;
        }
        case synmer::physics::PHYSICS_SHAPE_COMPOUND:
        {
            synmer::physics::PhyscisShapeData data;
            shape.FillData(data);
            bool changed = false;
            int removeIndex = -1;
            const auto *compound = static_cast<const JPH::CompoundShape *>(shape.shapeRef.GetPtr());
            for (size_t i = 0; i < data.children.size(); ++i)
            {
                ImGui::PushID(static_cast<int>(i));
                if (ImGui::TreeNode("Child", "Child %d", static_cast<int>(i)))
                {
                    auto &child = data.children[i];
                    changed |= ImGui::InputFloat3("Position", &child.position.x);
                    if (ImGui::InputFloat4("Rotation (x, y, z, w)", &child.rotation.x))
                    {
                        float length = std::sqrt(child.rotation.x * child.rotation.x + child.rotation.y * child.rotation.y +
                                                 child.rotation.z * child.rotation.z + child.rotation.w * child.rotation.w);
                        if (length > 0.0001f)
                            child.rotation /= length;
                        else
                            child.rotation = {0.0f, 0.0f, 0.0f, 1.0f};
                        changed = true;
                    }
                    if (auto replacement = DrawPhysicsShapeEditor("Shape", compound->GetSubShape(static_cast<JPH::uint>(i)).mShape, allowStaticOnlyShapes))
                    {
                        auto position = child.position;
                        auto rotation = child.rotation;
                        synmer::physics::PhyscisShape(replacement).FillData(child);
                        child.position = position;
                        child.rotation = rotation;
                        changed = true;
                    }
                    if (data.children.size() > 2 && ImGui::Button("Remove child"))
                        removeIndex = static_cast<int>(i);
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            if (removeIndex >= 0)
            {
                data.children.erase(data.children.begin() + removeIndex);
                changed = true;
            }
            if (ImGui::Button("Add child"))
            {
                data.children.emplace_back();
                changed = true;
            }
            if (changed)
                shape.shapeRef = synmer::physics::PhyscisShape(data).shapeRef;
            break;
        }
        default:
            break;
        }

        ImGui::PopID();
        return shape.shapeRef.GetPtr() == currentShape ? JPH::ShapeRefC{} : shape.shapeRef;
    }

}

#endif
