#include <engine.hpp>
#include <system_error>

synmer::common::Result<GLFWwindow *> initWindow(int width, int height)
{
    if (!glfwInit())
        return std::unexpected("Cannot initialize GLFW");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    auto *window = glfwCreateWindow(width, height, "Synmer Engine", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return std::unexpected("Cannot create GLFW window");
    }
    return window;
}

int wmain(int argc, wchar_t **argv)
{
    SYNMER_FATAL_IF(argc != 2, "arg count mismatch")
    std::error_code pathError;
    const auto configPath = std::filesystem::absolute(std::filesystem::path(argv[1]), pathError);
    SYNMER_FATAL_IF(pathError, "Cannot resolve config path: {}", pathError.message())
    auto loadedConfig = synmer::common::LoadJSON(configPath);
    SYNMER_FATAL_IF(!loadedConfig, "{}", loadedConfig.error())
    const auto &configJSON = *loadedConfig;
    auto validConfig = synmer::common::GameConfig::ValidateJSON(configJSON);
    SYNMER_FATAL_IF(!validConfig, "{}: {}", synmer::common::PathToUTF8(configPath), validConfig.error())
    auto initializedPaths = synmer::common::Paths::Init(configPath,
                                                        synmer::common::PathFromUTF8(configJSON.value("projectRoot", ".")),
                                                        synmer::common::PathFromUTF8(configJSON.value("engineRoot", "")));
    SYNMER_FATAL_IF(!initializedPaths, "{}", initializedPaths.error())
    synmer::common::GameConfig::Init(configJSON);
    const synmer::common::GameConfig *gameConfig = synmer::common::GameConfig::GetInstance();

    std::vector<synmer::render::PassType> passes = {
        synmer::render::SHADOW_PASS,
        synmer::render::GBUFFER_PASS,
        synmer::render::DECAL_PASS,
        synmer::render::SSAO_PASS,
        synmer::render::DEFERRED_LIGHTING_PASS,
        synmer::render::SKYBOX_RENDERER,
        synmer::render::ATMOSPHERE_PASS,
        synmer::render::TRANSPARENT_PASS,
        synmer::render::TAA_PASS,
        synmer::render::BLOOM_PASS,
        synmer::render::TONE_MAPPING_PASS,
        synmer::render::LAYERED_2D_RENDERER};
    std::vector<std::unique_ptr<synmer::render::RenderPassBase>> customPasses;

    auto initializedWindow = initWindow(gameConfig->windowWidth, gameConfig->windowHeight);
    SYNMER_FATAL_IF(!initializedWindow, "{}", initializedWindow.error())
    GLFWwindow *window = *initializedWindow;
    synmer::common::Engine *engine = synmer::common::Engine::Init(window, *gameConfig, nullptr, passes, customPasses);

    {
        auto sceneData = synmer::common::AssetManager::LoadSceneFile(synmer::common::Paths::Project(synmer::common::PathFromUTF8(gameConfig->defaultScenePath)));
        SYNMER_FATAL_IF(!sceneData, "Cannot read scene: {}", sceneData.error())
        auto prepared = synmer::common::AssetManager::PrepareSceneData(*sceneData);
        SYNMER_FATAL_IF(!prepared, "Cannot prepare scene: {}", prepared.error())
        auto result = synmer::common::SceneManager::Instantiate(*sceneData);
        SYNMER_FATAL_IF(!result, "Cannot instantiate scene: {}", result.error())
    }

    glfwSetFramebufferSizeCallback(window, synmer::common::Engine::OnWindowResize);
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        if (!engine->Update())
            glfwSetWindowShouldClose(synmer::render::RenderEnvironment::GetInstance()->window, GLFW_TRUE);
    }
    synmer::common::Engine::WaitIdle();
    synmer::common::Engine::Dispose();
    synmer::common::GameConfig::Dispose();

    return 0;
}
