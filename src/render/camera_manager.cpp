#include <render/camera_manager.hpp>
#include <component/camera.hpp>
#include <render/buffer.hpp>
#include <render/taa.hpp>
#include <entt/entity/registry.hpp>

namespace synmer::render
{
    namespace
    {
        const CameraInfo defaultCamera(0.1f, 1000.0f, glm::radians(60.0f), 1.0f,
                                       glm::mat4(1.0f), glm::mat4(1.0f), glm::vec3(0.0f));
    }

    CameraManager *CameraManager::instance = nullptr;

    CameraManager *CameraManager::Init()
    {
        instance = new CameraManager();
        return instance;
    }

    void CameraManager::BindRegistry(entt::registry *registry)
    {
        instance->registry = registry;
        Reset();
    }

    void CameraManager::Reset()
    {
        instance->currentCamera = entt::null;
        instance->cameraOverride.reset();
        instance->sourceChanged = true;
        instance->dirty = false;
        instance->syncFrames = 0;
        instance->renderViewProjection = glm::mat4(1.0f);
    }

    void CameraManager::Dispose()
    {
        delete instance;
        instance = nullptr;
    }

    void CameraManager::selectCamera(entt::entity entity)
    {
        if (currentCamera == entity)
            return;
        currentCamera = entity;
        if (!cameraOverride)
            sourceChanged = true;
    }

    entt::entity CameraManager::GetCurrentCamera()
    {
        if (!registry)
            return entt::null;
        const auto cameras = registry->view<synmer::component::Camera>();
        if (!cameras.contains(currentCamera))
            selectCamera(cameras.back());
        return currentCamera;
    }

    void CameraManager::SetCurrentCamera(entt::entity entity)
    {
        if (registry && registry->all_of<synmer::component::Camera>(entity))
            selectCamera(entity);
    }

    void CameraManager::OnWindowResize(uint32_t width, uint32_t height)
    {
        if (registry)
            for (auto [entity, camera] : registry->view<synmer::component::Camera>().each())
                camera.UpdateProjection(width, height);
    }

    void CameraManager::SetCameraOverride(const CameraInfo &camera)
    {
        if (!cameraOverride)
            sourceChanged = true;
        cameraOverride = camera;
        dirty = true;
    }

    void CameraManager::ClearCameraOverride()
    {
        if (cameraOverride)
        {
            cameraOverride.reset();
            sourceChanged = true;
        }
    }

    const CameraInfo &CameraManager::GetCameraInfo()
    {
        if (cameraOverride)
            return *cameraOverride;
        const auto entity = GetCurrentCamera();
        if (entity == entt::null)
            return defaultCamera;
        auto &camera = registry->get<synmer::component::Camera>(entity);
        if (camera.ConsumeDirty())
            dirty = true;
        return camera.GetCameraInfo();
    }

    CameraInfo CameraManager::GetLogicalCameraInfo()
    {
        if (cameraOverride)
            return *cameraOverride;
        const auto entity = GetCurrentCamera();
        if (entity == entt::null)
            return defaultCamera;
        const auto &[camera, transform] = registry->get<synmer::component::Camera, synmer::common::Transform>(entity);
        return camera.GetLogicalCameraInfo(transform);
    }

    const CameraInfo &CameraManager::PrepareFrame(HostCoherentBuffer &buffer, TAAPass *taaPass)
    {
        const auto &camera = GetCameraInfo();
        if (sourceChanged && taaPass)
            taaPass->Reset();
        if (sourceChanged || dirty)
            syncFrames = MAX_FRAMES_IN_FLIGHT;
        else if (syncFrames > 0)
            --syncFrames;
        sourceChanged = false;
        dirty = false;

        if (taaPass || NeedsSync())
        {
            const auto uniform = taaPass ? taaPass->PrepareCamera(camera) : CameraUniform{camera};
            renderViewProjection = uniform.camera.GetViewProjection();
            buffer.ToBuffer(0, &uniform, sizeof(uniform));
        }
        return camera;
    }
}
