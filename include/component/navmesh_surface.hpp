#pragma once
#include <component.hpp>
#include <json_validation.hpp>
#include <navigation/navmesh.hpp>

namespace synmer::component
{
    struct NavMeshSurfaceData
    {
        uint8_t area = 0;
        uint16_t flags = 1;

        NavMeshSurfaceData() = default;
        NavMeshSurfaceData(const nlohmann::json &json)
            : area(json.value("area", uint8_t(0))), flags(json.value("flags", uint16_t(1))) {}

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Unsigneds({"area"}, UINT8_MAX).Unsigneds({"flags"}, UINT16_MAX).Result();
        }
        synmer::common::Result<void> Validate() const
        {
            if (area >= 64)
                return std::unexpected("navmesh surface area must be in [0, 63]");
            return {};
        }
        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::NavMeshSurface.jsonName}, {"area", area}, {"flags", flags}};
        }
    };

    class NavMeshSurface
    {
        explicit NavMeshSurface(const NavMeshSurfaceData &data) : area(data.area), flags(data.flags) {}

    public:
        uint8_t area = 0;
        uint16_t flags = 1;

        static synmer::common::Result<NavMeshSurface> Create(const NavMeshSurfaceData &data)
        {
            return NavMeshSurface(data);
        }

        void FillData(NavMeshSurfaceData &data) const
        {
            data.area = area;
            data.flags = flags;
        }
        void Unload() {}
    };
}
