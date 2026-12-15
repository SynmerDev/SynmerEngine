#include <game_config.hpp>
#include <engine.hpp>
#include <ui/ui_manager.hpp>
#include <cmath>

namespace synmer::common
{
    GameConfig *GameConfig::instance = nullptr;
    Engine *Engine::instance = nullptr;

    bool Engine::Update()
    {
        const EngineState state = synmer::common::EngineStateManager::GetState();
        if (state == EngineState::Terminated)
        {
            Shutdown();
            return false;
        }

        synmer::common::TimeManager::Update();
        synmer::common::SceneManager::GetInstance()->ProcessDestroyRequests();

        if (state != EngineState::Paused)
            UpdateSimulation(synmer::common::TimeManager::GetDeltaTime(), fixedUpdateAccumulator);
        UpdatePresentation();
        synmer::common::InputManager::EndFrame();
        return true;
    }

    void Engine::UpdateSimulation(float deltaTime, float &fixedUpdateAccumulator)
    {
        synmer::common::SceneManager::GetInstance()->Update(deltaTime);
        fixedUpdateAccumulator += deltaTime;
        const float fixedStepTime = synmer::physics::PhysicsManager::GetConfig().stepTime;
        constexpr int maxFixedUpdatesPerFrame = 8;
        for (int step = 0; step < maxFixedUpdatesPerFrame && fixedUpdateAccumulator >= fixedStepTime; ++step)
        {
            FixedUpdate(fixedStepTime);
            fixedUpdateAccumulator -= fixedStepTime;
        }
        if (fixedUpdateAccumulator >= fixedStepTime)
            fixedUpdateAccumulator = std::fmod(fixedUpdateAccumulator, fixedStepTime);
        synmer::common::SceneManager::GetInstance()->LateUpdate(deltaTime);
        if (synmer::common::SceneManager::IsRunning())
            synmer::audio::AudioManager::Update(deltaTime);
        synmer::common::SceneManager::GetInstance()->transformSystem.UpdateRigidBodyPresentation(fixedUpdateAccumulator / fixedStepTime);
    }

    void Engine::UpdatePresentation(const synmer::ui::UIPointerInput *pointer)
    {
        if (!SceneManager::IsRunning())
            SceneManager::GetInstance()->UpdateSocketAttachments();
        auto *renderer = synmer::render::Renderer::GetInstance();
        const glm::vec2 viewportSize(renderer->context->width, renderer->context->height);
        auto *uiManager = synmer::ui::UIManager::GetInstance();
        uiManager->Update(viewportSize);
        const auto input = pointer ? *pointer : synmer::ui::UIManager::BuildUIPointerInput(synmer::render::RenderEnvironment::GetInstance()->window, viewportSize);
        uiManager->ProcessPointer(viewportSize, input);
        renderer->Update(SceneManager::GetInstance()->registry);
    }

    void Engine::FixedUpdate(float deltaTime)
    {
        synmer::common::SceneManager::GetInstance()->FixedUpdate(deltaTime);
        if (synmer::common::SceneManager::IsRunning())
            synmer::physics::PhysicsManager::FixedUpdate(deltaTime);
    }

    void Engine::MainLoop()
    {
        while (!glfwWindowShouldClose(synmer::render::RenderEnvironment::GetInstance()->window))
        {
            glfwPollEvents();
            Update();
        }
        synmer::render::RenderEnvironment::WaitIdle();
    }
}
