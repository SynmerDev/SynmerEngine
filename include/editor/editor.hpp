#ifndef EDITOR_H
#define EDITOR_H

#include <editor/assets.hpp>
#include <editor/camera.hpp>
#include <editor/entity_picker.hpp>
#include <editor/render.hpp>
#include <editor/editor_config.hpp>
#include <editor/editor_state.hpp>
#include <render/render.hpp>
#include <physics/physics.hpp>
#include <scene.hpp>
#include <event.hpp>
#include <input.hpp>
#include <engine_state.hpp>
#include <time.hpp>
#include <script.hpp>
#include <entt/entity/entity.hpp>
#include <imgui.h>
#include <map>
#include <vector>

namespace synmer::editor
{
    class Editor
    {
    private:
        static Editor *instance;
        Editor() : fixedUpdateAccumulator(0.0f) {}
        ~Editor() {}
        Editor(const Editor &);
        Editor &operator=(const Editor &);

        EditorCamera editorCamera;
        std::unique_ptr<EntityPicker> entityPicker;
        int transformTool = 0;
        bool localGizmo = true;
        entt::entity gizmoEntity = entt::null;
        synmer::common::TransformData gizmoStart;
        glm::mat4 gizmoMatrix{1.0f};
        float fixedUpdateAccumulator;
        std::optional<synmer::common::SceneData> editSnapshot;
        bool toggleRunRequested = false;
        bool projectSettingsOpen = false;
        synmer::common::SceneManager *sceneManager;
        entt::entity selectedEntity;
        synmer::common::AssetType selectedAssetType;
        synmer::common::AssetHandle selectedAsset;
        std::map<synmer::common::AssetHandle, VkDescriptorSet> texturePreviewDescriptorSets;
        std::map<synmer::common::AssetHandle, std::string> texturePreviewErrors;
        std::map<synmer::common::AssetHandle, std::string> navMeshErrors;
        AssetBrowserMode assetBrowserMode;
        AssetTreeNode assetDirectoryTree;

    public:
        static Editor *GetInstance();

        static entt::entity GetSelectedEntity() { return GetInstance()->selectedEntity; }

        static Editor *Init(GLFWwindow *window,
                            const EditorConfig &editorConfig,
                            uint32_t sceneViewportWidth,
                            uint32_t sceneViewportHeight,
                            std::vector<synmer::render::PassType> &passes,
                            std::vector<std::unique_ptr<synmer::render::RenderPassBase>> &customPasses);

        static void Shutdown();
        static void WaitIdle();
        static void Dispose();
        static void OnWindowResize(GLFWwindow *window, int width, int height);

        bool Update();

    private:
        synmer::common::Result<void> startRun();
        synmer::common::Result<void> stopRun();

        void drawGUI(synmer::ui::UIPointerInput &pointer);
        void drawSceneViewport(synmer::ui::UIPointerInput &pointer);
        void drawSceneToolbar();
        entt::entity drawSceneIcons(glm::vec2 origin, glm::vec2 size);
        bool drawSceneTools(glm::vec2 origin, glm::vec2 size, bool hovered);
        void cancelGizmo();
        void pickEntity(glm::vec2 position, glm::vec2 size);
        void showMainMenuBar();
        void showProjectSettings();
        void showHierarchy();
        void drawHierarchyEntity(entt::entity entity, ImGuiTreeNodeFlags commonFlags);
        void showInspector();
        void drawCameraComponent();
        void drawLightComponents();
        void drawRenderableObjectComponent();
        void drawDecalComponent();
        void drawSkeletonAnimatorComponent();
        void drawSocketAttachmentComponent();
        void drawRigidBodyComponent();
        std::shared_ptr<synmer::physics::PhyscisShape> drawPhysicsShapeAssetPicker(
            const std::shared_ptr<synmer::physics::PhyscisShape> &current);
        void drawJointComponent();
        void drawSensorComponent();
        void drawCanvasComponent();
        void drawAudioSourceComponent();
        void drawAudioListenerComponent();
        void drawNavMeshRegionComponent();
        void drawNavMeshSurfaceComponent();
        void drawNavMeshLinkComponent();
        void drawNavMeshTileComponent();
        void drawNavMeshAgentComponent();
        void drawNavMeshObstacleComponent();
        void createNavAgentConfig();
        void drawScriptComponents();
        void showComponentMenu();
        void showAssets();
        void showLog();
        void showAssetsByType(synmer::common::AssetManager *assetManager);
        void showAssetsByDirectory(synmer::common::AssetManager *assetManager);
        synmer::common::Result<void> rebuildAssetDirectoryTree(synmer::common::AssetManager *assetManager);
        void drawAssetDirectoryNode(const AssetTreeNode &node);
        void drawAssetEntry(const AssetTreeEntry &entry);
        void selectAsset(synmer::common::AssetType assetType, synmer::common::AssetHandle asset);
        void clearSelectedAsset();
        void disposeTexturePreviewDescriptorSets();
        void showSelectedTextureInspector();
        std::shared_ptr<synmer::render::Texture2D> loadTexturePreview(synmer::common::AssetHandle textureAsset);
        VkDescriptorSet getTexturePreviewDescriptorSet(const synmer::render::Texture2D &texture);
        void drawTexturePreview(synmer::common::AssetHandle textureAsset, float maxSize);
        void showSelectedMaterialInspector();
        void showSelectedAssetInspector();
        void createEmptyObject();
        void ensureSelectedEntityValid();
        void showAssetImportDialog();
        void openAssetImport(synmer::common::AssetType type);
    };
}

#endif
