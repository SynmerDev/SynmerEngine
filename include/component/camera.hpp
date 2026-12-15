#ifndef CAMERA_COMPONENT_H
#define CAMERA_COMPONENT_H

#include <component.hpp>
#include <json_validation.hpp>
#include <render/camera.hpp>
#include <component/transform.hpp>
#include <glm/gtc/matrix_transform.hpp>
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

    class Camera
    {
    public:
        float width;
        float height;
        synmer::render::CameraInfo cameraInfo;

        Camera(const Camera &) = delete;
        Camera &operator=(const Camera &) = delete;
        Camera(Camera &&) noexcept = default;
        Camera &operator=(Camera &&) noexcept = default;

        static synmer::common::Result<Camera> Create(const synmer::common::Transform &transform, const CameraData &data)
        {
            return Camera(transform, data);
        }

        void FillData(CameraData &data) const
        {
            data.fovRadians = cameraInfo.fov;
            data.width = width;
            data.height = height;
            data.aspect = cameraInfo.aspect;
            data.nearPlane = cameraInfo.near;
            data.farPlane = cameraInfo.far;
        }

        void Unload() {}

        void OnTransformed(const synmer::common::Transform &transform)
        {
            updateView(cameraInfo, transform);
        }

        synmer::render::CameraInfo GetLogicalCameraInfo(const synmer::common::Transform &transform) const
        {
            auto info = cameraInfo;
            updateView(info, transform);
            return info;
        }

        void UpdateProjection(uint32_t w, uint32_t h)
        {
            width = static_cast<float>(w);
            height = static_cast<float>(h);
            cameraInfo.aspect = width / height;
            UpdateProjection();
        }

        void UpdateProjection()
        {
            cameraInfo.projection = glm::perspective(cameraInfo.fov, cameraInfo.aspect, cameraInfo.near, cameraInfo.far);
            cameraInfo.projection[1][1] *= -1;
            cameraInfo.invProjection = glm::inverse(cameraInfo.projection);
        }

    private:
        Camera(const synmer::common::Transform &transform, const CameraData &data)
            : width(data.width), height(data.height),
              cameraInfo(data.nearPlane, data.farPlane, data.fovRadians, data.aspect)
        {
            updateView(cameraInfo, transform);
            UpdateProjection();
        }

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
    };
}

#ifdef _MINWINDEF_
#define near
#define far
#endif

#endif
