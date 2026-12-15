#include <editor/editor.hpp>
#include <render/camera_manager.hpp>
#include <editor/gizmo.hpp>
#include <component/camera.hpp>
#include <imgui_internal.h>
#include <ImGuizmo/ImGuizmo.h>
#include <engine.hpp>
#include <asset/asset_db_sqlite.hpp>
#include <audio/audio_manager.hpp>
#include <glm/common.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/trigonometric.hpp>
#include <cstring>
#include <fstream>

namespace synmer::editor
{
    static void BuildDefaultDockLayout(ImGuiID dockspaceId)
    {
        const ImGuiViewport *viewport = ImGui::GetMainViewport();
        ImGui::DockBuilderRemoveNode(dockspaceId);
        ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->WorkSize);

        ImGuiID mainDock = dockspaceId;
        ImGuiID leftDock = 0;
        ImGuiID rightDock = 0;
        ImGuiID bottomDock = 0;

        ImGui::DockBuilderSplitNode(mainDock, ImGuiDir_Left, 0.20f, &leftDock, &mainDock);
        ImGui::DockBuilderSplitNode(mainDock, ImGuiDir_Right, 0.25f, &rightDock, &mainDock);
        ImGui::DockBuilderSplitNode(mainDock, ImGuiDir_Down, 0.25f, &bottomDock, &mainDock);

        ImGui::DockBuilderDockWindow("Hierarchy", leftDock);
        ImGui::DockBuilderDockWindow("Inspector", rightDock);
        ImGui::DockBuilderDockWindow("Assets", bottomDock);
        ImGui::DockBuilderDockWindow("Log", bottomDock);
        ImGui::DockBuilderDockWindow("Scene", mainDock);
        ImGui::DockBuilderFinish(dockspaceId);
    }

    EditorConfig *EditorConfig::instance = nullptr;
    EditorStateManager *EditorStateManager::instance;
    Editor *Editor::instance = nullptr;

    Editor *Editor::GetInstance()
    {
        SYNMER_FATAL_IF(instance == nullptr, "Editor not initialized!")
        return instance;
    }

    Editor *Editor::Init(GLFWwindow *window,
                         const EditorConfig &editorConfig,
                         uint32_t sceneViewportWidth,
                         uint32_t sceneViewportHeight,
                         std::vector<synmer::render::PassType> &passes,
                         std::vector<std::unique_ptr<synmer::render::RenderPassBase>> &customPasses)
    {
        instance = new Editor();
        instance->selectedEntity = entt::null;
        instance->selectedAssetType = synmer::common::ASSET_CNT_FLAG;
        instance->selectedAsset = 0;
        instance->assetBrowserMode = AssetBrowserMode::ByType;
        synmer::common::EventSystem::Init();
        synmer::common::TimeManager::Init();
        synmer::common::InputManager::Init(window);
        synmer::common::InputManager::SetMouseViewportPosition(std::nullopt);
        synmer::common::EngineStateManager::Init();
        synmer::common::EngineStateManager::SetState(synmer::common::EngineState::Paused);
        synmer::audio::AudioManager::Init();
        synmer::editor::EditorStateManager::Init(synmer::editor::EditorState::Edit);
        synmer::render::RenderEnvironment::Init(window, editorConfig.gameConfig->enableVulkanValidationLayers);
        synmer::render::VulkanResourceManager::Init();
        synmer::common::AssetManager::Init(
            std::make_unique<synmer::common::AssetDBSQLite>(
                synmer::common::Paths::Project(editorConfig.assetDBPath),
                synmer::common::CUSTOM_ASSET_ID_ST));
        auto editorAssetsLoaded = synmer::common::AssetManager::BulkLoad(synmer::common::Paths::Engine(EditorAssetLUTPath), true);
        SYNMER_FATAL_IF(!editorAssetsLoaded, "Failed to load editor assets: {}", editorAssetsLoaded.error())
        synmer::render::RenderContext *ctx = &(synmer::render::RenderEnvironment::GetInstance()->rootRenderContext);
        EditorRenderer::Init(window, ctx, sceneViewportWidth, sceneViewportHeight);

        synmer::physics::PhysicsManager::Init(editorConfig.gameConfig->physicsConfig);
        synmer::render::Renderer::Init(EditorRenderer::GetInstance()->GetSceneRenderContext(),
                                       passes, customPasses, editorConfig.gameConfig->renderConfig);
        synmer::common::ScriptManager::Init();
        synmer::navmesh::NavMeshManager::Init();
        instance->sceneManager = synmer::common::SceneManager::Init();
        synmer::ui::UIManager::Init(instance->sceneManager->registry);
        synmer::editor::EditorStateManager::SetState(synmer::editor::EditorState::Edit);

        return instance;
    }

    void Editor::Shutdown()
    {
        synmer::render::Renderer::Shutdown();
    }

    void Editor::WaitIdle()
    {
        synmer::render::Renderer::WaitIdle();
    }

    void Editor::Dispose()
    {
        instance->editorCamera.Deactivate();
        instance->entityPicker.reset();
        instance->disposeTexturePreviewDescriptorSets();
        instance->editSnapshot.reset();
        synmer::ui::UIManager::Dispose();
        synmer::common::SceneManager::Dispose();
        synmer::navmesh::NavMeshManager::Dispose();
        synmer::common::ScriptManager::Dispose();
        synmer::render::Renderer::Dispose();
        synmer::physics::PhysicsManager::Dispose();
        EditorRenderer::Dispose();
        synmer::common::AssetManager::Dispose();
        synmer::render::VulkanResourceManager::Dispose();
        synmer::render::RenderEnvironment::Dispose();
        synmer::audio::AudioManager::Dispose();
        synmer::editor::EditorStateManager::Dispose();
        synmer::common::EngineStateManager::Dispose();
        synmer::common::InputManager::Dispose();
        synmer::common::TimeManager::Dispose();
        synmer::common::EventSystem::Dispose();
        delete instance;
    }

    void Editor::OnWindowResize(GLFWwindow *window, int width, int height)
    {
        synmer::common::EventSystem::DispatchEvent(synmer::common::EVENT_WINDOW_RESIZE, nullptr);
    }

    synmer::common::Result<void> Editor::startRun()
    {
        if (EditorStateManager::GetState() != EditorState::Edit || editSnapshot)
            return std::unexpected("editor is not ready to start");
        sceneManager->ProcessDestroyRequests();
        cancelGizmo();
        auto snapshot = sceneManager->ExportAllEntities();
        if (!snapshot)
            return std::unexpected(snapshot.error());
        editSnapshot.emplace(std::move(*snapshot));
        editorCamera.Deactivate();
        fixedUpdateAccumulator = 0.0f;
        synmer::common::InputManager::Reset();
        synmer::common::TimeManager::Reset();
        EditorStateManager::SetState(EditorState::Run);
        synmer::common::EngineStateManager::SetState(synmer::common::EngineState::Running);
        sceneManager->Start();
        return {};
    }

    synmer::common::Result<void> Editor::stopRun()
    {
        if (EditorStateManager::GetState() != EditorState::Run || !editSnapshot)
            return std::unexpected("no edit snapshot to restore");
        synmer::common::SceneManager::Reset();
        selectedEntity = entt::null; // Runtime handles may now refer to different entities.
        fixedUpdateAccumulator = 0.0f;
        synmer::common::InputManager::Reset();
        synmer::common::InputManager::SetCursorMode(GLFW_CURSOR_NORMAL);
        auto restored = synmer::common::SceneManager::Instantiate(*editSnapshot);
        synmer::common::TimeManager::Reset();
        // Keep the snapshot and remain read-only on failure; Stop can retry restoration.
        if (!restored)
            return std::unexpected(restored.error());
        editSnapshot.reset();
        EditorStateManager::SetState(EditorState::Edit);
        return {};
    }

    bool Editor::Update()
    {
        if (synmer::common::InputManager::IsKeyPressed(GLFW_KEY_F6))
            toggleRunRequested = true;
        if (toggleRunRequested)
        {
            toggleRunRequested = false;
            auto result = EditorStateManager::GetState() == EditorState::Edit ? startRun() : stopRun();
            if (!result)
                SYNMER_LOG_ERROR("Cannot switch editor state: {}", result.error());
        }
        const synmer::common::EngineState engineState = synmer::common::EngineStateManager::GetState();
        if (engineState == synmer::common::EngineState::Terminated)
        {
            Shutdown();
            return false;
        }

        synmer::common::TimeManager::Update();
        sceneManager->ProcessDestroyRequests();

        auto *editorRenderer = EditorRenderer::GetInstance();
        synmer::ui::UIPointerInput pointer;
        editorRenderer->BeginFrame();
        drawGUI(pointer);
        // Prepare this frame's viewport input before scripts issue mouse ray queries.
        if (pointer.inside)
        {
            const auto &context = *editorRenderer->GetSceneRenderContext();
            synmer::common::InputManager::SetMouseViewportPosition(pointer.position / glm::vec2(context.width, context.height));
        }
        else
            synmer::common::InputManager::SetMouseViewportPosition(std::nullopt);

        if (synmer::editor::EditorStateManager::GetState() == synmer::editor::EditorState::Run &&
            engineState == synmer::common::EngineState::Running)
        {
            synmer::common::Engine::UpdateSimulation(
                synmer::common::TimeManager::GetDeltaTime(), fixedUpdateAccumulator);
        }

        using synmer::common::InputManager;
        auto *window = synmer::render::RenderEnvironment::GetInstance()->window;
        pointer.active = EditorStateManager::GetState() == EditorState::Run &&
                         synmer::common::EngineStateManager::GetState() != synmer::common::EngineState::Terminated &&
                         glfwGetWindowAttrib(window, GLFW_FOCUSED) && !glfwGetWindowAttrib(window, GLFW_ICONIFIED) &&
                         !InputManager::IsFocusLostThisFrame() && InputManager::GetCursorMode() != GLFW_CURSOR_DISABLED;
        pointer.down = InputManager::IsMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT);
        pointer.pressed = InputManager::IsMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT);
        pointer.released = InputManager::IsMouseButtonReleased(GLFW_MOUSE_BUTTON_LEFT);
        synmer::common::Engine::UpdatePresentation(&pointer);
        std::vector<glm::vec3> gizmoLines;
        std::vector<GizmoBatch> gizmoBatches;
        extractCollisionLines(*sceneManager, selectedEntity, gizmoLines);
        if (!gizmoLines.empty())
            gizmoBatches.push_back({0, static_cast<uint32_t>(gizmoLines.size()), glm::vec4(0.0f, 1.0f, 0.0f, 1.0f)});
        if (EditorStateManager::GetState() == EditorState::Edit)
        {
            const auto firstVertex = static_cast<uint32_t>(gizmoLines.size());
            if (const auto *sceneCamera = sceneManager->registry.try_get<synmer::component::Camera>(selectedEntity);
                sceneCamera && !sceneManager->IsPendingDestroy(selectedEntity))
                appendFrustumLines(sceneCamera->GetCameraInfo(), gizmoLines);
            extractNavMeshLinkLines(*sceneManager, selectedEntity, gizmoLines);
            extractDecalLines(*sceneManager, selectedEntity, gizmoLines);
            extractLightLines(*sceneManager, *synmer::render::Renderer::GetInstance()->lightManager, selectedEntity, gizmoLines);
            const auto vertexCount = static_cast<uint32_t>(gizmoLines.size()) - firstVertex;
            if (vertexCount != 0)
                gizmoBatches.push_back({firstVertex, vertexCount, glm::vec4(1.0f, 0.75f, 0.2f, 1.0f)});
        }
        const auto &camera = synmer::render::CameraManager::GetInstance()->GetCameraInfo();
        editorRenderer->Update(camera.GetViewProjection(), gizmoLines, gizmoBatches);
        synmer::common::InputManager::EndFrame();
        return true;
    }

    void Editor::drawGUI(synmer::ui::UIPointerInput &pointer)
    {
        ImGuizmo::BeginFrame();
        ImGuiID dockspaceId = ImGui::DockSpaceOverViewport();
        static bool defaultDockLayoutBuilt = false;
        if (!defaultDockLayoutBuilt)
        {
            BuildDefaultDockLayout(dockspaceId);
            defaultDockLayoutBuilt = true;
        }

        if (EditorStateManager::GetState() == EditorState::Edit || EditorStateManager::GetState() == EditorState::Run)
            drawSceneViewport(pointer);

        ensureSelectedEntityValid();
        showMainMenuBar();
        showProjectSettings();
        if (EditorStateManager::GetState() == EditorState::Edit)
            showAssetImportDialog();
        showHierarchy();
        showInspector();
        showAssets();
        showLog();
    }

    void Editor::showMainMenuBar()
    {
        if (!ImGui::BeginMainMenuBar())
            return;

        const bool canEdit = EditorStateManager::GetState() == EditorState::Edit;
        if (ImGui::MenuItem("Project Settings"))
        {
            projectSettingsOpen = true;
            ImGui::SetWindowFocus("Project Settings");
        }
        if (ImGui::BeginMenu("Scene", canEdit))
        {
            if (ImGui::MenuItem("Save Scene"))
            {
                const std::string &scenePath =
                    EditorConfig::GetInstance()->gameConfig->defaultScenePath;
                if (!scenePath.empty())
                {
                    auto data = sceneManager->ExportAllEntities();
                    if (data)
                    {
                        auto json = data->ToJSON();
                        if (json)
                        {
                            if (auto saved = synmer::common::SaveJSON(synmer::common::Paths::Project(synmer::common::PathFromUTF8(scenePath)), *json); !saved)
                                SYNMER_LOG_ERROR("Cannot save scene: {}", saved.error());
                        }
                        else
                            SYNMER_LOG_ERROR("Cannot save scene: {}", json.error());
                    }
                    else
                        SYNMER_LOG_ERROR("Cannot save scene: {}", data.error());
                }
            }

            if (ImGui::BeginMenu("New Object"))
            {
                if (ImGui::MenuItem("Empty"))
                    createEmptyObject();
                ImGui::EndMenu();
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Asset", canEdit))
        {
            if (ImGui::MenuItem("Import Mesh"))
                openAssetImport(synmer::common::ASSET_MESH);
            if (ImGui::MenuItem("Import VF Shader"))
                openAssetImport(synmer::common::ASSET_VF_SHADER);
            if (ImGui::MenuItem("Import Compute Shader"))
                openAssetImport(synmer::common::ASSET_COMPUTE_SHADER);
            if (ImGui::MenuItem("Import Skeleton"))
                openAssetImport(synmer::common::ASSET_SKELETON);
            if (ImGui::MenuItem("Import Audio Clip"))
                openAssetImport(synmer::common::ASSET_AUDIO_CLIP);
            if (ImGui::MenuItem("Import Texture"))
                openAssetImport(synmer::common::ASSET_TEXTURE);
            if (ImGui::MenuItem("Import Animation"))
                openAssetImport(synmer::common::ASSET_ANIMATION);
            if (ImGui::MenuItem("Import Font"))
                openAssetImport(synmer::common::ASSET_FONT);
            if (ImGui::MenuItem("Create Nav Agent Config"))
                createNavAgentConfig();
            ImGui::EndMenu();
        }

        const synmer::editor::EditorState editorState = synmer::editor::EditorStateManager::GetState();
        if (editorState == synmer::editor::EditorState::Edit || editorState == synmer::editor::EditorState::Run)
        {
            const bool currentIsEdit = editorState == synmer::editor::EditorState::Edit;
            const char *buttonLabel = currentIsEdit ? "Start (F6)" : "Stop (F6)";
            const ImGuiStyle &style = ImGui::GetStyle();
            const float buttonWidth = ImGui::CalcTextSize(buttonLabel).x + style.FramePadding.x * 2.0f;
            const float centeredX = (ImGui::GetWindowWidth() - buttonWidth) * 0.5f;
            const float nextX = glm::max(ImGui::GetCursorPosX() + style.ItemSpacing.x, centeredX);

            ImGui::SameLine(nextX);
            if (ImGui::Button(buttonLabel, ImVec2(buttonWidth, 0.0f)))
                toggleRunRequested = true;
        }

        ImGui::EndMainMenuBar();
    }

    void Editor::showProjectSettings()
    {
        if (!projectSettingsOpen)
            return;

        ImGui::SetNextWindowSize(ImVec2(680.0f, 420.0f), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Project Settings", &projectSettingsOpen))
        {
            if (ImGui::BeginTabBar("ProjectSettingsTabs"))
            {
                if (ImGui::BeginTabItem("Physics"))
                {
                    ImGui::SeparatorText("Physics Layers");
                    const bool canEdit = EditorStateManager::GetState() == EditorState::Edit;
                    if (!canEdit)
                        ImGui::TextWrapped("Stop the run to edit physics layers.");

                    const auto &config = synmer::physics::PhysicsManager::GetConfig();
                    ImGui::BeginDisabled(!canEdit);
                    if (ImGui::BeginTable("PhysicsLayerMappings", 2,
                                          ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchSame))
                    {
                        ImGui::TableSetupColumn("Object Layer");
                        ImGui::TableSetupColumn("Broad Phase Layer");
                        ImGui::TableHeadersRow();
                        for (uint32_t objectLayer = 0; objectLayer < config.objectLayerCount; ++objectLayer)
                        {
                            ImGui::PushID(static_cast<int>(objectLayer));
                            ImGui::TableNextRow();
                            ImGui::TableNextColumn();
                            ImGui::AlignTextToFramePadding();
                            ImGui::Text("%u: %s", objectLayer, config.objectLayerNames[objectLayer].c_str());
                            ImGui::TableNextColumn();
                            const auto currentLayer = config.objectToBroadPhase[objectLayer].GetValue();
                            const auto preview = std::to_string(currentLayer) + ": " + config.broadPhaseLayerNames[currentLayer];
                            ImGui::SetNextItemWidth(-FLT_MIN);
                            if (ImGui::BeginCombo("##BroadPhaseLayer", preview.c_str()))
                            {
                                for (uint32_t broadPhaseLayer = 0; broadPhaseLayer < config.broadPhaseLayerCount; ++broadPhaseLayer)
                                {
                                    const auto target = JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(broadPhaseLayer));
                                    const auto label = std::to_string(broadPhaseLayer) + ": " + config.broadPhaseLayerNames[broadPhaseLayer];
                                    const bool selected = config.objectToBroadPhase[objectLayer] == target;
                                    if (ImGui::Selectable(label.c_str(), selected))
                                        synmer::physics::PhysicsManager::SetObjectLayerBroadPhaseLayer(objectLayer, target);
                                    if (selected)
                                        ImGui::SetItemDefaultFocus();
                                }
                                ImGui::EndCombo();
                            }
                            ImGui::PopID();
                        }
                        ImGui::EndTable();
                    }
                    ImGui::EndDisabled();
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
        ImGui::End();
    }

    void Editor::showHierarchy()
    {
        ImGui::Begin("Hierarchy");

        ImGuiTreeNodeFlags commonFlags = ImGuiTreeNodeFlags_OpenOnArrow |
                                         ImGuiTreeNodeFlags_OpenOnDoubleClick |
                                         ImGuiTreeNodeFlags_SpanAvailWidth;

        auto hierarchyView = sceneManager->registry.view<synmer::common::GameObject, synmer::common::Transform>();
        for (const entt::entity entity : hierarchyView)
        {
            const synmer::common::Transform &transform = sceneManager->registry.get<synmer::common::Transform>(entity);
            if (transform.parent == entt::null)
                drawHierarchyEntity(entity, commonFlags);
        }

        if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered())
        {
            clearSelectedAsset();
            selectedEntity = entt::null;
        }

        ImGui::End();
    }

    void Editor::drawHierarchyEntity(entt::entity entity, ImGuiTreeNodeFlags commonFlags)
    {
        if (!sceneManager->registry.valid(entity))
            return;

        auto [object, transform] = sceneManager->registry.get<synmer::common::GameObject, synmer::common::Transform>(entity);
        ImGuiTreeNodeFlags flags = commonFlags;
        if (entity == selectedEntity)
            flags |= ImGuiTreeNodeFlags_Selected;
        if (transform.children.empty())
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;

        ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
        const bool opened = ImGui::TreeNodeEx(object.name.c_str(), flags);
        if (ImGui::IsItemClicked())
        {
            clearSelectedAsset();
            selectedEntity = entity;
        }

        if (opened && !transform.children.empty())
        {
            for (entt::entity child : transform.children)
                drawHierarchyEntity(child, commonFlags);
            ImGui::TreePop();
        }
        ImGui::PopID();
    }

    void Editor::showInspector()
    {
        if (!ImGui::Begin("Inspector"))
        {
            ImGui::End();
            return;
        }
        const bool canEdit = EditorStateManager::GetState() == EditorState::Edit;
        if (!canEdit)
            ImGui::TextDisabled("Running - read only");
        ImGui::BeginDisabled(!canEdit);

        if (selectedAsset != 0)
        {
            if (selectedAssetType == synmer::common::ASSET_TEXTURE)
                showSelectedTextureInspector();
            else if (selectedAssetType == synmer::common::ASSET_MATERIAL)
                showSelectedMaterialInspector();
            else
                showSelectedAssetInspector();
            ImGui::EndDisabled();
            ImGui::End();
            return;
        }

        if (selectedEntity == entt::null || !sceneManager->registry.valid(selectedEntity) ||
            !sceneManager->registry.all_of<synmer::common::GameObject, synmer::common::Transform>(selectedEntity))
        {
            ImGui::TextUnformatted("No object selected");
            ImGui::EndDisabled();
            ImGui::End();
            return;
        }

        synmer::common::GameObject &object = sceneManager->registry.get<synmer::common::GameObject>(selectedEntity);
        synmer::common::Transform &transform = sceneManager->registry.get<synmer::common::Transform>(selectedEntity);

        char nameBuffer[128]{};
        std::strncpy(nameBuffer, object.name.c_str(), sizeof(nameBuffer) - 1);
        if (ImGui::InputText("Name", nameBuffer, sizeof(nameBuffer)))
            object.name = nameBuffer;

        ImGui::Checkbox("Static", &object.isStatic);

        if (ImGui::TreeNodeEx("Transform", ImGuiTreeNodeFlags_DefaultOpen))
        {
            glm::vec3 position = transform.localPosition;
            glm::vec3 rotation = glm::degrees(glm::eulerAngles(transform.localRotation));
            glm::vec3 scale = transform.localScale;
            const synmer::common::TransformUpdateFlags updateFlags =
                synmer::editor::EditorStateManager::GetState() == synmer::editor::EditorState::Edit
                    ? SYNMER_TRANSFORM_UPDATE_ALL
                    : SYNMER_TRANSFORM_UPDATE_PRESENTATION;

            if (ImGui::InputFloat3("Position", glm::value_ptr(position)))
                sceneManager->transformSystem.SetLocalPosition(selectedEntity, position, updateFlags);
            if (ImGui::InputFloat3("Rotation", glm::value_ptr(rotation)))
                sceneManager->transformSystem.SetLocalRotation(selectedEntity, glm::quat(glm::radians(rotation)), updateFlags);
            if (ImGui::InputFloat3("Scale", glm::value_ptr(scale)))
                sceneManager->transformSystem.SetLocalScale(selectedEntity, scale, updateFlags);

            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Components", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (sceneManager->registry.all_of<synmer::component::CharacterController>(selectedEntity))
                ImGui::BulletText("CharacterController");
            ImGui::TreePop();
        }

        drawCameraComponent();
        drawLightComponents();
        drawRenderableObjectComponent();
        drawDecalComponent();
        drawSkeletonAnimatorComponent();
        drawSocketAttachmentComponent();
        drawRigidBodyComponent();
        drawJointComponent();
        drawSensorComponent();
        drawCanvasComponent();
        drawAudioSourceComponent();
        drawAudioListenerComponent();
        drawNavMeshRegionComponent();
        drawNavMeshSurfaceComponent();
        drawNavMeshLinkComponent();
        drawNavMeshTileComponent();
        drawNavMeshAgentComponent();
        drawNavMeshObstacleComponent();
        showComponentMenu();
        ImGui::EndDisabled();
        // Script trees remain navigable while their values are read-only.
        drawScriptComponents();
        ImGui::End();
    }

    void Editor::showComponentMenu()
    {
        ImGui::Separator();
        static constexpr synmer::common::ComponentInfo items[] = {
#define SYNMER_MENU_ITEM(name, id, json, label, canAdd) synmer::common::component_info::name,
            SYNMER_SCENE_COMPONENT_TYPES(SYNMER_MENU_ITEM)
                SYNMER_JOINT_TYPES(SYNMER_MENU_ITEM)
#undef SYNMER_MENU_ITEM
        };

        ImGui::BeginDisabled(sceneManager->IsPendingDestroy(selectedEntity));
        if (ImGui::BeginCombo("Add Component", "Select component"))
        {
            bool available = false;
            for (const auto &item : items)
            {
                if (sceneManager->HasComponent(selectedEntity, item.type))
                    continue;
                available = true;
                const bool needsAssets = !item.canAddDefault;
                ImGui::BeginDisabled(needsAssets);
                if (ImGui::Selectable(item.displayName))
                {
                    if (auto result = sceneManager->AddComponent(selectedEntity, item.type); !result)
                        SYNMER_LOG_ERROR("Failed to add {}: {}", item.displayName, result.error());
                }
                ImGui::EndDisabled();
                if (needsAssets && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                    ImGui::SetTooltip("Requires asset data; use the component resource controls or SceneManager data overload.");
            }
            if (!available)
                ImGui::TextDisabled("No components available");
            ImGui::EndCombo();
        }
        if (ImGui::BeginCombo("Remove Component", "Select component"))
        {
            bool available = false;
            for (const auto &item : items)
            {
                if (!sceneManager->HasComponent(selectedEntity, item.type))
                    continue;
                available = true;
                if (ImGui::Selectable(item.displayName))
                {
                    if (auto result = sceneManager->RemoveComponent(selectedEntity, item.type); !result)
                        SYNMER_LOG_ERROR("Failed to remove {}: {}", item.displayName, result.error());
                }
            }
            if (!available)
                ImGui::TextDisabled("No removable components");
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
    }

    void Editor::createEmptyObject()
    {
        std::string name = "GameObject";
        clearSelectedAsset();
        selectedEntity = sceneManager->CreateEntity(name, glm::vec3(0.0f), glm::vec3(1.0f), glm::quat(glm::vec3(0.0f)), false);
    }

    void Editor::ensureSelectedEntityValid()
    {
        if (selectedEntity == entt::null || !sceneManager->registry.valid(selectedEntity))
            selectedEntity = entt::null;
    }
}
