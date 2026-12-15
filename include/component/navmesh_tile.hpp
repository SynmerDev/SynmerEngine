#pragma once
#include <component.hpp>
#include <asset/asset_manager.hpp>
#include <asset/asset_ref.hpp>
#include <navigation/navmesh_manager.hpp>
#include <logger.hpp>

namespace synmer::component
{
    struct NavMeshTileData
    {
        synmer::common::AssetRef<synmer::navmesh::NavMeshTilesData> tiles;
        NavMeshTileData() = default;
        NavMeshTileData(const nlohmann::json &json) { tiles.SetHandle(json["tiles"]); }
        static synmer::common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            using namespace synmer::common::json_validation;
            return Object(json).Require({"tiles"}).Unsigneds({"tiles"}).Result();
        }
        synmer::common::Result<void> ValidateAssets() const
        {
            if (!tiles.Get())
                return synmer::common::AssetManager::ValidateNavMeshTiles(tiles.Handle());
            return {};
        }
        void ConstructAssetLoadBatch(synmer::common::LoadBatch &batch) const
        {
            if (!tiles.Get())
                batch[synmer::common::ASSET_NAV_MESH_TILES].insert(tiles.Handle());
        }
        synmer::common::Result<void> LoadAssets()
        {
            if (!tiles.Get())
            {
                auto loaded = synmer::common::AssetManager::LoadNavMeshTiles(tiles.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                tiles.Resolve(std::move(*loaded));
            }
            return {};
        }
        synmer::common::Result<void> ResolveAssets(const synmer::common::BatchResult &loaded)
        {
            if (!tiles.Get())
                tiles.Resolve(*loaded.navMeshes.at(tiles.Handle()));
            return {};
        }
        nlohmann::json ToJSON() const { return {{"type", synmer::common::component_info::NavMeshTile.jsonName}, {"tiles", tiles.Handle()}}; }
    };

    class NavMeshTile
    {
        explicit NavMeshTile(const NavMeshTileData &data) : tiles(data.tiles.Get()) {}

    public:
        static synmer::common::Result<NavMeshTile> Create(const NavMeshTileData &data)
        {
            return NavMeshTile(data);
        }

        void Start()
        {
            if (registered)
                return;
            auto result = synmer::navmesh::NavMeshManager::GetInstance()->Register(*tiles);
            SYNMER_FATAL_IF(!result, "Cannot start NavMeshTile {}: {}", tiles->handle, result.error())
            registered = true;
        }
        void Unload()
        {
            if (!registered)
                return;
            synmer::navmesh::NavMeshManager::GetInstance()->Unregister(tiles->navMeshId, tiles->handle);
            registered = false;
        }
        void FillData(NavMeshTileData &value) const { value.tiles.SetAsset(tiles); }

    private:
        std::shared_ptr<synmer::navmesh::NavMeshTilesData> tiles;
        bool registered = false;
    };
}
