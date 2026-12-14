#include <asset/asset_db_json.hpp>

namespace synmer::common
{
    Result<void> AssetDBJSON::ClearAll()
    {
#define SYNMER_CLEAR_CACHE(numericId, typeId, tp, label, cache, suffix, table, loader, field) clearAssetCache(cache);
        SYNMER_ASSET_TYPES(SYNMER_CLEAR_CACHE)
#undef SYNMER_CLEAR_CACHE
        for (auto &id : ids)
            id = stID;
        return {};
    }

#define LOAD_LUT_CASE(tpid, tp, assets)          \
    case tpid:                                   \
        assets[id] = tp(id, asset);              \
        ids[type] = std::max(ids[type], id + 1); \
        break;

    Result<void> AssetDBJSON::bulkLoad(const std::filesystem::path &pth)
    {
        auto loaded = LoadJSON(pth);
        if (!loaded)
            return std::unexpected(loaded.error());
        const auto &json = *loaded;
        if (auto valid = ValidateAssetListJSON(json); !valid)
            return std::unexpected(PathToUTF8(pth) + ": " + valid.error());
        for (const auto &asset : json)
        {
            AssetType type = asset["type"];
            AssetHandle id = asset["id"];
            switch (type)
            {
#define SYNMER_LOAD_JSON(numericId, typeId, tp, label, cache, suffix, table, loader, field) LOAD_LUT_CASE(typeId, tp, cache)
                SYNMER_ASSET_TYPES(SYNMER_LOAD_JSON)
#undef SYNMER_LOAD_JSON
            default:
                break;
            }
        }
        return {};
    }

#define ASSET_TO_JSON(cache)                \
    for (auto &kv : cache)                  \
        if (kv.first >= CUSTOM_ASSET_ID_ST) \
            ret.push_back(kv.second.ToJSON());

    Result<void> AssetDBJSON::saveAll(const std::filesystem::path &pth)
    {
        nlohmann::json ret = nlohmann::json::array();

#define SYNMER_SAVE_JSON(numericId, typeId, tp, label, cache, suffix, table, loader, field) ASSET_TO_JSON(cache)
        SYNMER_BATCH_ASSET_TYPES(SYNMER_SAVE_JSON)
#undef SYNMER_SAVE_JSON
        for (auto &kv : sceneCache)
            ret.push_back(kv.second.ToJSON());

        return SaveJSON(pth, ret);
    }
}
