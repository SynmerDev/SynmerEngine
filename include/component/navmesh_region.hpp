#ifndef NAVMESH_REGION_H
#define NAVMESH_REGION_H

#include <component.hpp>
#include <json_validation.hpp>
#include <common.hpp>
#include <glm/vec3.hpp>
#include <nlohmann/json.hpp>

namespace vke_component
{
    struct NavMeshRegionData
    {
        uint32_t navMeshId = 1;
        bool collectSubtreeOnly = true;
        bool updatable = false;
        glm::vec3 center{0.0f};
        glm::vec3 halfExtent{16.0f};

        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace vke_common::json_validation;
            return Object(json).Require({"center", "halfExtent"}).Unsigneds({"navMeshId"}, UINT32_MAX).Booleans({"collectSubtreeOnly", "updatable"}).Vectors({"center", "halfExtent"}, 3).Result();
        }

        vke_common::Result<void> Validate() const
        {
            for (int i = 0; i < 3; ++i)
                if (!std::isfinite(center[i]) || !std::isfinite(halfExtent[i]) || halfExtent[i] < 0)
                    return std::unexpected("navmesh region requires a finite center and finite nonnegative half extents");
            return {};
        }

        NavMeshRegionData() = default;
        NavMeshRegionData(const nlohmann::json &json)
            : navMeshId(json.value("navMeshId", 1u)),
              collectSubtreeOnly(json.value("collectSubtreeOnly", true)),
              updatable(json.value("updatable", false)),
              center(json["center"][0].get<float>(), json["center"][1].get<float>(), json["center"][2].get<float>()),
              halfExtent(json["halfExtent"][0].get<float>(), json["halfExtent"][1].get<float>(), json["halfExtent"][2].get<float>()) {}

        nlohmann::json ToJSON() const
        {
            return {{"type", vke_common::component_info::NavMeshRegion.jsonName},
                    {"navMeshId", navMeshId},
                    {"collectSubtreeOnly", collectSubtreeOnly},
                    {"updatable", updatable},
                    {"center", {center.x, center.y, center.z}},
                    {"halfExtent", {halfExtent.x, halfExtent.y, halfExtent.z}}};
        }
    };

    class NavMeshRegion
    {
    public:
        uint32_t navMeshId = 1;
        bool collectSubtreeOnly = true;
        bool updatable = false;
        glm::vec3 center;
        glm::vec3 halfExtent;

        NavMeshRegion(const NavMeshRegionData &componentData)
            : navMeshId(componentData.navMeshId), collectSubtreeOnly(componentData.collectSubtreeOnly), updatable(componentData.updatable), center(componentData.center), halfExtent(componentData.halfExtent) {}

        void FillData(NavMeshRegionData &data) const
        {
            data.navMeshId = navMeshId;
            data.collectSubtreeOnly = collectSubtreeOnly;
            data.updatable = updatable;
            data.center = center;
            data.halfExtent = halfExtent;
        }

        void Unload() {}
    };
}

#endif
