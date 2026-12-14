#ifndef EDITOR_RENDERER_H
#define EDITOR_RENDERER_H

#include <render/environment.hpp>
#include <editor/gizmo_renderer.hpp>

namespace synmer::editor
{
    class EditorRenderer
    {
    private:
        static EditorRenderer *instance;
        EditorRenderer() = default;
        ~EditorRenderer() {}

    public:
        static EditorRenderer *GetInstance()
        {
            return instance;
        }

        static EditorRenderer *Init(GLFWwindow *window,
                                    synmer::render::RenderContext *ctx,
                                    uint32_t sceneViewportWidth,
                                    uint32_t sceneViewportHeight);

        synmer::render::RenderContext *GetSceneRenderContext()
        {
            return &sceneRenderContext;
        }

        static void Dispose();

        void ResizeSceneViewport(uint32_t width, uint32_t height);

        VkDescriptorSet GetSceneTexture() const
        {
            return sceneTextureDescriptorSets[currentFrame];
        }

        void BeginFrame();

        void Update(const glm::mat4 &viewProj, std::span<const glm::vec3> lines, std::span<const GizmoBatch> batches)
        {
            render(viewProj, lines, batches);
            currentFrame = (currentFrame + 1) % synmer::render::MAX_FRAMES_IN_FLIGHT;
        }

        static uint32_t AcquireSceneNextImage(uint32_t currentFrame);
        static void PresentScene(uint32_t currentFrame, uint32_t imageIndex);

    private:
        uint32_t currentFrame;
        GLFWwindow *window;
        synmer::render::RenderContext *context;
        synmer::render::RenderContext sceneRenderContext;
        synmer::common::EventHub<synmer::render::RenderContext> sceneResizeEventHub;
        VkImage sceneColorImages[synmer::render::MAX_FRAMES_IN_FLIGHT];
        VmaAllocation sceneColorImageVmaAllocations[synmer::render::MAX_FRAMES_IN_FLIGHT];
        VkImageView sceneColorImageViews[synmer::render::MAX_FRAMES_IN_FLIGHT];
        VkImage sceneDepthImages[synmer::render::MAX_FRAMES_IN_FLIGHT];
        VmaAllocation sceneDepthImageVmaAllocations[synmer::render::MAX_FRAMES_IN_FLIGHT];
        VkImageView sceneDepthImageViews[synmer::render::MAX_FRAMES_IN_FLIGHT];
        VkDescriptorSet sceneTextureDescriptorSets[synmer::render::MAX_FRAMES_IN_FLIGHT];
        VkSemaphore sceneImageAvailableSemaphores[synmer::render::MAX_FRAMES_IN_FLIGHT];
        VkSemaphore sceneRenderFinishedSemaphores[synmer::render::MAX_FRAMES_IN_FLIGHT];
        VkFence sceneInFlightFences[synmer::render::MAX_FRAMES_IN_FLIGHT];
        VkCommandPool commandPool;
        VkCommandBuffer commandBuffers[synmer::render::MAX_FRAMES_IN_FLIGHT];
        bool sceneTexturesRegistered;
        std::unique_ptr<GizmoRenderer> gizmoRenderer;

        void registerSceneTextures();
        void removeSceneTextures();
        void createSceneRenderContext(uint32_t width, uint32_t height);
        void cleanupSceneRenderContext();
        void render(const glm::mat4 &viewProj, std::span<const glm::vec3> lines, std::span<const GizmoBatch> batches);
    };
}

#endif
