#ifndef ENGINE_H
#define ENGINE_H

#include <game_config.hpp>
#include <render/render.hpp>
#include <physics/physics.hpp>
#include <audio/audio_manager.hpp>
#include <scene.hpp>
#include <event.hpp>
#include <input.hpp>
#include <engine_state.hpp>
#include <time.hpp>
#include <script.hpp>
#include <ui/ui_manager.hpp>

namespace synmer::common
{
    class Engine
    {
    private:
        static Engine *instance;
        Engine() : fixedUpdateAccumulator(0.0f) {}
        ~Engine() {}
        Engine(const Engine &);
        Engine &operator=(const Engine);

        float fixedUpdateAccumulator;

    public:
        static Engine *GetInstance()
        {
            SYNMER_FATAL_IF(instance == nullptr, "Engine not initialized!")
            return instance;
        }

        static Engine *Init(GLFWwindow *window,
                            const GameConfig &gameConfig,
                            synmer::render::RenderContext *ctx,
                            std::vector<synmer::render::PassType> &passes,
                            std::vector<std::unique_ptr<synmer::render::RenderPassBase>> &customPasses)
        {
            instance = new Engine();
            EventSystem::Init();
            TimeManager::Init();
            InputManager::Init(window);
            EngineStateManager::Init();
            synmer::audio::AudioManager::Init();
            synmer::render::RenderEnvironment::Init(window, gameConfig.enableVulkanValidationLayers);
            synmer::render::VulkanResourceManager::Init();
            AssetManager::Init(std::make_unique<AssetDBJSON>(Paths::Project(PathFromUTF8(gameConfig.assetLUTPath)), CUSTOM_ASSET_ID_ST));
            synmer::physics::PhysicsManager::Init(gameConfig.physicsConfig);
            if (ctx == nullptr)
                ctx = &(synmer::render::RenderEnvironment::GetInstance()->rootRenderContext);
            synmer::render::Renderer::Init(ctx, passes, customPasses, gameConfig.renderConfig);
            ScriptManager::Init();
            synmer::navmesh::NavMeshManager::Init();
            SceneManager::Init();
            synmer::ui::UIManager::Init(SceneManager::GetInstance()->registry);
            return instance;
        }

        static void Shutdown()
        {
            synmer::render::Renderer::Shutdown();
        }

        // Call between frames. Resume explicitly after loading the next scene.
        static void Reset()
        {
            SceneManager::Reset();
            instance->fixedUpdateAccumulator = 0.0f;
            InputManager::Reset();
            TimeManager::Reset();
        }

        static void WaitIdle()
        {
            synmer::render::Renderer::WaitIdle();
        }

        static void Dispose()
        {
            synmer::ui::UIManager::Dispose();
            SceneManager::Dispose();
            synmer::navmesh::NavMeshManager::Dispose();
            ScriptManager::Dispose();
            synmer::render::Renderer::Dispose();
            synmer::physics::PhysicsManager::Dispose();
            AssetManager::Dispose();
            synmer::render::VulkanResourceManager::Dispose();
            synmer::render::RenderEnvironment::Dispose();
            synmer::audio::AudioManager::Dispose();
            EngineStateManager::Dispose();
            InputManager::Dispose();
            TimeManager::Dispose();
            EventSystem::Dispose();
            delete instance;
        }

        static void OnWindowResize(GLFWwindow *window, int width, int height)
        {
            EventSystem::DispatchEvent(EVENT_WINDOW_RESIZE, nullptr);
        }

        bool Update();

        static void UpdateSimulation(float deltaTime, float &fixedUpdateAccumulator);
        static void UpdatePresentation(const synmer::ui::UIPointerInput *pointer = nullptr);
        static void FixedUpdate(float deltaTime);

        void MainLoop();
    };
};

#endif
