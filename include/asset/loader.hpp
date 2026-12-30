#pragma once

#include <asset/asset.hpp>

namespace synmer::common
{
    class AssetUploadContext;

    Result<std::unique_ptr<synmer::render::Texture2D>> loadTexture2D(const AssetHandle hdl, const TextureAsset &asset, const std::filesystem::path &fullPath, AssetUploadContext *upload = nullptr);
    Result<std::unique_ptr<synmer::render::Mesh>> loadMesh(const AssetHandle hdl, const std::filesystem::path &path, AssetUploadContext *upload = nullptr);
    Result<std::unique_ptr<synmer::render::ShaderModuleSet>> loadVertFragShader(const std::filesystem::path &vpth, const std::filesystem::path &fpth);
    Result<std::unique_ptr<synmer::render::ShaderModuleSet>> loadComputeShader(const std::filesystem::path &pth);
    Result<std::unique_ptr<synmer::render::Material>> loadMaterial(const MaterialAsset &asset, bool waitAsync = false);
    Result<std::unique_ptr<synmer::anim::Skeleton>> loadSkeleton(const SkeletonAsset &asset, const std::filesystem::path &fullPath);
    Result<std::unique_ptr<synmer::anim::Animation>> loadAnimation(const AnimationAsset &asset, const std::filesystem::path &fullPath);
    Result<std::unique_ptr<Font>> loadFont(const FontAsset &asset, const std::filesystem::path &fullPath, AssetUploadContext *upload = nullptr);
    Result<std::unique_ptr<synmer::audio::AudioClip>> loadAudioClip(const AudioClipAsset &asset, const std::filesystem::path &fullPath);
    Result<std::unique_ptr<synmer::navmesh::NavAgentConfig>> loadNavAgentConfig(const NavAgentConfigAsset &asset);
    Result<std::unique_ptr<synmer::physics::PhyscisShape>> loadPhysicsShapeAsset(const PhysicsShapeAsset &asset);
    Result<std::unique_ptr<synmer::navmesh::NavMeshTilesData>> loadNavMeshTiles(const NavMeshTilesAsset &asset, const std::filesystem::path &fullPath);
}
