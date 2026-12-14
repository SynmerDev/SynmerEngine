#pragma once

#include <component.hpp>
#include <component/camera.hpp>
#include <component/renderable_object.hpp>
#include <component/skeleton_animator.hpp>
#include <component/socket_attachment.hpp>
#include <component/rigidbody.hpp>
#include <component/joint.hpp>
#include <component/sensor.hpp>
#include <component/character_controller.hpp>
#include <component/canvas.hpp>
#include <component/audio_source.hpp>
#include <component/audio_listener.hpp>
#include <component/navmesh_region.hpp>
#include <component/navmesh_surface.hpp>
#include <component/navmesh_link.hpp>
#include <component/navmesh_tile.hpp>
#include <component/navmesh_agent.hpp>
#include <component/navmesh_obstacle.hpp>
#include <component/light.hpp>
#include <component/decal.hpp>

namespace synmer::common
{
    template <typename Component>
    struct SceneComponentTraits;

#define SYNMER_COMPONENT_TRAITS(name, id, json, label, canAdd) \
    template <>                                                \
    struct SceneComponentTraits<synmer::component::name>       \
    {                                                          \
        using Data = synmer::component::name##Data;            \
        static constexpr auto &info = component_info::name;    \
    };
    SYNMER_SCENE_COMPONENT_TYPES(SYNMER_COMPONENT_TRAITS)
    SYNMER_JOINT_TYPES(SYNMER_COMPONENT_TRAITS)
#undef SYNMER_COMPONENT_TRAITS

#define SYNMER_VISIT_TYPE(name, id, json, label, canAdd) visit.template operator()<synmer::component::name>();

    template <typename Visitor>
    void ForEachNonJointComponent(Visitor &&visit)
    {
        SYNMER_SCENE_COMPONENT_TYPES(SYNMER_VISIT_TYPE)
    }

    template <typename Visitor>
    void ForEachJointType(Visitor &&visit)
    {
        SYNMER_JOINT_TYPES(SYNMER_VISIT_TYPE)
    }

#undef SYNMER_VISIT_TYPE

    template <typename Visitor>
    void ForEachSceneComponent(Visitor &&visit)
    {
        ForEachNonJointComponent(visit);
        ForEachJointType(visit);
    }

    template <typename Visitor, typename OnUnknown>
    auto VisitSceneComponent(ComponentType type, Visitor &&visit, OnUnknown &&onUnknown)
    {
        switch (type)
        {
#define SYNMER_VISIT_CASE(name, id, json, label, canAdd) \
    case ComponentType::name:                            \
        return visit.template operator()<synmer::component::name>();
            SYNMER_SCENE_COMPONENT_TYPES(SYNMER_VISIT_CASE)
            SYNMER_JOINT_TYPES(SYNMER_VISIT_CASE)
#undef SYNMER_VISIT_CASE
        default:
            return onUnknown();
        }
    }
}
