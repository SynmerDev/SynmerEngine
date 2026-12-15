#pragma once
#include <component.hpp>
#include <json_validation.hpp>
#include <navigation/navmesh_config.hpp>
#include <asset/asset_manager.hpp>
#include <asset/asset_ref.hpp>
#include <component/transform.hpp>
#include <navigation/navmesh_manager.hpp>

class dtObstacleAvoidanceQuery;

namespace synmer::component
{
    struct NavMeshAgentData
    {
        synmer::common::AssetRef<synmer::navmesh::NavAgentConfig> agentConfig;
        uint32_t navMeshId = 1;
        float maxSpeed = 3.5f;
        float maxAcceleration = 8.0f;
        float stoppingDistance = 0.1f;
        bool avoidanceEnabled = true;

        NavMeshAgentData() = default;
        NavMeshAgentData(const nlohmann::json &json)
        {
            agentConfig.SetHandle(json["agentConfig"]);
            navMeshId = json["navMeshId"];
            maxSpeed = json.value("maxSpeed", maxSpeed);
            maxAcceleration = json.value("maxAcceleration", maxAcceleration);
            stoppingDistance = json.value("stoppingDistance", stoppingDistance);
            avoidanceEnabled = json.value("avoidanceEnabled", avoidanceEnabled);
        }
        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"agentConfig", "navMeshId"}).Unsigneds({"agentConfig"}).Unsigneds({"navMeshId"}, UINT32_MAX).Numbers({"maxSpeed", "maxAcceleration", "stoppingDistance"}).Booleans({"avoidanceEnabled"}).Result();
        }

        synmer::common::Result<void> Validate() const
        {
            if (!std::isfinite(maxSpeed) || maxSpeed < 0 || !std::isfinite(maxAcceleration) || maxAcceleration < 0 ||
                !std::isfinite(stoppingDistance) || stoppingDistance < 0)
                return std::unexpected("agent speed, acceleration and stopping distance must be finite and nonnegative");
            return {};
        }
        synmer::common::Result<void> ValidateAssets() const
        {
            if (!agentConfig.Get())
                return synmer::common::AssetManager::ValidateNavAgentConfig(agentConfig.Handle());
            return {};
        }
        void ConstructAssetLoadBatch(synmer::common::LoadBatch &batch) const
        {
            if (!agentConfig.Get())
                batch[synmer::common::ASSET_NAV_AGENT].insert(agentConfig.Handle());
        }
        synmer::common::Result<void> LoadAssets()
        {
            if (!agentConfig.Get())
            {
                auto loaded = synmer::common::AssetManager::LoadNavAgentConfig(agentConfig.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                agentConfig.Resolve(std::move(*loaded));
            }
            return {};
        }
        synmer::common::Result<void> ResolveAssets(const synmer::common::BatchResult &loaded)
        {
            if (!agentConfig.Get())
                agentConfig.Resolve(*loaded.navAgentConfigs.at(agentConfig.Handle()));
            return {};
        }
        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::NavMeshAgent.jsonName},
                    {"agentConfig", agentConfig.Handle()},
                    {"navMeshId", navMeshId},
                    {"maxSpeed", maxSpeed},
                    {"maxAcceleration", maxAcceleration},
                    {"stoppingDistance", stoppingDistance},
                    {"avoidanceEnabled", avoidanceEnabled}};
        }
    };

    enum class NavAgentMoveState
    {
        Idle,
        Planning,
        Following,
        Arrived,
        Unreachable
    };

    class NavMeshAgent
    {
    public:
        static synmer::common::Result<NavMeshAgent> Create(entt::entity entity, const synmer::common::Transform &transform,
                                                           const NavMeshAgentData &data);
        ~NavMeshAgent();
        NavMeshAgent(NavMeshAgent &&) noexcept;
        NavMeshAgent &operator=(NavMeshAgent &&) noexcept;
        void OnTransformed(const synmer::common::Transform &transform) { position = transform.GetGlobalPosition(); }
        void Unload(entt::entity entity);
        void FillData(NavMeshAgentData &value) const
        {
            value.agentConfig.SetAsset(agentConfig);
            value.navMeshId = navMeshId;
            value.maxSpeed = maxSpeed;
            value.maxAcceleration = maxAcceleration;
            value.stoppingDistance = stoppingDistance;
            value.avoidanceEnabled = avoidanceEnabled;
        }

        synmer::common::Result<bool> SetDestination(const glm::vec3 &goal, const glm::vec3 &halfExtents, const dtQueryFilter &queryFilter);
        void Stop();
        NavAgentMoveState GetMoveState() const { return state; }
        bool GetPositionSuggestion(bool pathCorner, glm::vec3 &out) const;
        float maxSpeed;
        float maxAcceleration;
        float stoppingDistance;
        bool avoidanceEnabled;

    private:
        NavMeshAgent(const synmer::common::Transform &transform, const NavMeshAgentData &data);

        std::shared_ptr<synmer::navmesh::NavAgentConfig> agentConfig;
        uint32_t navMeshId;
        glm::vec3 position, previous;
        glm::vec3 velocity{}, desired{}, corner{}, suggestion{};
        glm::vec3 destination{}, extent{};
        dtQueryFilter filter;
        struct Route;
        std::unique_ptr<Route> route;
        uint64_t generation = 0, revision = 0;
        NavAgentMoveState state = NavAgentMoveState::Idle;
        bool partial = false;
        dtPolyRef crossing = 0;
        glm::vec3 linkStart{}, linkEnd{};

        friend class synmer::navmesh::NavMeshState;
        void suggest(dtNavMeshQuery &query, dtObstacleAvoidanceQuery *avoidance, float dt);
        const synmer::navmesh::NavMeshState *getMesh() const;
        synmer::common::Result<bool> plan(const synmer::navmesh::NavMeshState &mesh);
        void prepare(const synmer::navmesh::NavMeshState &mesh, float dt);
    };
}
