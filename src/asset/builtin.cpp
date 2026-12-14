#include <asset/asset.hpp>

namespace synmer::common
{
    const std::filesystem::path BuiltinAssetLUTPath = "builtin_assets/builtin_assets.json";

    extern const std::vector<synmer::render::Vertex> planeVertices = {
        synmer::render::Vertex(glm::vec3(1, 0, 1), glm::vec3(0, 1, 0), glm::vec4(1, 0, 0, 1), glm::vec2(1, 1)),
        synmer::render::Vertex(glm::vec3(-1, 0, 1), glm::vec3(0, 1, 0), glm::vec4(1, 0, 0, 1), glm::vec2(1, 0)),
        synmer::render::Vertex(glm::vec3(-1, 0, -1), glm::vec3(0, 1, 0), glm::vec4(1, 0, 0, 1), glm::vec2(0, 0)),
        synmer::render::Vertex(glm::vec3(1, 0, -1), glm::vec3(0, 1, 0), glm::vec4(1, 0, 0, 1), glm::vec2(0, 1))};

    extern const std::vector<uint32_t> planeIndices = {0, 2, 1, 0, 3, 2};
}