#pragma once
#include <component.hpp>
#include <json_validation.hpp>
#include <render/math_json.hpp>
#include <navigation/navmesh.hpp>

namespace synmer::component
{
    struct NavMeshLinkData
    {
        uint32_t navMeshId = 1;
        synmer::navmesh::NavOffMeshLink link;

        NavMeshLinkData() = default;
        NavMeshLinkData(const nlohmann::json &json)
        {
            navMeshId = json.value("navMeshId", 1u);
            link.id = json.value("linkId", 1u);
            json["start"].get_to(link.start);
            json["end"].get_to(link.end);
            link.radius = json.value("radius", 0.5f);
            link.surface.area = json.value("area", uint8_t(0));
            link.surface.flags = json.value("flags", uint16_t(1));
            link.bidirectional = json.value("bidirectional", true);
            link.enabled = json.value("enabled", true);
        }
        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"start", "end"}).Vectors({"start", "end"}, 3).Unsigneds({"navMeshId", "linkId"}, UINT32_MAX).Unsigneds({"area"}, UINT8_MAX).Unsigneds({"flags"}, UINT16_MAX).Numbers({"radius"}).Booleans({"bidirectional", "enabled"}).Result();
        }

        synmer::common::Result<void> Validate() const
        {
            return link.Validate();
        }
        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::NavMeshLink.jsonName},
                    {"navMeshId", navMeshId},
                    {"linkId", link.id},
                    {"start", link.start},
                    {"end", link.end},
                    {"radius", link.radius},
                    {"area", link.surface.area},
                    {"flags", link.surface.flags},
                    {"bidirectional", link.bidirectional},
                    {"enabled", link.enabled}};
        }
    };

    class NavMeshLink
    {
        explicit NavMeshLink(const NavMeshLinkData &data) : data(data) {}

    public:
        NavMeshLinkData data;
        static synmer::common::Result<NavMeshLink> Create(const NavMeshLinkData &data)
        {
            return NavMeshLink(data);
        }

        void FillData(NavMeshLinkData &value) const { value = data; }
        void Unload() {}
    };
}
