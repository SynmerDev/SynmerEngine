#include <interop/navigation.hpp>
#include <interop/entity_access.hpp>
#include <component/navmesh_agent.hpp>
#include <component/navmesh_obstacle.hpp>
#include <navigation/navmesh_manager.hpp>
#include <logger.hpp>
#include <scene.hpp>
#include <math/glm_interop.hpp>

namespace synmer::interop
{
    using synmer::math::ToGlm;
    using synmer::math::ToInterop;

    NavQueryFilterReference *SYNMER_INTEROP_CDECL CreateNavQueryFilter()
    {
        return NavQueryFilterReference::Create(std::make_shared<dtQueryFilter>());
    }

    float SYNMER_INTEROP_CDECL GetNavAreaCost(const NavQueryFilterReference *reference, int32_t area)
    {
        return reference->owner->getAreaCost(area);
    }

    void SYNMER_INTEROP_CDECL SetNavAreaCost(const NavQueryFilterReference *reference, int32_t area, float cost)
    {
        reference->owner->setAreaCost(area, cost);
    }

    uint16_t SYNMER_INTEROP_CDECL GetNavIncludeFlags(const NavQueryFilterReference *reference)
    {
        return reference->owner->getIncludeFlags();
    }

    void SYNMER_INTEROP_CDECL SetNavIncludeFlags(const NavQueryFilterReference *reference, uint16_t flags)
    {
        reference->owner->setIncludeFlags(flags);
    }

    uint16_t SYNMER_INTEROP_CDECL GetNavExcludeFlags(const NavQueryFilterReference *reference)
    {
        return reference->owner->getExcludeFlags();
    }

    void SYNMER_INTEROP_CDECL SetNavExcludeFlags(const NavQueryFilterReference *reference, uint16_t flags)
    {
        reference->owner->setExcludeFlags(flags);
    }

    static const dtQueryFilter &GetNavQueryFilter(const NavQueryFilterReference *reference)
    {
        static const dtQueryFilter defaultFilter;
        return reference ? *reference->owner : defaultFilter;
    }

    static NavPathReference *createNavPathReference(synmer::common::Result<synmer::navmesh::NavPath> path)
    {
        return NavPathReference::Create(path ? std::make_shared<const synmer::navmesh::NavPath>(std::move(*path))
                                             : std::make_shared<const synmer::navmesh::NavPath>());
    }

    int32_t SYNMER_INTEROP_CDECL GetNavPathStatus(const NavPathReference *reference)
    {
        return static_cast<int32_t>(reference->owner->status);
    }

    int32_t SYNMER_INTEROP_CDECL GetNavPathPointCount(const NavPathReference *reference)
    {
        return static_cast<int32_t>(reference->owner->points.size());
    }

    void SYNMER_INTEROP_CDECL GetNavPathPoint(const NavPathReference *reference, uint32_t index, Vector3<float> *point)
    {
        *point = ToInterop(reference->owner->points[index]);
    }

    int32_t SYNMER_INTEROP_CDECL GetNavPathTraversalCount(const NavPathReference *reference)
    {
        return static_cast<int32_t>(reference->owner->traversals.size());
    }

    void SYNMER_INTEROP_CDECL GetNavPathTraversal(const NavPathReference *reference, uint32_t index, synmer::navmesh::NavLinkTraversal *traversal)
    {
        static_assert(sizeof(synmer::navmesh::NavLinkTraversal) == 3 * sizeof(uint32_t));
        static_assert(offsetof(synmer::navmesh::NavLinkTraversal, linkId) == 0 &&
                      offsetof(synmer::navmesh::NavLinkTraversal, entryPointIndex) == 4 &&
                      offsetof(synmer::navmesh::NavLinkTraversal, exitPointIndex) == 8);
        *traversal = reference->owner->traversals[index];
    }

    NavPathReference *SYNMER_INTEROP_CDECL NavFindPath(uint32_t id, const Vector3<float> *start, const Vector3<float> *end,
                                                       const Vector3<float> *extent, const NavQueryFilterReference *reference)
    {
        const auto &filter = GetNavQueryFilter(reference);
        return createNavPathReference(synmer::navmesh::NavMeshManager::GetInstance()->FindPath(id,
                                                                                               ToGlm(*start), ToGlm(*end), ToGlm(*extent), filter));
    }

    static synmer::component::NavMeshAgent *getAgent(uint32_t entity)
    {
        auto &registry = synmer::common::SceneManager::GetInstance()->registry;
        return registry.try_get<synmer::component::NavMeshAgent>(static_cast<entt::entity>(entity));
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentSetDestination(uint32_t entity, const Vector3<float> *end,
                                                        const Vector3<float> *extent, const NavQueryFilterReference *reference)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        auto result = agent->SetDestination(ToGlm(*end), ToGlm(*extent), GetNavQueryFilter(reference));
        return result && *result;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentStop(uint32_t entity)
    {
        auto *agent = getAgent(entity);
        if (agent)
            agent->Stop();
        return agent != nullptr;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentGetMoveState(uint32_t entity)
    {
        auto *agent = getAgent(entity);
        return agent ? static_cast<int32_t>(agent->GetMoveState()) : -1;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentGetPosition(uint32_t entity, int32_t pathCorner, Vector3<float> *point)
    {
        auto *agent = getAgent(entity);
        glm::vec3 position;
        if (!agent || !agent->GetPositionSuggestion(pathCorner != 0, position))
            return 0;
        *point = ToInterop(position);
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentGetMaxSpeed(uint32_t entity, float *value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        *value = agent->maxSpeed;
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentSetMaxSpeed(uint32_t entity, float value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        agent->maxSpeed = value;
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentGetMaxAcceleration(uint32_t entity, float *value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        *value = agent->maxAcceleration;
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentSetMaxAcceleration(uint32_t entity, float value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        agent->maxAcceleration = value;
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentGetStoppingDistance(uint32_t entity, float *value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        *value = agent->stoppingDistance;
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentSetStoppingDistance(uint32_t entity, float value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        agent->stoppingDistance = value;
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentGetAvoidanceEnabled(uint32_t entity, int32_t *value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        *value = agent->avoidanceEnabled;
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL NavAgentSetAvoidanceEnabled(uint32_t entity, int32_t value)
    {
        auto *agent = getAgent(entity);
        if (!agent)
            return 0;
        agent->avoidanceEnabled = value != 0;
        return 1;
    }

    int32_t SYNMER_INTEROP_CDECL NavSamplePosition(uint32_t id, const Vector3<float> *position, const Vector3<float> *extent, Vector3<float> *point, const NavQueryFilterReference *reference)
    {
        if (!position || !extent || !point)
            return 0;
        *point = {};
        const auto &filter = GetNavQueryFilter(reference);
        glm::vec3 projected;
        auto result = synmer::navmesh::NavMeshManager::GetInstance()->SamplePosition(id,
                                                                                     ToGlm(*position), ToGlm(*extent), projected, filter);
        if (!result || !*result)
            return 0;
        *point = ToInterop(projected);
        return 1;
    }
    int32_t SYNMER_INTEROP_CDECL NavRaycast(uint32_t id, const Vector3<float> *start, const Vector3<float> *end,
                                            const Vector3<float> *extent, Vector3<float> *point, Vector3<float> *normal, int32_t *blocked, const NavQueryFilterReference *reference)
    {
        if (!start || !end || !extent || !point || !normal || !blocked)
            return 0;
        *point = {};
        *normal = {};
        *blocked = 0;
        const auto &filter = GetNavQueryFilter(reference);
        synmer::navmesh::NavRaycast hit;
        auto result = synmer::navmesh::NavMeshManager::GetInstance()->Raycast(id,
                                                                              ToGlm(*start), ToGlm(*end), ToGlm(*extent), hit, filter);
        if (!result || !*result)
            return 0;
        *point = ToInterop(hit.position);
        *normal = ToInterop(hit.normal);
        *blocked = hit.blocked;
        return 1;
    }

    uint64_t SYNMER_INTEROP_CDECL NavAddObstacle(uint32_t id, int32_t shape,
                                                 const Vector3<float> *center, const Vector3<float> *halfExtents, float yRadians)
    {
        if (!center || !halfExtents)
            return 0;
        auto result = synmer::navmesh::NavMeshManager::GetInstance()->AddObstacle(id,
                                                                                  {static_cast<synmer::navmesh::ObstacleShape>(shape),
                                                                                   ToGlm(*center),
                                                                                   ToGlm(*halfExtents),
                                                                                   yRadians});
        if (!result)
        {
            SYNMER_LOG_ERROR("Navigation.AddObstacle: {}", result.error());
            return 0;
        }
        return *result;
    }

    int32_t SYNMER_INTEROP_CDECL NavRemoveObstacle(uint32_t id, uint64_t handle)
    {
        return synmer::navmesh::NavMeshManager::GetInstance()->RemoveObstacle(id, handle).has_value();
    }

    int32_t SYNMER_INTEROP_CDECL NavSetLinkEnabled(uint32_t id, uint32_t linkId, int32_t enabled)
    {
        return synmer::navmesh::NavMeshManager::GetInstance()->SetLinkEnabled(id, linkId, enabled != 0).has_value();
    }

    int32_t SYNMER_INTEROP_CDECL NavGetObstacleEnabled(uint32_t entity)
    {
        if (!IsEntityValid(entity))
            return -1;
        auto *obstacle = synmer::common::SceneManager::GetInstance()->registry.try_get<synmer::component::NavMeshObstacle>(static_cast<entt::entity>(entity));
        return obstacle ? int32_t(obstacle->IsEnabled()) : -1;
    }

    int32_t SYNMER_INTEROP_CDECL NavSetObstacleEnabled(uint32_t entity, int32_t enabled)
    {
        if (!IsEntityValid(entity))
            return 0;
        auto *obstacle = synmer::common::SceneManager::GetInstance()->registry.try_get<synmer::component::NavMeshObstacle>(static_cast<entt::entity>(entity));
        if (!obstacle)
            return 0;
        return obstacle->SetEnabled(enabled != 0).has_value();
    }
}
