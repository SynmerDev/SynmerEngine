#include <editor/editor.hpp>
#include <algorithm>

namespace synmer::editor
{
    namespace
    {
        std::string NormalizeAssetPath(std::string path)
        {
            std::replace(path.begin(), path.end(), '\\', '/');
            while (!path.empty() && path.front() == '/')
                path.erase(path.begin());
            return path;
        }

        std::vector<std::string> GetAssetDirectoryParts(const std::string &assetPath)
        {
            const std::string normalizedPath = NormalizeAssetPath(assetPath);
            const size_t fileNamePos = normalizedPath.find_last_of('/');
            if (fileNamePos == std::string::npos)
                return {};

            std::vector<std::string> parts;
            const std::string directory = normalizedPath.substr(0, fileNamePos);
            size_t begin = 0;
            while (begin < directory.length())
            {
                const size_t end = directory.find('/', begin);
                const std::string part = directory.substr(
                    begin, end == std::string::npos ? std::string::npos : end - begin);
                if (!part.empty())
                    parts.push_back(part);
                if (end == std::string::npos)
                    break;
                begin = end + 1;
            }
            return parts;
        }

        template <typename Fn>
        synmer::common::Result<void> AddAssetsToDirectoryTree(AssetTreeNode &root, synmer::common::AssetType type, Fn &&iterate)
        {
            return iterate([&](auto &asset)
                           {
                AssetTreeNode *node = &root;
                const std::filesystem::path assetPath = asset.path.lexically_normal();
                std::vector<std::string> directoryParts =
                    GetAssetDirectoryParts(synmer::common::PathToUTF8(assetPath));

                for (const std::string &part : directoryParts)
                {
                    AssetTreeNode &child = node->children[part];
                    if (child.name.empty())
                        child.name = part;
                    node = &child;
                }

                node->assets.push_back({type, asset.id, asset.name, synmer::common::PathToUTF8(asset.path)}); });
        }
    }

    synmer::common::Result<void> Editor::rebuildAssetDirectoryTree(synmer::common::AssetManager *assetManager)
    {
        AssetTreeNode tree;
        tree.name = "Assets";

        AssetTreeNode &builtinRoot = tree.children["Built-in"];
        builtinRoot.name = "Built-in";
        synmer::common::AssetDBBase *builtinDB = synmer::common::AssetManager::GetBuiltinAssets();
        AssetTreeNode &projectRoot = tree.children["Project"];
        projectRoot.name = "Project";
        synmer::common::AssetDBBase *projectDB = synmer::common::AssetManager::GetAssetDB();

#define SYNMER_ADD_ASSET_DIRECTORY(numericId, typeId, tp, label, cache, suffix, table, loader, field) \
    if (auto result = AddAssetsToDirectoryTree(builtinRoot, synmer::common::typeId, [&](auto &&op)    \
                                               { return builtinDB->Iterate##tp(op); });               \
        !result)                                                                                      \
        return result;                                                                                \
    if (auto result = AddAssetsToDirectoryTree(projectRoot, synmer::common::typeId, [&](auto &&op)    \
                                               { return projectDB->Iterate##tp(op); });               \
        !result)                                                                                      \
        return result;
        SYNMER_ASSET_TYPES(SYNMER_ADD_ASSET_DIRECTORY)
#undef SYNMER_ADD_ASSET_DIRECTORY
        assetDirectoryTree = std::move(tree);
        return {};
    }

}
