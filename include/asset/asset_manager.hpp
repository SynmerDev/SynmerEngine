#ifndef ASSET_MANAGER_H
#define ASSET_MANAGER_H

#include <asset/asset_db_json.hpp>
#include <asset/asset_upload.hpp>
#include <filesystem>
#include <common.hpp>
#include <type_traits>
#include <unordered_set>
#include <array>
#include <atomic>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <thread>

namespace synmer::common
{
#define AM_GET_FUNC(tp)                          \
    static Result<tp *> Get##tp(AssetHandle id); \
    static Result<const tp *> Get##tp##ReadOnly(AssetHandle id);
#define AM_ITERATE_FUNC(tp) \
    static Result<void> Iterate##tp(std::function<void(const tp &)> op);

#define AM_OP_FUNCS(tp) \
    AM_GET_FUNC(tp)     \
    AM_ITERATE_FUNC(tp)

    class AssetManager
    {
    private:
        static constexpr size_t MaxJobs = 8;
        static constexpr size_t TargetUploadBytes = 16 * 1024 * 1024;

        static AssetManager *instance;
        AssetManager()
            : builtinAssets(std::make_unique<AssetDBJSON>(Paths::Engine(BuiltinAssetLUTPath))) {};
        ~AssetManager()
        {
            stopWorkers();
            assetDB.reset();
            builtinAssets.reset();
        }
        AssetManager(const AssetManager &);
        AssetManager &operator=(const AssetManager);

    public:
        static AssetManager *GetInstance()
        {
            SYNMER_FATAL_IF(instance == nullptr, "AssetManager not initialized!")
            return instance;
        }

        static AssetManager *Init(std::unique_ptr<AssetDBBase> &&db);

        static void Dispose()
        {
            delete instance;
            instance = nullptr;
        }

        static Result<void> BulkLoad(const std::filesystem::path &pth, bool builtIn = false)
        {
            if (builtIn)
                return instance->builtinAssets->BulkLoad(pth);
            return instance->assetDB->BulkLoad(pth);
        }

        static AssetDBBase *GetAssetDB() { return instance->assetDB.get(); }
        static AssetDBBase *GetBuiltinAssets() { return instance->builtinAssets.get(); }

#define SYNMER_DECLARE_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) AM_OP_FUNCS(tp)
        SYNMER_ASSET_TYPES(SYNMER_DECLARE_ASSET)
#undef SYNMER_DECLARE_ASSET

        static Result<std::unique_ptr<synmer::render::Texture2D>> LoadTexture2DUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::render::Mesh>> LoadMeshUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::render::ShaderModuleSet>> LoadVertFragShaderUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::render::ShaderModuleSet>> LoadComputeShaderUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::render::Pipeline>> LoadPipelineUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::render::Material>> LoadMaterialUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::anim::Skeleton>> LoadSkeletonUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::anim::Animation>> LoadAnimationUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::common::Font>> LoadFontUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::audio::AudioClip>> LoadAudioClipUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::navmesh::NavAgentConfig>> LoadNavAgentConfigUnique(const AssetHandle hdl);
        static Result<std::unique_ptr<synmer::navmesh::NavMeshTilesData>> LoadNavMeshTilesUnique(const AssetHandle hdl);

#define SYNMER_ASSET_LOAD_API(numericId, typeId, tp, label, cache, suffix, table, loader, field) \
    static Result<decltype(tp::val)> Load##loader(AssetHandle handle);                           \
    static Result<void> AsyncLoad##loader(AssetHandle handle);                                   \
    static Result<decltype(tp::val)> WaitAsyncLoad##loader(AssetHandle handle);                  \
    static Result<void> CancelAsyncLoad##loader(AssetHandle handle, bool wait = false);
        SYNMER_BATCH_ASSET_TYPES(SYNMER_ASSET_LOAD_API)
#undef SYNMER_ASSET_LOAD_API

        static Result<void> AsyncBatchLoad(LoadBatch &batch);
        static BatchResult WaitAsyncBatchLoad(const LoadBatch &batch);
        static Result<void> CancelAsyncBatchLoad(const LoadBatch &batch, bool wait = false);

        // Preflight checks may read database metadata but do not load runtime resources.
#define SYNMER_ASSET_VALIDATE_API(numericId, typeId, tp, label, cache, suffix, table, loader, field) static Result<void> Validate##loader(AssetHandle handle);
        SYNMER_BATCH_ASSET_TYPES(SYNMER_ASSET_VALIDATE_API)
#undef SYNMER_ASSET_VALIDATE_API

        static Result<std::shared_ptr<const SceneData>> LoadSceneData(AssetHandle handle);
        static Result<std::shared_ptr<const SceneData>> ReloadSceneData(AssetHandle handle);
        static Result<void> InvalidateSceneData(AssetHandle handle);
        static Result<SceneData> LoadSceneFile(const std::filesystem::path &path);
        static Result<void> PrepareSceneData(SceneData &data);

    private:
#define SYNMER_ASSET_GET(numericId, typeId, tp, label, cache, suffix, table, loader, field) static Result<tp *> get##tp(AssetHandle id);
        SYNMER_ASSET_TYPES(SYNMER_ASSET_GET)
#undef SYNMER_ASSET_GET

        template <typename A>
        static Result<A *> getAssetForLoad(Result<A *> found)
        {
            if (!found)
                return std::unexpected(found.error());
            if (*found && (*found)->loadTask)
                if (auto loaded = waitAsyncLoad(**found); !loaded)
                    return std::unexpected(loaded.error());
            return found;
        }

        struct LoadJob
        {
            std::shared_ptr<AssetLoadTaskState> task;
            std::move_only_function<void(AssetUploadContext &)> execute;
        };
        friend struct AssetLoadTaskState;
        AssetUploadTimeline uploadTimeline;
        std::array<std::deque<LoadJob>, ASSET_CNT_FLAG> loadQueues;
        std::mutex loadMutex;
        std::condition_variable loadReady;
        std::vector<std::thread> workers;
        size_t queuedLoads = 0;
        size_t nextLoadQueue = 0;
        bool stopping = false;

        void enqueueLoad(AssetType type, LoadJob job);
        LoadJob takeLoadJob();
        void runWorker();
        void stopWorkers();
        struct PendingLoads
        {
            std::vector<PipelineAsset *> pipelines;
            std::vector<MaterialAsset *> materials;
        };
        static Result<PendingLoads> expandLoadBatch(LoadBatch &batch);
        static Result<void> asyncLoadPipeline(PipelineAsset &asset);
        static Result<void> cancelBatchEntry(AssetType type, AssetHandle handle, bool wait);

        template <typename A, typename Load>
        static Result<decltype(A::val)> loadFromCacheOrUpdate(A &asset, Load &&load);

        template <typename A>
        static bool beginLoad(A &asset)
        {
            if (asset.val)
                return false;
            if (asset.loadState == AssetLoadState::Loading)
            {
                ++asset.loadReferences;
                return false;
            }
            const bool reuse = asset.loadState == AssetLoadState::Cancelled;
            asset.loadState = AssetLoadState::Loading;
            asset.loadReferences = 1;
            if (reuse)
                return false;
            asset.loadTask = std::make_shared<typename decltype(asset.loadTask)::element_type>();
            return true;
        }

        template <typename A, typename Load>
        static Result<void> asyncLoad(A &asset, Load load, AssetType queue = A::type)
        {
            if (beginLoad(asset))
                instance->enqueueLoad(queue, {asset.loadTask, [task = asset.loadTask.get(), load = std::move(load)](AssetUploadContext &upload) mutable
                                              { task->result = load(upload); }});
            return {};
        }

        static Result<std::shared_ptr<synmer::render::Pipeline>> waitAsyncLoad(PipelineAsset &asset);
        static Result<std::shared_ptr<synmer::render::Material>> waitAsyncLoad(MaterialAsset &asset);

        template <typename A>
        static Result<void> cancelDependentLoad(Result<A *> found, bool wait)
        {
            if (!found)
                return std::unexpected(found.error());
            auto *asset = *found;
            if (!asset)
                return std::unexpected("asset not found");
            if (asset->loadState != AssetLoadState::Loading)
            {
                if (wait && asset->loadState == AssetLoadState::Cancelled)
                    (void)waitAsyncLoad(*asset);
                return {};
            }
            LoadBatch batch{{A::type, {asset->id}}};
            if (auto result = expandLoadBatch(batch); !result)
                return std::unexpected(result.error());
            return CancelAsyncBatchLoad(batch, wait);
        }

        template <typename A>
        static void finishCancelled(Result<A *> found)
        {
            if (found && *found && (*found)->loadState == AssetLoadState::Cancelled)
                (void)waitAsyncLoad(**found);
        }

        template <typename A>
        static Result<decltype(A::val)> waitAsyncLoad(A &asset)
        {
            if (asset.val)
                return asset.val;
            if (!asset.loadTask)
                return std::unexpected("asset has no pending load");
            asset.loadTask->WaitForLoad();
            if (asset.loadState == AssetLoadState::Cancelled)
            {
                asset.loadTask.reset();
                asset.loadState = AssetLoadState::Unloaded;
                return std::unexpected("asset load was cancelled");
            }
            auto &loaded = asset.loadTask->result;
            asset.loadReferences = 0;
            if (loaded)
            {
                // Pipeline jobs may still be reading a completed shader task.
                asset.val = *loaded;
                asset.loadTask.reset();
                asset.loadState = AssetLoadState::Loaded;
                return asset.val;
            }
            asset.loadState = AssetLoadState::Failed;
            return std::unexpected(loaded.error());
        }

        template <typename A>
        static void cancelAsyncLoad(A &asset, bool wait)
        {
            if (asset.loadState == AssetLoadState::Loading && --asset.loadReferences == 0)
                asset.loadState = AssetLoadState::Cancelled;
            if (wait && asset.loadState == AssetLoadState::Cancelled)
            {
                asset.loadTask->WaitForLoad();
                asset.loadTask.reset();
                asset.loadState = AssetLoadState::Unloaded;
            }
        }

        static std::filesystem::path resolveAssetPath(AssetHandle handle, const std::filesystem::path &path);
        std::unique_ptr<AssetDBJSON> builtinAssets;
        std::unique_ptr<AssetDBBase> assetDB;
        std::unordered_map<AssetHandle, std::unordered_set<AssetHandle>> sceneDependencies;
        std::unordered_map<AssetHandle, std::unordered_set<AssetHandle>> sceneDependents;

        Result<std::shared_ptr<const SceneData>> loadSceneData(
            AssetHandle handle, std::vector<AssetHandle> &stack);
        Result<void> expandSceneData(SceneData &data, std::vector<AssetHandle> &stack);
        Result<void> resolveSceneAssets(SceneData &data);

        Result<void> checkPath(AssetHandle handle, const std::filesystem::path &path) const;

        template <typename Get>
        static Result<void> validateAsset(AssetHandle handle, Get get)
        {
            if (!instance)
                return std::unexpected("AssetManager is not initialized");
            if (handle == 0)
                return std::unexpected("required asset is empty");
            auto asset = get(handle);
            if (!asset)
                return std::unexpected(asset.error());
            if (auto result = instance->checkAsset(*asset); !result)
                return std::unexpected("asset " + std::to_string(handle) + ": " + result.error());
            return {};
        }

        template <typename Asset>
        Result<void> checkAsset(const Asset *asset) const
        {
            if (!asset)
                return std::unexpected("asset not found");
            if (asset->val)
                return {};
            if constexpr (std::is_same_v<Asset, MeshAsset>)
                if (asset->id == BUILTIN_MESH_PLANE_ID)
                    return {};
            return checkPath(asset->id, asset->path);
        }

        Result<void> checkAsset(const PipelineAsset *pipeline) const;
        Result<void> checkAsset(const MaterialAsset *material) const;
        Result<void> checkAsset(const VFShaderAsset *shader) const;
        Result<void> checkAsset(const NavAgentConfigAsset *agentConfig) const;
        Result<void> checkAsset(const PhysicsShapeAsset *shape) const;

        Result<void> initBuiltinAssets();
    };
}

#undef AM_GET_FUNC
#undef AM_ITERATE_FUNC
#undef AM_OP_FUNCS

#endif
