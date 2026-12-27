#ifndef MESH_H
#define MESH_H

#include <render/buffer.hpp>
#include <binary_io.hpp>
#include <render/render_common.hpp>
#include <algorithm>
#include <concepts>
#include <cstring>
#include <iostream>
#include <limits>
#include <span>
#include <vector>
#include <ozz/base/maths/simd_math.h>

namespace synmer::render
{
    struct Vertex
    {
        glm::vec3 pos;
        glm::vec3 normal;
        glm::vec4 tangent;
        glm::vec2 texCoord;

        Vertex() = default;
        Vertex(glm::vec3 pos, glm::vec3 normal, glm::vec4 tangent, glm::vec2 texCoord)
            : pos(pos), normal(normal), tangent(tangent), texCoord(texCoord) {}
    };

    struct SkinVertex
    {
        glm::vec3 pos;
        glm::vec3 normal;
        glm::vec4 tangent;
        glm::vec2 texCoord;
        glm::vec4 weights;
        glm::uvec4 jointIDs;
    };

    struct MeshInfo
    {
        uint64_t vertexOffset;
        uint64_t vertexSize;
        uint64_t vertexCnt;
        uint64_t indexOffset;
        uint64_t indexSize;
        uint64_t indexCnt;

        MeshInfo() = default;
        MeshInfo(uint64_t voffset, uint64_t vsize, uint64_t vcnt,
                 uint64_t ioffset, uint64_t isize, uint64_t icnt)
            : vertexOffset(voffset), vertexSize(vsize), vertexCnt(vcnt), indexOffset(ioffset), indexSize(isize), indexCnt(icnt) {}

        uint64_t getVertexUnitSize() const { return vertexSize / vertexCnt; }
        uint64_t getIndexUnitSize() const { return indexSize / indexCnt; }
    };

    struct MeshLod
    {
        float lodSwitchThreshold;
        std::vector<MeshInfo> infos;
    };

    inline constexpr uint32_t MESH_MAGIC = 0x4d4e5953; // SYNM
    inline constexpr uint32_t MESH_VERSION = 1;

    template <typename T>
    concept AllowedIndexType = std::same_as<T, uint16_t> || std::same_as<T, uint32_t>;

    class Mesh
    {
    public:
        synmer::common::AssetHandle handle;
        std::unique_ptr<DeviceBuffer> vertexBuffer;
        std::unique_ptr<DeviceBuffer> indexBuffer;
        std::vector<ozz::math::Float4x4> invBindMatrices;
        std::vector<int> joints;
        std::vector<MeshInfo> infos;
        AABB bounds;
        std::vector<MeshLod> lods;

        template <typename VT, AllowedIndexType IT>
        Mesh(const synmer::common::AssetHandle hdl, const std::span<const VT> vertices, const std::span<const IT> indices)
            : handle(hdl),
              vertexBuffer(std::make_unique<DeviceBuffer>(vertices.size_bytes(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)),
              indexBuffer(std::make_unique<DeviceBuffer>(indices.size_bytes(), VK_BUFFER_USAGE_INDEX_BUFFER_BIT))
        {
            vertexBuffer->ToBuffer(0, vertices.data(), vertices.size_bytes());
            indexBuffer->ToBuffer(0, indices.data(), indices.size_bytes());
            infos.emplace_back(0, vertexBuffer->bufferSize, vertices.size(), 0, indexBuffer->bufferSize, indices.size());
            bounds = calculateBounds(infos, vertices.data(), indices.data());
        }

        Mesh(synmer::common::AssetHandle hdl, std::unique_ptr<DeviceBuffer> vertices, std::unique_ptr<DeviceBuffer> indices,
             std::vector<MeshInfo> &&infos, const AABB &bounds,
             std::vector<ozz::math::Float4x4> &&invBindMatrices, std::vector<int> &&joints,
             std::vector<MeshLod> &&lods = {})
            : handle(hdl), vertexBuffer(std::move(vertices)), indexBuffer(std::move(indices)),
              invBindMatrices(std::move(invBindMatrices)), joints(std::move(joints)),
              infos(std::move(infos)), bounds(bounds), lods(std::move(lods)) {}

        ~Mesh() {}

        void ReadData(std::vector<char> &vertexData, std::vector<char> &indexData) const
        {
            vertexData.resize(vertexBuffer->bufferSize);
            vertexBuffer->FromBuffer(0, vertexData.data(), vertexData.size());
            indexData.resize(indexBuffer->bufferSize);
            indexBuffer->FromBuffer(0, indexData.data(), indexData.size());
        }

        const std::vector<MeshInfo> &GetLodInfos(uint32_t lod) const
        {
            return lod == 0 ? infos : lods[lod - 1].infos;
        }

        uint32_t SelectLod(const glm::mat4 &viewProjection, const glm::mat4 &model, uint32_t selectedLod) const
        {
            if (lods.empty())
                return 0;

            const glm::mat4 mvp = viewProjection * model;
            float minY = std::numeric_limits<float>::infinity();
            float maxY = -std::numeric_limits<float>::infinity();
            for (uint32_t corner = 0; corner < 8; ++corner)
            {
                const glm::vec3 point((corner & 1) ? bounds.max.x : bounds.min.x,
                                      (corner & 2) ? bounds.max.y : bounds.min.y,
                                      (corner & 4) ? bounds.max.z : bounds.min.z);
                const glm::vec4 clip = mvp * glm::vec4(point, 1.0f);
                if (clip.w <= 0.0f || clip.z <= 0.0f)
                    return 0;
                const float y = clip.y / clip.w;
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
            }
            const float screenHeightRatio = (maxY - minY) * 0.5f;
            uint32_t next = selectedLod;
            while (next > 0 && screenHeightRatio > lods[next - 1].lodSwitchThreshold * 1.1f)
                --next;
            while (next < lods.size() && screenHeightRatio < lods[next].lodSwitchThreshold * 0.9f)
                ++next;
            return next;
        }

        void Render(VkCommandBuffer &commandBuffer, uint32_t lod = 0) const
        {
            VkIndexType indexType = VK_INDEX_TYPE_MAX_ENUM;
            const auto &primitives = GetLodInfos(lod);
            for (uint32_t i = 0; i < primitives.size(); ++i)
                RenderPrimitive(commandBuffer, i, indexType, lod);
        }

        // Reset prevIndexType when switching meshes to bind both buffers.
        void RenderPrimitive(VkCommandBuffer &commandBuffer, uint32_t idx, VkIndexType &prevIndexType, uint32_t lod = 0) const
        {
            if (prevIndexType == VK_INDEX_TYPE_MAX_ENUM)
            {
                VkDeviceSize offset = 0;
                vkCmdBindVertexBuffers(commandBuffer, 0, 1, &(vertexBuffer->buffer), &offset);
            }
            auto &info = GetLodInfos(lod)[idx];
            VkIndexType indexType = getIndexType(info);
            if (indexType != prevIndexType)
            {
                vkCmdBindIndexBuffer(commandBuffer, indexBuffer->buffer, 0, indexType);
                prevIndexType = indexType;
            }

            vkCmdDrawIndexed(commandBuffer, info.indexCnt, 1,
                             info.indexOffset / info.getIndexUnitSize(),
                             info.vertexOffset / info.getVertexUnitSize(), 0);
        }

        template <typename VT, AllowedIndexType IT>
        static void MeshDataToBinary(std::ostream &binary, const std::vector<MeshInfo> &infos,
                                     const std::span<const VT> &vertices, const std::span<const IT> &indices,
                                     const std::vector<MeshLod> &lods = {})
        {
            uint64_t vsize = vertices.size_bytes();
            uint64_t isize = indices.size_bytes();
            writeHeader(binary, infos, vertices.data(), indices.data(), lods);
            synmer::common::WriteBytes(binary, &vsize, sizeof(uint64_t));
            synmer::common::WriteBytes(binary, vertices.data(), vsize);
            synmer::common::WriteBytes(binary, &isize, sizeof(uint64_t));
            synmer::common::WriteBytes(binary, indices.data(), isize);
        }

        static void MeshDataToBinary(std::ostream &binary, const std::vector<MeshInfo> &infos,
                                     const CPUBuffer<> &vertices, const CPUBuffer<> &indices,
                                     const std::vector<MeshLod> &lods = {})
        {
            writeHeader(binary, infos, vertices.data, indices.data, lods);
            vertices.WriteToBinaryStream(binary);
            indices.WriteToBinaryStream(binary);
        }

        static void MeshDataToBinary(std::ostream &binary, const std::vector<MeshInfo> &infos,
                                     const CPUBuffer<> &vertices, const CPUBuffer<> &indices,
                                     const CPUBuffer<> &invBindMatrices, const std::vector<int> &joints)
        {
            MeshDataToBinary(binary, infos, vertices, indices);
            invBindMatrices.WriteToBinaryStream(binary);
            uint32_t jointCnt = joints.size();
            synmer::common::WriteBytes(binary, &jointCnt, sizeof(uint32_t));
            synmer::common::WriteBytes(binary, joints.data(), jointCnt * sizeof(int));
        }

    private:
        static void writeHeader(std::ostream &binary, const std::vector<MeshInfo> &infos,
                                const void *vertices, const void *indices, const std::vector<MeshLod> &lods)
        {
            synmer::common::WriteBytes(binary, &MESH_MAGIC, sizeof(MESH_MAGIC));
            synmer::common::WriteBytes(binary, &MESH_VERSION, sizeof(MESH_VERSION));
            const AABB bounds = calculateBounds(infos, vertices, indices);
            const uint32_t infoCnt = infos.size();
            synmer::common::WriteBytes(binary, &bounds.min, 3 * sizeof(float));
            synmer::common::WriteBytes(binary, &bounds.max, 3 * sizeof(float));
            synmer::common::WriteBytes(binary, &infoCnt, sizeof(infoCnt));
            synmer::common::WriteBytes(binary, infos.data(), infoCnt * sizeof(MeshInfo));
            const uint32_t lodCount = static_cast<uint32_t>(lods.size());
            synmer::common::WriteBytes(binary, &lodCount, sizeof(lodCount));
            for (const auto &lod : lods)
            {
                synmer::common::WriteBytes(binary, &lod.lodSwitchThreshold, sizeof(lod.lodSwitchThreshold));
                synmer::common::WriteBytes(binary, lod.infos.data(), infoCnt * sizeof(MeshInfo));
            }
        }

        static AABB calculateBounds(const std::vector<MeshInfo> &infos, const void *vertices, const void *indices)
        {
            AABB bounds{glm::vec3(std::numeric_limits<float>::max()),
                        glm::vec3(std::numeric_limits<float>::lowest())};
            bool hasIndices = false;
            const char *vertexData = static_cast<const char *>(vertices);
            const char *indexData = static_cast<const char *>(indices);
            // Every mesh vertex layout starts with its local-space position.
            for (const MeshInfo &info : infos)
            {
                if (info.indexCnt == 0)
                    continue;
                hasIndices = true;
                const uint64_t stride = info.getVertexUnitSize();
                const uint64_t indexStride = info.getIndexUnitSize();
                for (uint64_t i = 0; i < info.indexCnt; ++i)
                {
                    uint32_t index;
                    const char *source = indexData + info.indexOffset + i * indexStride;
                    if (indexStride == sizeof(uint16_t))
                    {
                        uint16_t shortIndex;
                        std::memcpy(&shortIndex, source, sizeof(shortIndex));
                        index = shortIndex;
                    }
                    else
                        std::memcpy(&index, source, sizeof(index));
                    glm::vec3 position;
                    std::memcpy(&position, vertexData + info.vertexOffset + index * stride, 3 * sizeof(float));
                    bounds.min = glm::min(bounds.min, position);
                    bounds.max = glm::max(bounds.max, position);
                }
            }
            return hasIndices ? bounds : AABB{};
        }

        VkIndexType getIndexType(const MeshInfo &info) const
        {
            if (info.getIndexUnitSize() == 2)
                return VK_INDEX_TYPE_UINT16;
            return VK_INDEX_TYPE_UINT32;
        }
    };
}

#endif
