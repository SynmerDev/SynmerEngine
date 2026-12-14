#include <asset/asset_manager.hpp>
#include <scene.hpp>
#include <vector>
#include <fstream>
#include <string>
#include <algorithm>
#include <span>

namespace synmer::common
{
    AssetManager *AssetManager::instance = nullptr;

    extern const std::vector<synmer::render::Vertex> planeVertices;
    extern const std::vector<uint32_t> planeIndices;

    AssetManager *AssetManager::Init(std::unique_ptr<AssetDBBase> &&db)
    {
        auto *manager = new AssetManager();
        manager->assetDB = std::move(db);
        auto result = manager->assetDB->Init();
        SYNMER_FATAL_IF(!result, "Cannot initialize asset database: {}", result.error())
        result = manager->initBuiltinAssets();
        SYNMER_FATAL_IF(!result, "Cannot initialize builtin assets: {}", result.error())
        instance = manager;
        return manager;
    }

    std::filesystem::path AssetManager::resolveAssetPath(AssetHandle handle, const std::filesystem::path &path)
    {
        return handle < CUSTOM_ASSET_ID_ST ? Paths::Engine(path) : Paths::Project(path);
    }

    Result<void> AssetManager::initBuiltinAssets()
    {
        if (auto result = builtinAssets->Init(); !result)
            return result;
        MeshAsset plane(BUILTIN_MESH_PLANE_ID, "Plane", "");
        plane.val = std::make_shared<synmer::render::Mesh>(BUILTIN_MESH_PLANE_ID,
                                                           std::span<const synmer::render::Vertex>(planeVertices),
                                                           std::span<const uint32_t>(planeIndices));
        plane.loadState = AssetLoadState::Loaded;
        builtinAssets->SetMeshAsset(std::move(plane));
        PhysicsShapeAsset shape;
        shape.id = BUILTIN_PHYSICS_SHAPE_BOX_ID;
        shape.name = "Box";
        builtinAssets->SetPhysicsShapeAsset(std::move(shape));
        PhysicsShapeAsset capsule;
        capsule.id = BUILTIN_PHYSICS_SHAPE_CAPSULE_ID;
        capsule.name = "Capsule";
        capsule.shape.type = synmer::physics::PHYSICS_SHAPE_CAPSULE;
        builtinAssets->SetPhysicsShapeAsset(std::move(capsule));
        return {};
    }

#define AM_GET_IMPL(tp)                                                                              \
    Result<tp *> AssetManager::get##tp(AssetHandle id)                                               \
    {                                                                                                \
        if (id < CUSTOM_ASSET_ID_ST)                                                                 \
            return instance->builtinAssets->get##tp(id);                                             \
        return instance->assetDB->get##tp(id);                                                       \
    }                                                                                                \
    Result<const tp *> AssetManager::Get##tp##ReadOnly(AssetHandle id)                               \
    {                                                                                                \
        auto found = get##tp(id);                                                                    \
        if (!found)                                                                                  \
            return std::unexpected(found.error());                                                   \
        return *found;                                                                               \
    }                                                                                                \
    Result<tp *> AssetManager::Get##tp(AssetHandle id)                                               \
    {                                                                                                \
        auto found = get##tp(id);                                                                    \
        if (!found)                                                                                  \
            return std::unexpected(found.error());                                                   \
        if (*found && (*found)->loadTask)                                                            \
        {                                                                                            \
            (void)waitAsyncLoad(**found);                                                            \
            (*found)->loadTask.reset();                                                              \
            (*found)->loadReferences = 0;                                                            \
            (*found)->loadState = (*found)->val ? AssetLoadState::Loaded : AssetLoadState::Unloaded; \
        }                                                                                            \
        return found;                                                                                \
    }

#define SYNMER_DECLARE_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) AM_GET_IMPL(tp)
    SYNMER_ASSET_TYPES(SYNMER_DECLARE_ASSET)
#undef SYNMER_DECLARE_ASSET

#undef AM_GET_IMPL

#define AM_ITERATE_IMPL(tp)                                                    \
    Result<void> AssetManager::Iterate##tp(std::function<void(const tp &)> op) \
    {                                                                          \
        if (auto result = instance->builtinAssets->Iterate##tp(op); !result)   \
            return result;                                                     \
        return instance->assetDB->Iterate##tp(op);                             \
    }

#define SYNMER_DECLARE_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) AM_ITERATE_IMPL(tp)
    SYNMER_ASSET_TYPES(SYNMER_DECLARE_ASSET)
#undef SYNMER_DECLARE_ASSET

#undef AM_ITERATE_IMPL
};
