#pragma once
#include <navigation/navmesh.hpp>
#include <filesystem>

namespace synmer::navmesh
{
    inline constexpr uint32_t NavMeshFileMagic = 0x4E4E5953; // "SYNN"
    inline constexpr uint32_t NavMeshFileVersion = 5;
    inline constexpr uint32_t MaxNavMeshTileBytes = 64u << 20;

    synmer::common::Result<void> WriteNavMeshFile(const std::filesystem::path &path, const std::vector<NavMeshTile> &tiles);
    synmer::common::Result<std::vector<NavMeshTile>> ReadNavMeshFile(const std::filesystem::path &path);
}
