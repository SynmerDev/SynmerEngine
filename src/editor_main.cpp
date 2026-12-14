#include <editor/editor.hpp>
#include <system_error>

synmer::common::Result<GLFWwindow *> initWindow(int width, int height)
{
    if (!glfwInit())
        return std::unexpected("Cannot initialize GLFW");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    auto *window = glfwCreateWindow(width, height, "Synmer Editor", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return std::unexpected("Cannot create GLFW window");
    }
    return window;
}

std::vector<synmer::render::PassType> defaultPasses{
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
    synmer::render::LAYERED_2D_RENDERER,
};

std::vector<std::unique_ptr<synmer::render::RenderPassBase>> customPasses;

int wmain(int argc, wchar_t **argv)
{
    synmer::common::Logger::Init(synmer::common::LoggerOutput::Console);
    SYNMER_FATAL_IF(argc != 2, "Usage: editor.exe <path/to/editorconfig.json>")

    std::error_code pathError;
    const auto configPath = std::filesystem::absolute(std::filesystem::path(argv[1]), pathError);
    SYNMER_FATAL_IF(pathError, "Cannot resolve config path: {}", pathError.message())
    auto loadedConfig = synmer::common::LoadJSON(configPath);
    SYNMER_FATAL_IF(!loadedConfig, "{}", loadedConfig.error())
    const auto &configJSON = *loadedConfig;
    auto validConfig = synmer::editor::EditorConfig::ValidateJSON(configJSON);
    SYNMER_FATAL_IF(!validConfig, "{}: {}", synmer::common::PathToUTF8(configPath), validConfig.error())
    auto initializedPaths = synmer::common::Paths::Init(configPath,
                                                        synmer::common::PathFromUTF8(configJSON.value("projectRoot", ".")),
                                                        synmer::common::PathFromUTF8(configJSON.value("engineRoot", "")));
    SYNMER_FATAL_IF(!initializedPaths, "{}", initializedPaths.error())
    auto initializedConfig = synmer::editor::EditorConfig::Init(configJSON);
    SYNMER_FATAL_IF(!initializedConfig, "{}", initializedConfig.error())
    auto *editorConfig = *initializedConfig;

    synmer::common::Logger::SetOutput(synmer::common::LoggerOutput::EngineUI);
    auto initializedWindow = initWindow(editorConfig->windowWidth, editorConfig->windowHeight);
    SYNMER_FATAL_IF(!initializedWindow, "{}", initializedWindow.error())
    GLFWwindow *window = *initializedWindow;
    synmer::editor::Editor *editor = synmer::editor::Editor::Init(
        window, *editorConfig,
        editorConfig->windowWidth, editorConfig->windowHeight,
        defaultPasses, customPasses);

    const std::string &scenePath = editorConfig->gameConfig->defaultScenePath;
    {
        auto sceneData = synmer::common::AssetManager::LoadSceneFile(synmer::common::Paths::Project(synmer::common::PathFromUTF8(scenePath)));
        SYNMER_FATAL_IF(!sceneData, "Cannot read scene: {}", sceneData.error())
        auto prepared = synmer::common::AssetManager::PrepareSceneData(*sceneData);
        SYNMER_FATAL_IF(!prepared, "Cannot prepare scene: {}", prepared.error())
        auto result = synmer::common::SceneManager::Instantiate(*sceneData);
        SYNMER_FATAL_IF(!result, "Cannot instantiate scene: {}", result.error())
    }

    synmer::common::InputManager::SetCursorMode(GLFW_CURSOR_NORMAL);

    glfwSetFramebufferSizeCallback(window, synmer::editor::Editor::OnWindowResize);
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        if (!editor->Update())
            glfwSetWindowShouldClose(synmer::render::RenderEnvironment::GetInstance()->window, GLFW_TRUE);
    }
    synmer::editor::Editor::WaitIdle();
    synmer::editor::Editor::Dispose();
    synmer::editor::EditorConfig::Dispose();
    synmer::common::Logger::Dispose();

    return 0;
}
