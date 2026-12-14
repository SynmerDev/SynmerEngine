#ifndef CAMERA_COMPONENT_H
#define CAMERA_COMPONENT_H

#include <component.hpp>
#include <json_validation.hpp>
#include <utility>
#include <render/render.hpp>
#include <render/buffer.hpp>
#include <event.hpp>
#include <component/transform.hpp>
#include <entt/entity/registry.hpp>
#include <glm/gtc/matrix_inverse.hpp>

#ifdef _MINWINDEF_
#undef near
#undef far
#endif

namespace synmer::component
{
    struct CameraData
    {
        float fovRadians = glm::radians(60.0f);
        float width = 1280.0f;
        float height = 720.0f;
        float aspect = width / height;
        float nearPlane = 0.1f;
        float farPlane = 1000.0f;

        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"fov", "width", "height", "near", "far"}).Numbers({"fov", "width", "height", "near", "far"}).Result();
        }

        synmer::common::Result<void> Validate() const
        {
            if (!std::isfinite(width) || width <= 0 || !std::isfinite(height) || height <= 0 ||
                !std::isfinite(aspect) || aspect <= 0 || !std::isfinite(nearPlane) || nearPlane <= 0 ||
                !std::isfinite(farPlane) || farPlane <= nearPlane)
                return std::unexpected("invalid camera dimensions or clipping planes");
            if (!std::isfinite(fovRadians) || fovRadians <= 0 || fovRadians >= glm::pi<float>())
                return std::unexpected("camera FOV must be between 0 and 180 degrees");
            return {};
        }

        CameraData() = default;
        CameraData(const nlohmann::json &json)
            : fovRadians(glm::radians(json["fov"].get<float>())),
              width(json["width"]), height(json["height"]), aspect(height > 0 ? width / height : 0),
              nearPlane(json["near"]), farPlane(json["far"]) {}
        nlohmann::json ToJSON() const
        {
            return {{"type", synmer::common::component_info::Camera.jsonName},
                    {"fov", glm::degrees(fovRadians)},
                    {"width", width},
                    {"height", height},
                    {"near", nearPlane},
                    {"far", farPlane}};
        }
    };

    class Camera // TODO only CameraInfo in renderer
    {
    public:
        synmer::ds::id32_t id;
        float width;
        float height;
        synmer::render::CameraInfo cameraInfo;

        Camera(const Camera &) = delete;
        Camera &operator=(const Camera &) = delete;

        Camera(Camera &&other) noexcept
            : id(std::exchange(other.id, 0)),
              width(other.width),
              height(other.height),
              cameraInfo(other.cameraInfo),
              resizeListenerID(std::exchange(other.resizeListenerID, 0)) {}

        Camera &operator=(Camera &&other) noexcept
        {
            if (this != &other)
            {
                Unload();
                id = std::exchange(other.id, 0);
                width = other.width;
                height = other.height;
                cameraInfo = other.cameraInfo;
                resizeListenerID = std::exchange(other.resizeListenerID, 0);
            }
            return *this;
        }

        Camera(entt::registry &registry, entt::entity entity,
               const synmer::common::Transform &transform, const CameraData &componentData)
            : id(0),
              cameraInfo(componentData.nearPlane, componentData.farPlane,
                         componentData.fovRadians, componentData.aspect),
              width(componentData.width), height(componentData.height), resizeListenerID(0)
        {
            updateView(cameraInfo, transform);
            cameraInfo.projection = glm::perspective(cameraInfo.fov, cameraInfo.aspect, cameraInfo.near, cameraInfo.far);
            cameraInfo.projection[1][1] *= -1;
            cameraInfo.invProjection = glm::inverse(cameraInfo.projection);

            synmer::render::Renderer *renderer = synmer::render::Renderer::GetInstance();
            // Resolve the component at dispatch time: packed storage can relocate it.
            resizeListenerID = renderer->resizeEventHub.AddEventListener(
                nullptr, [&registry, entity](void *, glm::vec2 *size)
                {
                    if (auto *camera = registry.try_get<Camera>(entity))
                        camera->UpdateProjection(size->x, size->y); });
            id = synmer::render::Renderer::RegisterCamera(
                [&registry, entity]()
                {
                    if (auto *camera = registry.try_get<Camera>(entity))
                        camera->updateCameraInfo(); },
                [&registry, entity]()
                {
                    auto info = registry.get<Camera>(entity).cameraInfo;
                    updateView(info, registry.get<synmer::common::Transform>(entity));
                    return info;
                });
        }

        ~Camera() {}

        void FillData(CameraData &data) const
        {
            data.fovRadians = cameraInfo.fov;
            data.width = width;
            data.height = height;
            data.aspect = cameraInfo.aspect;
            data.nearPlane = cameraInfo.near;
            data.farPlane = cameraInfo.far;
        }

        void Unload()
        {
            if (id == 0)
                return;
            synmer::render::Renderer::RemoveCamera(id);
            synmer::render::Renderer *renderer = synmer::render::Renderer::GetInstance();
            renderer->resizeEventHub.RemoveEventListener(resizeListenerID);
            id = 0;
            resizeListenerID = 0;
        }

        void OnTransformed(synmer::common::Transform &transform)
        {
            updateView(cameraInfo, transform);
            if (synmer::render::Renderer::GetInstance()->currentCamera == id)
                updateCameraInfo();
        }

        void UpdateProjection(uint32_t w, uint32_t h)
        {
            width = static_cast<float>(w);
            height = static_cast<float>(h);
            cameraInfo.aspect = width / height;
            cameraInfo.projection = glm::perspective(cameraInfo.fov, cameraInfo.aspect, cameraInfo.near, cameraInfo.far);
            cameraInfo.projection[1][1] *= -1;
            cameraInfo.invProjection = glm::inverse(cameraInfo.projection);
            if (synmer::render::Renderer::GetInstance()->currentCamera == id)
                updateCameraInfo();
        }

    private:
        synmer::ds::id32_t resizeListenerID;

        static void updateView(synmer::render::CameraInfo &info, const synmer::common::Transform &transform)
        {
            const glm::vec3 position = transform.GetGlobalPosition();
            const glm::quat rotation = transform.GetGlobalRotation();
            const glm::vec3 gfront = rotation * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f);
            const glm::vec3 gup = rotation * glm::vec4(0.0f, 1.0f, 0.0f, 0.0f);
            info.viewPos = glm::vec4(position, 0.0f);
            info.view = glm::lookAt(position, position + gfront, gup);
            info.invView = glm::inverse(info.view);
        }

        void updateCameraInfo()
        {
            synmer::render::Renderer::UpdateCameraInfo(cameraInfo);
        }
    };
}

#ifdef _MINWINDEF_
#define near
#define far
#endif

#endif
