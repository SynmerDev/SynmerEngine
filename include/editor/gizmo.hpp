#ifndef EDITOR_GIZMO_H
#define EDITOR_GIZMO_H

#include <render/camera.hpp>
#include <entt/entity/entity.hpp>
#include <vector>

namespace synmer::common
{
    class SceneManager;
}

namespace synmer::render
{
    class LightManager;
}

namespace synmer::editor
{
    void appendFrustumLines(const synmer::render::CameraInfo &camera, std::vector<glm::vec3> &lines);
    void extractDecalLines(const synmer::common::SceneManager &scene, entt::entity entity, std::vector<glm::vec3> &lines);
    void extractLightLines(const synmer::common::SceneManager &scene, const synmer::render::LightManager &lights,
                           entt::entity entity, std::vector<glm::vec3> &lines);
    void extractNavMeshLinkLines(const synmer::common::SceneManager &scene, entt::entity entity,
                                 std::vector<glm::vec3> &lines);
    void extractCollisionLines(const synmer::common::SceneManager &scene, entt::entity entity,
                               std::vector<glm::vec3> &outVertices);
}

#endif
