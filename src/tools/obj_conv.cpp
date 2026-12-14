#include <logger.hpp>
#include <render/mesh.hpp>
#include <tools/mesh_conversion.hpp>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <iostream>
#include <fstream>
#include <math/glm_assimp.hpp>

static synmer::common::Result<void> processNode(aiNode *node, const aiScene *scene,
                                                std::vector<synmer::render::Vertex> &vertices, std::vector<uint32_t> &indices, std::vector<synmer::render::MeshInfo> &infos);

int main(int argc, char **argv)
{
    if (argc != 3 && (argc != 5 || std::string_view(argv[3]) != "--lod-levels"))
    {
        SYNMER_LOG_ERROR("Usage: obj_conv <input.obj> <output.mesh> [--lod-levels 1..4]\n"
                      "LOD levels include LOD0; default: 1; 1 disables simplification")
        return -1;
    }
    uint32_t lodLevels = synmer::tools::DEFAULT_MESH_LOD_LEVELS;
    if (argc == 5)
    {
        const auto value = synmer::tools::ParseMeshLodLevels(std::string_view(argv[4]));
        if (!value)
        {
            SYNMER_LOG_ERROR("--lod-levels requires an integer from 1 to 4, including LOD0")
            return -1;
        }
        lodLevels = *value;
    }

    std::string pth(argv[1]);
    std::string opth(argv[2]);

    SYNMER_LOG_INFO("PTH {} OPTH {}", pth, opth)

    Assimp::Importer importer;

    const aiScene *scene = importer.ReadFile(pth,
                                             aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_CalcTangentSpace | aiProcess_GenNormals | aiProcess_MakeLeftHanded | aiProcess_FlipWindingOrder);
    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)
    {
        SYNMER_LOG_ERROR("ERROR::ASSIMP::{}", importer.GetErrorString())
        return -1;
    }

    std::vector<synmer::render::Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<synmer::render::MeshInfo> infos;

    if (auto result = processNode(scene->mRootNode, scene, vertices, indices, infos); !result)
    {
        SYNMER_LOG_ERROR("{}", result.error())
        return EXIT_FAILURE;
    }

    SYNMER_LOG_INFO("VCNT {} ICNT {} INFOCNT {}", vertices.size(), indices.size(), infos.size())
    for (auto &info : infos)
        SYNMER_LOG_INFO("VO {} VS {} IO {} IS {} IC {}", info.vertexOffset, info.vertexSize, info.indexOffset, info.indexSize, info.indexCnt)

    std::ofstream outFile(opth, std::ios::binary);
    auto result = synmer::tools::WriteMeshWithLods(outFile, infos, std::as_bytes(std::span(vertices)), std::as_bytes(std::span(indices)), lodLevels);
    outFile.close();
    if (!result || !outFile)
    {
        SYNMER_LOG_ERROR("{}", result ? "Cannot close mesh file" : result.error())
        return EXIT_FAILURE;
    }

    return 0;
}

static synmer::common::Result<void> processMesh(aiMesh *mesh, const aiScene *scene,
                                                std::vector<synmer::render::Vertex> &vertices, std::vector<uint32_t> &indices,
                                                std::vector<synmer::render::MeshInfo> &infos)
{
    if (!mesh->HasPositions() || !mesh->HasNormals() || !mesh->HasTangentsAndBitangents())
        return std::unexpected("OBJ mesh requires positions, normals and tangents; provide UVs for tangent generation");
    synmer::render::MeshInfo info;
    info.vertexOffset = vertices.size() * sizeof(synmer::render::Vertex);
    info.vertexCnt = mesh->mNumVertices;
    info.vertexSize = mesh->mNumVertices * sizeof(synmer::render::Vertex);
    info.indexOffset = indices.size() * sizeof(uint32_t);

    for (unsigned int i = 0; i < mesh->mNumVertices; i++)
    {
        const glm::vec3 pos = synmer::math::ToGlm(mesh->mVertices[i]);
        const glm::vec3 T = synmer::math::ToGlm(mesh->mTangents[i]);
        const glm::vec3 B = synmer::math::ToGlm(mesh->mBitangents[i]);
        const glm::vec3 normal = synmer::math::ToGlm(mesh->mNormals[i]);

        float tw = (glm::dot(glm::cross(normal, T), B) < 0.0f) ? -1.0f : +1.0f;
        glm::vec4 tangent(T, tw);
        glm::vec2 texcoord(0, 0);
        if (mesh->mTextureCoords[0])
            texcoord = glm::vec2(synmer::math::ToGlm(mesh->mTextureCoords[0][i]));

        vertices.emplace_back(pos, normal, tangent, texcoord);
    }

    for (unsigned int i = 0; i < mesh->mNumFaces; i++)
    {
        aiFace face = mesh->mFaces[i];
        for (unsigned int j = 0; j < face.mNumIndices; j++)
            indices.push_back(face.mIndices[j]);
    }

    info.indexSize = indices.size() * sizeof(uint32_t) - info.indexOffset;
    info.indexCnt = info.indexSize / sizeof(uint32_t);

    infos.push_back(info);
    return {};
}

static synmer::common::Result<void> processNode(aiNode *node, const aiScene *scene,
                                                std::vector<synmer::render::Vertex> &vertices, std::vector<uint32_t> &indices,
                                                std::vector<synmer::render::MeshInfo> &infos)
{
    for (int i = 0; i < node->mNumMeshes; i++)
        if (auto result = processMesh(scene->mMeshes[node->mMeshes[i]], scene, vertices, indices, infos); !result)
            return result;

    for (unsigned int i = 0; i < node->mNumChildren; i++)
        if (auto result = processNode(node->mChildren[i], scene, vertices, indices, infos); !result)
            return result;
    return {};
}