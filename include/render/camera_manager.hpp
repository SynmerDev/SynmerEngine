#pragma once

#include <common.hpp>
#include <render/camera.hpp>
#include <entt/entity/entity.hpp>
#include <entt/entity/fwd.hpp>
#include <optional>

namespace synmer::render
{
    class HostCoherentBuffer;
    class TAAPass;

    class CameraManager
    {
    public:
        static CameraManager *GetInstance()
        {
            SYNMER_FATAL_IF(instance == nullptr, "CameraManager not initialized!")
            return instance;
        }

        CameraManager(const CameraManager &) = delete;
        CameraManager &operator=(const CameraManager &) = delete;

        static CameraManager *Init();
        static void BindRegistry(entt::registry *registry);
        static void Reset();
        static void Dispose();

        entt::entity GetCurrentCamera();
        void SetCurrentCamera(entt::entity entity);
        void OnWindowResize(uint32_t width, uint32_t height);

        void SetCameraOverride(const CameraInfo &camera);
        void ClearCameraOverride();
        bool HasCameraOverride() const { return cameraOverride.has_value(); }

        const CameraInfo &GetCameraInfo();
        CameraInfo GetLogicalCameraInfo();

        const CameraInfo &PrepareFrame(HostCoherentBuffer &buffer, TAAPass *taaPass);
        const glm::mat4 &GetRenderViewProjection() const { return renderViewProjection; }
        bool NeedsSync() const { return syncFrames > 0; }

    private:
        static CameraManager *instance;
        CameraManager() = default;
        ~CameraManager() = default;

        void selectCamera(entt::entity entity);

        entt::registry *registry = nullptr;
        entt::entity currentCamera = entt::null;
        std::optional<CameraInfo> cameraOverride;
        bool sourceChanged = true;
        bool dirty = false;
        uint32_t syncFrames = 0;
        glm::mat4 renderViewProjection{1.0f};
    };
}
