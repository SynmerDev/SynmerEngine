#include <asset/asset_manager.hpp>
#include <asset/loader.hpp>

namespace synmer::common
{
    void AssetLoadTaskState::WaitForLoad() const
    {
        cpuComplete.wait(false, std::memory_order_acquire);
        if (timelineValue != 0)
            AssetManager::instance->uploadTimeline.Wait(timelineValue);
    }

    Result<void> AssetManager::AsyncLoadTexture2D(AssetHandle handle)
    {
        auto found = getTextureAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        auto *asset = *found;
        if (!asset)
            return std::unexpected("Texture2D " + std::to_string(handle) + ": asset not found");
        return asyncLoad(*asset, [asset, path = resolveAssetPath(handle, asset->path), handle](AssetUploadContext &upload)
                         { return loadTexture2D(handle, *asset, path, &upload); });
    }

    Result<std::shared_ptr<synmer::render::Texture2D>> AssetManager::WaitAsyncLoadTexture2D(AssetHandle handle)
    {
        auto found = getTextureAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Texture2D " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadTexture2D(AssetHandle handle, bool wait)
    {
        auto found = getTextureAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Texture2D " + std::to_string(handle) + ": asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    Result<void> AssetManager::AsyncLoadMesh(AssetHandle handle)
    {
        auto found = getMeshAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        auto *asset = *found;
        if (!asset)
            return std::unexpected("Mesh " + std::to_string(handle) + ": asset not found");
        return asyncLoad(*asset, [path = resolveAssetPath(handle, asset->path), handle](AssetUploadContext &upload)
                         { return loadMesh(handle, path, &upload); });
    }

    Result<std::shared_ptr<synmer::render::Mesh>> AssetManager::WaitAsyncLoadMesh(AssetHandle handle)
    {
        auto found = getMeshAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Mesh " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadMesh(AssetHandle handle, bool wait)
    {
        auto found = getMeshAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Mesh " + std::to_string(handle) + ": asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    Result<void> AssetManager::AsyncLoadVertFragShader(AssetHandle handle)
    {
        auto found = getVFShaderAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        auto *asset = *found;
        if (!asset)
            return std::unexpected("VertFragShader " + std::to_string(handle) + ": asset not found");
        return asyncLoad(*asset, [path = resolveAssetPath(handle, asset->path), fragmentPath = resolveAssetPath(handle, asset->fragPath)](AssetUploadContext &)
                         { return loadVertFragShader(path, fragmentPath); });
    }

    Result<std::shared_ptr<synmer::render::ShaderModuleSet>> AssetManager::WaitAsyncLoadVertFragShader(AssetHandle handle)
    {
        auto found = getVFShaderAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("VertFragShader " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadVertFragShader(AssetHandle handle, bool wait)
    {
        auto found = getVFShaderAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("VertFragShader " + std::to_string(handle) + ": asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    Result<void> AssetManager::AsyncLoadComputeShader(AssetHandle handle)
    {
        auto found = getComputeShaderAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        auto *asset = *found;
        if (!asset)
            return std::unexpected("ComputeShader " + std::to_string(handle) + ": asset not found");
        return asyncLoad(*asset, [path = resolveAssetPath(handle, asset->path)](AssetUploadContext &)
                         { return loadComputeShader(path); });
    }

    Result<std::shared_ptr<synmer::render::ShaderModuleSet>> AssetManager::WaitAsyncLoadComputeShader(AssetHandle handle)
    {
        auto found = getComputeShaderAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("ComputeShader " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadComputeShader(AssetHandle handle, bool wait)
    {
        auto found = getComputeShaderAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("ComputeShader " + std::to_string(handle) + ": asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    Result<void> AssetManager::AsyncLoadPipeline(AssetHandle handle)
    {
        LoadBatch batch{{ASSET_PIPELINE, {handle}}};
        return AsyncBatchLoad(batch);
    }

    Result<std::shared_ptr<synmer::render::Pipeline>> AssetManager::WaitAsyncLoadPipeline(AssetHandle handle)
    {
        auto found = getPipelineAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("pipeline " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadPipeline(AssetHandle handle, bool wait)
    {
        return cancelDependentLoad(getPipelineAsset(handle), wait);
    }

    Result<std::shared_ptr<synmer::render::Pipeline>> AssetManager::waitAsyncLoad(PipelineAsset &asset)
    {
        if (asset.loadState == AssetLoadState::Loading)
        {
            if (asset.isCompute)
                (void)WaitAsyncLoadComputeShader(asset.shader);
            else
                (void)WaitAsyncLoadVertFragShader(asset.shader);
        }
        else if (asset.loadState == AssetLoadState::Cancelled)
        {
            if (asset.isCompute)
                finishCancelled(getComputeShaderAsset(asset.shader));
            else
                finishCancelled(getVFShaderAsset(asset.shader));
        }
        return waitAsyncLoad<PipelineAsset>(asset);
    }

    Result<void> AssetManager::AsyncLoadMaterial(AssetHandle handle)
    {
        LoadBatch batch{{ASSET_MATERIAL, {handle}}};
        return AsyncBatchLoad(batch);
    }

    Result<std::shared_ptr<synmer::render::Material>> AssetManager::WaitAsyncLoadMaterial(AssetHandle handle)
    {
        auto found = getMaterialAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Material " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadMaterial(AssetHandle handle, bool wait)
    {
        return cancelDependentLoad(getMaterialAsset(handle), wait);
    }

    Result<std::shared_ptr<synmer::render::Material>> AssetManager::waitAsyncLoad(MaterialAsset &asset)
    {
        if (asset.loadState == AssetLoadState::Cancelled)
        {
            for (auto texture : asset.textures)
                finishCancelled(getTextureAsset(texture));
            finishCancelled(getPipelineAsset(asset.pipeline));
        }
        else if (asset.loadState == AssetLoadState::Loading)
            asset.loadTask->result = loadMaterial(asset, true);
        return waitAsyncLoad<MaterialAsset>(asset);
    }

    Result<void> AssetManager::AsyncLoadSkeleton(AssetHandle handle)
    {
        auto found = getSkeletonAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        auto *asset = *found;
        if (!asset)
            return std::unexpected("Skeleton " + std::to_string(handle) + ": asset not found");
        return asyncLoad(*asset, [asset, path = resolveAssetPath(handle, asset->path)](AssetUploadContext &)
                         { return loadSkeleton(*asset, path); });
    }

    Result<std::shared_ptr<synmer::anim::Skeleton>> AssetManager::WaitAsyncLoadSkeleton(AssetHandle handle)
    {
        auto found = getSkeletonAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Skeleton " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadSkeleton(AssetHandle handle, bool wait)
    {
        auto found = getSkeletonAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Skeleton " + std::to_string(handle) + ": asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    Result<void> AssetManager::AsyncLoadAnimation(AssetHandle handle)
    {
        auto found = getAnimationAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        auto *asset = *found;
        if (!asset)
            return std::unexpected("Animation " + std::to_string(handle) + ": asset not found");
        return asyncLoad(*asset, [asset, path = resolveAssetPath(handle, asset->path)](AssetUploadContext &)
                         { return loadAnimation(*asset, path); });
    }

    Result<std::shared_ptr<synmer::anim::Animation>> AssetManager::WaitAsyncLoadAnimation(AssetHandle handle)
    {
        auto found = getAnimationAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Animation " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadAnimation(AssetHandle handle, bool wait)
    {
        auto found = getAnimationAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Animation " + std::to_string(handle) + ": asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    Result<void> AssetManager::AsyncLoadFont(AssetHandle handle)
    {
        auto found = getFontAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        auto *asset = *found;
        if (!asset)
            return std::unexpected("Font " + std::to_string(handle) + ": asset not found");
        return asyncLoad(*asset, [asset, path = resolveAssetPath(handle, asset->path)](AssetUploadContext &upload)
                         { return loadFont(*asset, path, &upload); });
    }

    Result<std::shared_ptr<Font>> AssetManager::WaitAsyncLoadFont(AssetHandle handle)
    {
        auto found = getFontAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Font " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadFont(AssetHandle handle, bool wait)
    {
        auto found = getFontAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("Font " + std::to_string(handle) + ": asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    Result<void> AssetManager::AsyncLoadAudioClip(AssetHandle handle)
    {
        auto found = getAudioClipAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        auto *asset = *found;
        if (!asset)
            return std::unexpected("AudioClip " + std::to_string(handle) + ": asset not found");
        return asyncLoad(*asset, [asset, path = resolveAssetPath(handle, asset->path)](AssetUploadContext &)
                         { return loadAudioClip(*asset, path); });
    }

    Result<std::shared_ptr<synmer::audio::AudioClip>> AssetManager::WaitAsyncLoadAudioClip(AssetHandle handle)
    {
        auto found = getAudioClipAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("AudioClip " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadAudioClip(AssetHandle handle, bool wait)
    {
        auto found = getAudioClipAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("AudioClip " + std::to_string(handle) + ": asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    Result<void> AssetManager::AsyncLoadPhysicsShape(AssetHandle handle)
    {
        auto found = getPhysicsShapeAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("physics shape asset not found");
        auto *asset = *found;
        return asyncLoad(*asset, [asset](AssetUploadContext &)
                         { return loadPhysicsShapeAsset(*asset); });
    }

    Result<std::shared_ptr<synmer::physics::PhyscisShape>> AssetManager::WaitAsyncLoadPhysicsShape(AssetHandle handle)
    {
        auto found = getPhysicsShapeAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("physics shape asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadPhysicsShape(AssetHandle handle, bool wait)
    {
        auto found = getPhysicsShapeAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("physics shape asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    Result<void> AssetManager::AsyncLoadNavAgentConfig(AssetHandle handle)
    {
        auto found = getNavAgentConfigAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        auto *asset = *found;
        if (!asset)
            return std::unexpected("NavAgentConfig " + std::to_string(handle) + ": asset not found");
        return asyncLoad(*asset, [asset](AssetUploadContext &)
                         { return loadNavAgentConfig(*asset); });
    }

    Result<std::shared_ptr<synmer::navmesh::NavAgentConfig>> AssetManager::WaitAsyncLoadNavAgentConfig(AssetHandle handle)
    {
        auto found = getNavAgentConfigAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("NavAgentConfig " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadNavAgentConfig(AssetHandle handle, bool wait)
    {
        auto found = getNavAgentConfigAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("NavAgentConfig " + std::to_string(handle) + ": asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    Result<void> AssetManager::AsyncLoadNavMeshTiles(AssetHandle handle)
    {
        auto found = getNavMeshTilesAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        auto *asset = *found;
        if (!asset)
            return std::unexpected("NavMesh " + std::to_string(handle) + ": asset not found");
        return asyncLoad(*asset, [asset, path = resolveAssetPath(handle, asset->path)](AssetUploadContext &)
                         { return loadNavMeshTiles(*asset, path); });
    }

    Result<std::shared_ptr<synmer::navmesh::NavMeshTilesData>> AssetManager::WaitAsyncLoadNavMeshTiles(AssetHandle handle)
    {
        auto found = getNavMeshTilesAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("NavMesh " + std::to_string(handle) + ": asset not found");
        return waitAsyncLoad(**found);
    }

    Result<void> AssetManager::CancelAsyncLoadNavMeshTiles(AssetHandle handle, bool wait)
    {
        auto found = getNavMeshTilesAsset(handle);
        if (!found)
            return std::unexpected(found.error());
        if (!*found)
            return std::unexpected("NavMesh " + std::to_string(handle) + ": asset not found");
        cancelAsyncLoad(**found, wait);
        return {};
    }

    void AssetManager::enqueueLoad(AssetType type, LoadJob job)
    {
        if (workers.empty())
        {
            const auto count = std::max(1u, std::thread::hardware_concurrency());
            for (unsigned i = 0; i < count; ++i)
                workers.emplace_back(&AssetManager::runWorker, this);
        }
        {
            std::lock_guard lock(loadMutex);
            loadQueues[type].push_back(std::move(job));
            ++queuedLoads;
        }
        loadReady.notify_one();
    }

    AssetManager::LoadJob AssetManager::takeLoadJob()
    {
        while (loadQueues[nextLoadQueue].empty())
            nextLoadQueue = (nextLoadQueue + 1) % ASSET_CNT_FLAG;
        auto &queue = loadQueues[nextLoadQueue];
        LoadJob job = std::move(queue.front());
        queue.pop_front();
        --queuedLoads;
        nextLoadQueue = (nextLoadQueue + 1) % ASSET_CNT_FLAG;
        return job;
    }

    void AssetManager::runWorker()
    {
        AssetUploadContext upload(uploadTimeline);
        for (;;)
        {
            LoadJob job;
            {
                std::unique_lock lock(loadMutex);
                if (queuedLoads == 0 && !stopping)
                {
                    lock.unlock();
                    upload.Drain();
                    lock.lock();
                    loadReady.wait(lock, [this]
                                   { return stopping || queuedLoads != 0; });
                }
                if (queuedLoads == 0)
                    return;
                job = takeLoadJob();
            }
            std::array<std::shared_ptr<AssetLoadTaskState>, MaxJobs> uploadTasks;
            size_t uploadCount = 0;

            for (size_t i = 0; i < MaxJobs; ++i)
            {
                const auto stagedBytes = upload.GetStagedBytes();
                job.execute(upload);
                if (upload.GetStagedBytes() != stagedBytes)
                    uploadTasks[uploadCount++] = std::move(job.task);
                else
                    job.task->Complete();

                if (i + 1 == MaxJobs || upload.GetStagedBytes() >= TargetUploadBytes)
                    break;
                std::lock_guard lock(loadMutex);
                if (queuedLoads == 0)
                    break;
                job = takeLoadJob();
            }

            const auto value = upload.Submit();
            for (size_t i = 0; i < uploadCount; ++i)
                uploadTasks[i]->Complete(value);
        }
    }

    void AssetManager::stopWorkers()
    {
        {
            std::lock_guard lock(loadMutex);
            stopping = true;
        }
        loadReady.notify_all();
        for (auto &worker : workers)
            worker.join();
        workers.clear();
    }

    Result<AssetManager::PendingLoads> AssetManager::expandLoadBatch(LoadBatch &batch)
    {
        PendingLoads pending;
        for (const auto &[type, handles] : batch)
            if (type < ASSET_TEXTURE || type >= ASSET_CNT_FLAG || type == ASSET_SCENE)
                return std::unexpected("unsupported resource type in load batch");

        if (auto materials = batch.find(ASSET_MATERIAL); materials != batch.end())
        {
            for (auto handle : materials->second)
            {
                auto found = getMaterialAsset(handle);
                if (!found)
                    return std::unexpected(found.error());
                auto *asset = *found;
                if (!asset)
                    return std::unexpected("material " + std::to_string(handle) + ": asset not found");
                if (asset->val)
                    continue;
                pending.materials.push_back(asset);
                batch[ASSET_TEXTURE].insert(asset->textures.begin(), asset->textures.end());
                batch[ASSET_PIPELINE].insert(asset->pipeline);
            }
        }
        if (auto pipelines = batch.find(ASSET_PIPELINE); pipelines != batch.end())
        {
            for (auto handle : pipelines->second)
            {
                auto found = getPipelineAsset(handle);
                if (!found)
                    return std::unexpected(found.error());
                auto *asset = *found;
                if (!asset)
                    return std::unexpected("pipeline " + std::to_string(handle) + ": asset not found");
                if (asset->val)
                    continue;
                pending.pipelines.push_back(asset);
                batch[asset->GetShaderType()].insert(asset->shader);
            }
        }
        return pending;
    }

    Result<void> AssetManager::asyncLoadPipeline(PipelineAsset &asset)
    {
        auto schedule = [&](auto found) -> Result<void>
        {
            if (!found)
                return std::unexpected(found.error());
            const auto *dependency = *found;
            // Use the shader FIFO so a worker can only wait for an already dispatched producer.
            return asyncLoad(asset, [shader = dependency->val, task = dependency->loadTask, config = asset.GetConfig(),
                                     id = asset.id](AssetUploadContext &) -> Result<std::unique_ptr<synmer::render::Pipeline>>
            {
                const auto context = "pipeline " + std::to_string(id) + ": ";
                if (task)
                {
                    task->WaitForLoad();
                    if (!task->result)
                        return std::unexpected(context + task->result.error());
                }
                auto pipeline = synmer::render::Pipeline::Create(task ? *task->result : shader, config);
                if (!pipeline)
                    return std::unexpected(context + pipeline.error());
                return pipeline;
            }, asset.GetShaderType());
        };
        return asset.isCompute ? schedule(getComputeShaderAsset(asset.shader)) : schedule(getVFShaderAsset(asset.shader));
    }

    Result<void> AssetManager::cancelBatchEntry(AssetType type, AssetHandle handle, bool wait)
    {
        switch (type)
        {
#define SYNMER_CANCEL_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) \
    case typeId:                                                                               \
        return CancelAsyncLoad##loader(handle, wait);
            SYNMER_INDEPENDENT_ASSET_TYPES(SYNMER_CANCEL_ASSET)
#undef SYNMER_CANCEL_ASSET
        case ASSET_MATERIAL:
        case ASSET_PIPELINE:
        {
            auto cancel = [wait](auto found) -> Result<void>
            {
                if (!found)
                    return std::unexpected(found.error());
                if (!*found)
                    return std::unexpected("asset not found");
                cancelAsyncLoad(**found, wait);
                return {};
            };
            return type == ASSET_MATERIAL ? cancel(getMaterialAsset(handle)) : cancel(getPipelineAsset(handle));
        }
        default:
            return std::unexpected("unsupported resource type in load batch");
        }
    }

    Result<void> AssetManager::AsyncBatchLoad(LoadBatch &batch)
    {
        auto pending = expandLoadBatch(batch);
        if (!pending)
            return std::unexpected(pending.error());
        std::vector<std::pair<AssetType, AssetHandle>> acquired;
        for (const auto &[type, handles] : batch)
        {
            if (type == ASSET_MATERIAL || type == ASSET_PIPELINE)
                continue;
            for (auto handle : handles)
            {
                Result<void> requested;
                switch (type)
                {
#define SYNMER_LOAD_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) \
    case typeId:                                                                             \
        requested = AsyncLoad##loader(handle);                                               \
        break;
                    SYNMER_INDEPENDENT_ASSET_TYPES(SYNMER_LOAD_ASSET)
#undef SYNMER_LOAD_ASSET
                }
                if (!requested)
                {
                    for (const auto &[acquiredType, acquiredHandle] : acquired)
                        (void)cancelBatchEntry(acquiredType, acquiredHandle, false);
                    return requested;
                }
                acquired.emplace_back(type, handle);
            }
        }
        for (auto *pipeline : pending->pipelines)
        {
            if (auto requested = asyncLoadPipeline(*pipeline); !requested)
            {
                for (const auto &[type, handle] : acquired)
                    (void)cancelBatchEntry(type, handle, false);
                return requested;
            }
            acquired.emplace_back(ASSET_PIPELINE, pipeline->id);
        }
        for (auto *material : pending->materials)
            if (beginLoad(*material))
                material->loadTask->Complete();
        return {};
    }

    BatchResult AssetManager::WaitAsyncBatchLoad(const LoadBatch &batch)
    {
        BatchResult result;
#define SYNMER_WAIT_ASSET(numericId, typeId, tp, label, cache, suffix, table, loader, field) \
    if (auto entries = batch.find(typeId); entries != batch.end())                           \
        for (auto handle : entries->second)                                                  \
            result.field.emplace(handle, WaitAsyncLoad##loader(handle));
        SYNMER_BATCH_ASSET_TYPES(SYNMER_WAIT_ASSET)
#undef SYNMER_WAIT_ASSET
        return result;
    }

    Result<void> AssetManager::CancelAsyncBatchLoad(const LoadBatch &batch, bool wait)
    {
        Result<void> result;
        for (const auto &[type, handles] : batch)
            for (auto handle : handles)
                if (auto cancelled = cancelBatchEntry(type, handle, wait); !cancelled && result)
                    result = std::unexpected(cancelled.error());
        return result;
    }
}
