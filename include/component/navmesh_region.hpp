#ifndef NAVMESH_REGION_H
#define NAVMESH_REGION_H

#include <component.hpp>
#include <json_validation.hpp>
#include <common.hpp>
#include <glm/vec3.hpp>
#include <render/math_json.hpp>

namespace synmer::component
{
    struct NavMeshRegionData
    {
        uint32_t navMeshId = 1;
        bool collectSubtreeOnly = true;
        bool updatable = false;
        glm::vec3 center{0.0f};
        glm::vec3 halfExtent{16.0f};

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"center", "halfExtent"}).Unsigneds({"navMeshId"}, UINT32_MAX).Booleans({"collectSubtreeOnly", "updatable"}).Vectors({"center", "halfExtent"}, 3).Result();
        }

        synmer::common::Result<void> Validate() const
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
              center(json["center"].get<glm::vec3>()),
              halfExtent(json["halfExtent"].get<glm::vec3>()) {}

        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::NavMeshRegion.jsonName},
                    {"navMeshId", navMeshId},
                    {"collectSubtreeOnly", collectSubtreeOnly},
                    {"updatable", updatable},
                    {"center", center},
                    {"halfExtent", halfExtent}};
        }
    };

    class NavMeshRegion
    {
        explicit NavMeshRegion(const NavMeshRegionData &componentData)
            : navMeshId(componentData.navMeshId), collectSubtreeOnly(componentData.collectSubtreeOnly), updatable(componentData.updatable), center(componentData.center), halfExtent(componentData.halfExtent) {}

    public:
        uint32_t navMeshId = 1;
        bool collectSubtreeOnly = true;
        bool updatable = false;
        glm::vec3 center;
        glm::vec3 halfExtent;

        static synmer::common::Result<NavMeshRegion> Create(const NavMeshRegionData &data)
        {
            return NavMeshRegion(data);
        }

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
