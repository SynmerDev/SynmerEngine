#pragma once
#include <component.hpp>
#include <json_validation.hpp>
#include <render/math_json.hpp>
#include <component/transform.hpp>
#include <navigation/navmesh_manager.hpp>
#include <logger.hpp>

namespace synmer::component
{
    struct NavMeshObstacleData
    {
        uint32_t navMeshId = 1;
        bool enabled = true;
        bool useOrientedBox = true;
        synmer::navmesh::ObstacleShape shape = synmer::navmesh::ObstacleShape::Box;
        glm::vec3 center{0};
        glm::vec3 halfExtents{0.5f};
        NavMeshObstacleData() = default;
        NavMeshObstacleData(const nlohmann::json &json)
            : navMeshId(json["navMeshId"]), enabled(json.value("enabled", true)), useOrientedBox(json.value("useOrientedBox", true)), shape(static_cast<synmer::navmesh::ObstacleShape>(json["shape"].get<int>()))
        {
            json["center"].get_to(center);
            json["halfExtents"].get_to(halfExtents);
        }
        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"navMeshId", "shape", "center", "halfExtents"}).Booleans({"enabled", "useOrientedBox"}).Unsigneds({"navMeshId"}, UINT32_MAX).Unsigneds({"shape"}, INT32_MAX).Vectors({"center", "halfExtents"}, 3).Result();
        }

        synmer::common::Result<void> Validate() const
        {
            using synmer::navmesh::ObstacleShape;
            if (shape != ObstacleShape::Box && shape != ObstacleShape::Cylinder)
                return std::unexpected("invalid obstacle shape");
            for (int i = 0; i < 3; ++i)
                if (!std::isfinite(center[i]) || !std::isfinite(halfExtents[i]) || halfExtents[i] <= 0)
                    return std::unexpected("obstacle requires a finite center and finite positive half extents");
            if (shape == ObstacleShape::Cylinder && halfExtents.x != halfExtents.z)
                return std::unexpected("cylinder X/Z radii must match");
            return {};
        }
        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::NavMeshObstacle.jsonName},
                    {"navMeshId", navMeshId},
                    {"enabled", enabled},
                    {"useOrientedBox", useOrientedBox},
                    {"shape", static_cast<int>(shape)},
                    {"center", center},
                    {"halfExtents", halfExtents}};
        }
    };

    class NavMeshObstacle
    {
        NavMeshObstacle(const synmer::common::Transform &transform, const NavMeshObstacleData &data) : data(data)
        {
            updateBounds(transform);
        }

    public:
        static synmer::common::Result<NavMeshObstacle> Create(const synmer::common::Transform &transform, const NavMeshObstacleData &data)
        {
            return NavMeshObstacle(transform, data);
        }

        void Start()
        {
            if (started)
                return;
            if (data.enabled)
            {
                auto result = insert();
                SYNMER_FATAL_IF(!result, "Cannot start NavMeshObstacle: {}", result.error())
            }
            started = true;
        }
        bool IsEnabled() const { return data.enabled; }
        synmer::common::Result<void> SetEnabled(bool enabled)
        {
            if (data.enabled == enabled)
                return {};
            if (started)
            {
                auto result = enabled ? insert() : remove();
                if (!result)
                    return result;
            }
            data.enabled = enabled;
            return {};
        }
        void Unload()
        {
            auto result = remove();
            SYNMER_FATAL_IF(!result, "Cannot unload NavMeshObstacle: {}", result.error())
            started = false;
        }
        void OnTransformed(const synmer::common::Transform &transform)
        {
            if (started)
            {
                auto result = remove();
                SYNMER_FATAL_IF(!result, "Cannot remove transformed NavMeshObstacle: {}", result.error())
            }
            updateBounds(transform);
            if (started && data.enabled)
            {
                auto result = insert();
                SYNMER_FATAL_IF(!result, "Cannot insert transformed NavMeshObstacle: {}", result.error())
            }
        }
        void FillData(NavMeshObstacleData &value) const { value = data; }

    private:
        NavMeshObstacleData data;
        synmer::navmesh::NavObstacle bounds;
        synmer::navmesh::ObstacleHandle handle = 0;
        bool started = false;

        void updateBounds(const synmer::common::Transform &transform)
        {
            bounds.shape = data.shape;
            bounds.center = glm::vec3(transform.model * glm::vec4(data.center, 1));
            if (data.shape == synmer::navmesh::ObstacleShape::Box)
            {
                glm::mat3 axes(transform.model);
                if (data.useOrientedBox)
                {
                    bounds.shape = synmer::navmesh::ObstacleShape::OrientedBox;
                    bounds.yRadians = std::atan2(-axes[0].z, axes[0].x);
                    axes = glm::mat3(glm::rotate(glm::mat4(1), -bounds.yRadians, glm::vec3(0, 1, 0))) * axes;
                }
                bounds.halfExtents = glm::abs(axes[0]) * data.halfExtents.x +
                                     glm::abs(axes[1]) * data.halfExtents.y +
                                     glm::abs(axes[2]) * data.halfExtents.z;
            }
            else
            {
                auto scale = transform.GetLossyScale();
                float radius = data.halfExtents.x * std::max(scale.x, scale.z);
                bounds.halfExtents = {radius, data.halfExtents.y * scale.y, radius};
            }
        }

        synmer::common::Result<void> insert()
        {
            auto result = synmer::navmesh::NavMeshManager::GetInstance()->AddObstacle(data.navMeshId, bounds);
            if (!result)
                return std::unexpected(result.error());
            handle = *result;
            return {};
        }

        synmer::common::Result<void> remove()
        {
            if (!handle)
                return {};
            auto result = synmer::navmesh::NavMeshManager::GetInstance()->RemoveObstacle(data.navMeshId, handle);
            if (!result)
                return result;
            handle = 0;
            return {};
        }
    };
}
