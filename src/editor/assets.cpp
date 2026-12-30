#include <editor/editor.hpp>
#include <editor/physics_shape_editor.hpp>
#include <imgui_impl_vulkan.h>
#include <common.hpp>
#include <algorithm>
#include <cstring>

namespace synmer::editor
{
    std::shared_ptr<synmer::physics::PhyscisShape> Editor::drawPhysicsShapeAssetPicker(
        const std::shared_ptr<synmer::physics::PhyscisShape> &current)
    {
        using namespace synmer::common;
        std::shared_ptr<synmer::physics::PhyscisShape> selected;
        const auto handle = current ? current->handle : 0;
        auto found = AssetManager::GetPhysicsShapeAssetReadOnly(handle);
        std::string name = std::to_string(handle) + "  " + (found && *found ? (*found)->name : "<missing>");
        if (ImGui::BeginCombo("Shape", name.c_str()))
        {
            auto listed = AssetManager::IteratePhysicsShapeAsset([&](const PhysicsShapeAsset &asset)
                                                                 {
                const std::string label = std::to_string(asset.id) + "  " + asset.name;
                if (ImGui::Selectable(label.c_str(), asset.id == handle))
                {
                    auto loaded = AssetManager::LoadPhysicsShape(asset.id);
                    if (loaded) selected = std::move(*loaded);
                    else SYNMER_LOG_ERROR("Cannot load physics shape: {}", loaded.error())
                } });
            if (!listed)
                SYNMER_LOG_ERROR("Cannot list physics shapes: {}", listed.error())
            ImGui::EndCombo();
        }
        static JPH::ShapeRefC draft;
        if (ImGui::Button("Create shape asset"))
        {
            draft = CreateEditorShape(synmer::physics::PHYSICS_SHAPE_BOX);
            ImGui::OpenPopup("Create shape asset");
        }
        if (ImGui::BeginPopup("Create shape asset"))
        {
            if (auto replacement = DrawPhysicsShapeEditor("Draft shape", draft.GetPtr()))
                draft = replacement;
            if (ImGui::Button("Save shape asset"))
            {
                PhysicsShapeAsset asset;
                asset.name = "Shape";
                synmer::physics::PhyscisShape(draft).FillData(asset.shape);
                auto valid = synmer::physics::PhyscisShapeData::ValidateJSON(asset.shape.ToJSON());
                if (!valid)
                    SYNMER_LOG_ERROR("Invalid physics shape: {}", valid.error())
                else
                {
                    auto *db = AssetManager::GetAssetDB();
                    const auto id = db->CreatePhysicsShapeAsset(std::move(asset));
                    if (auto saved = db->SyncAll(); !saved)
                    {
                        db->RemovePhysicsShapeAsset(id);
                        SYNMER_LOG_ERROR("Cannot save physics shape: {}", saved.error())
                    }
                    else
                    {
                        assetDirectoryTree = {};
                        auto loaded = AssetManager::LoadPhysicsShape(id);
                        if (loaded)
                            selected = std::move(*loaded);
                        else
                            SYNMER_LOG_ERROR("Cannot load physics shape: {}", loaded.error())
                        ImGui::CloseCurrentPopup();
                    }
                }
            }
            ImGui::EndPopup();
        }
        return selected;
    }

    const std::filesystem::path EditorAssetLUTPath = "editor_assets/assets.json";
    static const char *AssetBrowserModeName(AssetBrowserMode mode)
    {
        switch (mode)
        {
        case AssetBrowserMode::ByDirectory:
            return "Directory";
        default:
            return "Type";
        }
    }

    static const char *AssetTypeName(synmer::common::AssetType type)
    {
        return synmer::common::AssetTypeToName[static_cast<int>(type)].c_str();
    }

    static void showPipelineSettings(const synmer::common::PipelineAsset &asset)
    {
        ImGui::Text("Shader: %llu", static_cast<unsigned long long>(asset.shader));
        if (asset.isCompute)
        {
            ImGui::TextUnformatted("Compute pipeline");
            return;
        }
        ImGui::Text("Pass: %s", synmer::render::GetPipelinePassName(asset.pass));
        const auto config = asset.GetConfig();
        if (asset.pass == synmer::render::GBUFFER_PASS || asset.pass == synmer::render::SHADOW_PASS)
            ImGui::Text("Skinned: %s", config.skinned ? "Yes" : "No");
        ImGui::Text("Cull Mode: %s", config.cullMode == VK_CULL_MODE_NONE ? "None" : config.cullMode == VK_CULL_MODE_FRONT_BIT ? "Front"
                                                                                                                               : "Back");
        if (config.depthFormat != VK_FORMAT_UNDEFINED)
        {
            ImGui::Text("Depth Test: %s", config.depthTest ? "Yes" : "No");
            ImGui::Text("Depth Write: %s", config.depthWrite ? "Yes" : "No");
        }
        constexpr const char *blendNames[] = {"Disabled", "Alpha", "Premultiplied alpha", "Additive", "Alpha (RGB)", "Additive (RGB)"};
        ImGui::Text("Blend Mode: %s", blendNames[static_cast<size_t>(config.blendMode)]);
    }

    static std::string TextureDisplayName(synmer::common::AssetHandle handle)
    {
        const synmer::common::TextureAsset *texture = ShowAssetReadResult(synmer::common::AssetManager::GetTextureAssetReadOnly(handle));
        if (texture == nullptr)
            return std::to_string(handle) + "  <missing>";
        return std::to_string(handle) + "  " + texture->name;
    }

    static bool GetAssetInfo(synmer::common::AssetType type, synmer::common::AssetHandle handle, AssetTreeEntry &entry)
    {
        switch (type)
        {
#define SYNMER_GET_ASSET_INFO(numericId, typeId, tp, label, cache, suffix, table, loader, field)        \
    case synmer::common::typeId:                                                                        \
        if (auto *asset = ShowAssetReadResult(synmer::common::AssetManager::Get##tp##ReadOnly(handle))) \
        {                                                                                               \
            entry = {type, handle, asset->name, synmer::common::PathToUTF8(asset->path)};               \
            return true;                                                                                \
        }                                                                                               \
        break;
            SYNMER_ASSET_TYPES(SYNMER_GET_ASSET_INFO)
#undef SYNMER_GET_ASSET_INFO
        default:
            break;
        }
        return false;
    }

    std::shared_ptr<synmer::render::Texture2D> Editor::loadTexturePreview(synmer::common::AssetHandle textureAsset)
    {
        auto error = texturePreviewErrors.find(textureAsset);
        if (error == texturePreviewErrors.end())
        {
            auto loaded = synmer::common::AssetManager::LoadTexture2D(textureAsset);
            if (loaded)
                return std::move(*loaded);
            error = texturePreviewErrors.emplace(textureAsset, loaded.error()).first;
        }
        ImGui::TextWrapped("Preview unavailable: %s", error->second.c_str());
        const std::string retryID = "Retry##texture" + std::to_string(textureAsset);
        if (ImGui::Button(retryID.c_str()))
            texturePreviewErrors.erase(error);
        return nullptr;
    }

    VkDescriptorSet Editor::getTexturePreviewDescriptorSet(const synmer::render::Texture2D &texture)
    {
        const auto descriptorIt = texturePreviewDescriptorSets.find(texture.handle);
        if (descriptorIt != texturePreviewDescriptorSets.end())
            return descriptorIt->second;

        VkDescriptorSet descriptorSet = ImGui_ImplVulkan_AddTexture(
            texture.textureImageView,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (descriptorSet != VK_NULL_HANDLE)
            texturePreviewDescriptorSets[texture.handle] = descriptorSet;
        return descriptorSet;
    }

    void Editor::drawTexturePreview(synmer::common::AssetHandle textureAsset, float maxSize)
    {
        auto texture = loadTexturePreview(textureAsset);
        if (!texture)
            return;
        VkDescriptorSet descriptorSet = getTexturePreviewDescriptorSet(*texture);
        if (descriptorSet == VK_NULL_HANDLE)
        {
            ImGui::TextDisabled("Preview unavailable");
            return;
        }

        const float width = static_cast<float>(texture->width);
        const float height = static_cast<float>(texture->height);
        const float scale = width <= 0.0f || height <= 0.0f ? 1.0f : std::min(maxSize / width, maxSize / height);
        ImGui::Image(
            ImTextureRef((ImTextureID)descriptorSet),
            ImVec2(width * scale, height * scale));
    }

    void Editor::showAssets()
    {
        ImGui::Begin("Assets");
        synmer::common::AssetManager *assetManager = synmer::common::AssetManager::GetInstance();
        const bool byType = assetBrowserMode == AssetBrowserMode::ByType;
        if (ImGui::Button(byType ? "Directory View" : "Type View"))
            assetBrowserMode = byType ? AssetBrowserMode::ByDirectory : AssetBrowserMode::ByType;
        ImGui::SameLine();
        ImGui::TextDisabled("Mode: %s", AssetBrowserModeName(assetBrowserMode));
        ImGui::Separator();

        if (assetBrowserMode == AssetBrowserMode::ByDirectory)
            showAssetsByDirectory(assetManager);
        else
            showAssetsByType(assetManager);

        ImGui::End();
    }

    void Editor::showAssetsByType(synmer::common::AssetManager *assetManager)
    {
        const auto showAssetGroup = [this](const char *label, synmer::common::AssetType type, auto &&iterate)
        {
            if (!ImGui::TreeNode(label))
                return;

            auto result = iterate([&](auto &asset)
                                  {
                AssetTreeEntry entry{type, asset.id, asset.name, synmer::common::PathToUTF8(asset.path)};
                drawAssetEntry(entry); });

            ShowAssetIterationResult(result);
            ImGui::TreePop();
        };

        showAssetGroup("Textures", synmer::common::ASSET_TEXTURE, [](auto &&op)
                       { return synmer::common::AssetManager::IterateTextureAsset(op); });
        showAssetGroup("Materials", synmer::common::ASSET_MATERIAL, [](auto &&op)
                       { return synmer::common::AssetManager::IterateMaterialAsset(op); });
        showAssetGroup("Pipelines", synmer::common::ASSET_PIPELINE, [](auto &&op)
                       { return synmer::common::AssetManager::IteratePipelineAsset(op); });
        showAssetGroup("VF Shaders", synmer::common::ASSET_VF_SHADER, [](auto &&op)
                       { return synmer::common::AssetManager::IterateVFShaderAsset(op); });
        showAssetGroup("Compute Shaders", synmer::common::ASSET_COMPUTE_SHADER, [](auto &&op)
                       { return synmer::common::AssetManager::IterateComputeShaderAsset(op); });
        showAssetGroup("Meshes", synmer::common::ASSET_MESH, [](auto &&op)
                       { return synmer::common::AssetManager::IterateMeshAsset(op); });
        showAssetGroup("Skeletons", synmer::common::ASSET_SKELETON, [](auto &&op)
                       { return synmer::common::AssetManager::IterateSkeletonAsset(op); });
        showAssetGroup("Scenes", synmer::common::ASSET_SCENE, [](auto &&op)
                       { return synmer::common::AssetManager::IterateSceneAsset(op); });
        showAssetGroup("Fonts", synmer::common::ASSET_FONT, [](auto &&op)
                       { return synmer::common::AssetManager::IterateFontAsset(op); });
        showAssetGroup("Animations", synmer::common::ASSET_ANIMATION, [](auto &&op)
                       { return synmer::common::AssetManager::IterateAnimationAsset(op); });
        showAssetGroup("Audio Clips", synmer::common::ASSET_AUDIO_CLIP, [](auto &&op)
                       { return synmer::common::AssetManager::IterateAudioClipAsset(op); });
        showAssetGroup("Nav Agent Configs", synmer::common::ASSET_NAV_AGENT, [](auto &&op)
                       { return synmer::common::AssetManager::IterateNavAgentConfigAsset(op); });
        showAssetGroup("Physics Shapes", synmer::common::ASSET_PHYSICS_SHAPE, [](auto &&op)
                       { return synmer::common::AssetManager::IteratePhysicsShapeAsset(op); });
        showAssetGroup("Nav Meshes", synmer::common::ASSET_NAV_MESH_TILES, [](auto &&op)
                       { return synmer::common::AssetManager::IterateNavMeshTilesAsset(op); });
    }

    void Editor::showAssetsByDirectory(synmer::common::AssetManager *assetManager)
    {
        if (assetDirectoryTree.name.empty())
            if (auto result = rebuildAssetDirectoryTree(assetManager); !result)
            {
                ShowAssetIterationResult(result);
                return;
            }

        if (assetDirectoryTree.children.empty() && assetDirectoryTree.assets.empty())
        {
            ImGui::TextDisabled("No assets");
            return;
        }
        drawAssetDirectoryNode(assetDirectoryTree);
    }

    void Editor::drawAssetDirectoryNode(const AssetTreeNode &node)
    {
        for (const auto &entry : node.assets)
            drawAssetEntry(entry);

        for (const auto &[name, child] : node.children)
        {
            ImGui::PushID(name.c_str());
            if (ImGui::TreeNodeEx(
                    child.name.c_str(),
                    ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick))
            {
                drawAssetDirectoryNode(child);
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
    }

    void Editor::drawAssetEntry(const AssetTreeEntry &entry)
    {
        ImGui::PushID(static_cast<int>(entry.type));
        ImGui::PushID(static_cast<int>(entry.id));
        const std::string label = "[" + std::string(AssetTypeName(entry.type)) + "] " +
                                  std::to_string(entry.id) + "  " + entry.name;
        const bool selected = selectedAssetType == entry.type && selectedAsset == entry.id;
        if (ImGui::Selectable(label.c_str(), selected))
            selectAsset(entry.type, entry.id);

        if (!entry.path.empty() && ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", entry.path.c_str());
        ImGui::PopID();
        ImGui::PopID();
    }

    void Editor::selectAsset(synmer::common::AssetType assetType, synmer::common::AssetHandle asset)
    {
        AssetTreeEntry entry;
        if (!GetAssetInfo(assetType, asset, entry))
            return;

        selectedEntity = entt::null;
        selectedAssetType = assetType;
        selectedAsset = asset;
    }

    void Editor::clearSelectedAsset()
    {
        selectedAssetType = synmer::common::ASSET_CNT_FLAG;
        selectedAsset = 0;
    }

    void Editor::disposeTexturePreviewDescriptorSets()
    {
        for (auto &[asset, descriptorSet] : texturePreviewDescriptorSets)
        {
            if (descriptorSet != VK_NULL_HANDLE)
                ImGui_ImplVulkan_RemoveTexture(descriptorSet);
        }
        texturePreviewDescriptorSets.clear();
        texturePreviewErrors.clear();
        if (selectedAssetType == synmer::common::ASSET_TEXTURE)
        {
            selectedAssetType = synmer::common::ASSET_CNT_FLAG;
            selectedAsset = 0;
        }
    }

    void Editor::showSelectedTextureInspector()
    {
        const synmer::common::TextureAsset *asset = ShowAssetReadResult(synmer::common::AssetManager::GetTextureAssetReadOnly(selectedAsset));
        if (asset == nullptr)
        {
            clearSelectedAsset();
            ImGui::TextUnformatted("No object selected");
            return;
        }

        auto texture = loadTexturePreview(selectedAsset);
        if (!texture)
            return;
        VkDescriptorSet descriptorSet = getTexturePreviewDescriptorSet(*texture);
        if (descriptorSet == VK_NULL_HANDLE)
        {
            ImGui::TextUnformatted("Texture preview unavailable");
            return;
        }

        ImGui::Text("Texture: %s", asset->name.c_str());
        ImGui::Text("ID: %llu", static_cast<unsigned long long>(asset->id));
        ImGui::Text("Path: %s", synmer::common::PathToUTF8(asset->path).c_str());
        ImGui::Text("Size: %u x %u", texture->width, texture->height);
        ImGui::Separator();

        const float availableWidth = ImGui::GetContentRegionAvail().x;
        const float imageWidth = std::min(availableWidth, 512.0f);
        const float aspect = texture->width == 0 ? 1.0f : static_cast<float>(texture->height) / static_cast<float>(texture->width);
        ImGui::Image(
            ImTextureRef((ImTextureID)descriptorSet),
            ImVec2(imageWidth, imageWidth * aspect));
    }

    void Editor::showSelectedMaterialInspector()
    {
        synmer::common::MaterialAsset *asset = ShowAssetReadResult(synmer::common::AssetManager::GetMaterialAsset(selectedAsset));
        if (asset == nullptr)
        {
            clearSelectedAsset();
            ImGui::TextUnformatted("No object selected");
            return;
        }

        ImGui::Text("Material: %s", asset->name.c_str());
        ImGui::Text("ID: %llu", static_cast<unsigned long long>(asset->id));
        ImGui::Text("Path: %s", synmer::common::PathToUTF8(asset->path).c_str());
        ImGui::Text("Pipeline: %llu", static_cast<unsigned long long>(asset->pipeline));
        if (auto *pipeline = ShowAssetReadResult(synmer::common::AssetManager::GetPipelineAssetReadOnly(asset->pipeline)))
        {
            ImGui::SameLine();
            if (ImGui::SmallButton(pipeline->name.c_str()))
                selectAsset(synmer::common::ASSET_PIPELINE, pipeline->id);
        }

        if (ImGui::TreeNodeEx("Textures", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (asset->textures.empty())
                ImGui::TextDisabled("No textures");
            for (size_t i = 0; i < asset->textures.size(); ++i)
            {
                const synmer::common::AssetHandle textureHandle = asset->textures[i];
                ImGui::PushID(static_cast<int>(i));
                ImGui::Text("%zu: %s", i, TextureDisplayName(textureHandle).c_str());
                drawTexturePreview(textureHandle, 128.0f);
                ImGui::PopID();
            }
            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Texture Bindings", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (asset->textureBindingInfos == nullptr || asset->textureBindingInfos->empty())
                ImGui::TextDisabled("No texture bindings");
            else
            {
                for (size_t i = 0; i < asset->textureBindingInfos->size(); ++i)
                {
                    const synmer::render::TextureBindingInfo &info = (*asset->textureBindingInfos)[i];
                    ImGui::Text(
                        "%zu: binding=%u offset=%u count=%u",
                        i,
                        info.binding,
                        info.offset,
                        info.cnt);
                }
            }
            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Push Constants", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (asset->pushConstantInfos == nullptr || asset->pushConstantInfos->empty())
                ImGui::TextDisabled("No push constants");
            else
            {
                for (size_t i = 0; i < asset->pushConstantInfos->size(); ++i)
                {
                    const synmer::render::PushConstantInfo &info = (*asset->pushConstantInfos)[i];
                    ImGui::PushID(static_cast<int>(i));
                    const std::string label = "Constant " + std::to_string(i);
                    if (ImGui::TreeNode(label.c_str()))
                    {
                        ImGui::Text("Offset: %u", info.offset);
                        ImGui::Text("Size: %u bytes", info.size);
                        ImGui::Text("Type: %s", info.isFloat ? "float" : "int");

                        const uint32_t valueCount = info.size / sizeof(uint32_t);
                        if (info.pValues == nullptr)
                        {
                            ImGui::TextDisabled("No values");
                            ImGui::TreePop();
                            ImGui::PopID();
                            continue;
                        }

                        for (uint32_t valueIndex = 0; valueIndex < valueCount; ++valueIndex)
                        {
                            const std::string valueLabel = "[" + std::to_string(valueIndex) + "]";
                            uint32_t *rawValue = static_cast<uint32_t *>(const_cast<void *>(info.pValues)) + valueIndex;
                            if (info.isFloat)
                            {
                                float value;
                                std::memcpy(&value, rawValue, sizeof(value));
                                if (ImGui::InputFloat(valueLabel.c_str(), &value, 0.0f, 0.0f, "%.6f"))
                                    std::memcpy(rawValue, &value, sizeof(value));
                            }
                            else
                            {
                                int32_t value;
                                std::memcpy(&value, rawValue, sizeof(value));
                                if (ImGui::InputInt(valueLabel.c_str(), &value))
                                    std::memcpy(rawValue, &value, sizeof(value));
                            }
                        }

                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
            }
            ImGui::TreePop();
        }
    }

    void Editor::showSelectedAssetInspector()
    {
        AssetTreeEntry entry;
        if (!GetAssetInfo(selectedAssetType, selectedAsset, entry))
        {
            clearSelectedAsset();
            ImGui::TextUnformatted("No object selected");
            return;
        }

        ImGui::Text("Asset: %s", entry.name.c_str());
        ImGui::Text("Type: %s", AssetTypeName(entry.type));
        ImGui::Text("ID: %llu", static_cast<unsigned long long>(entry.id));
        ImGui::Text("Path: %s", entry.path.c_str());

        switch (entry.type)
        {
        case synmer::common::ASSET_PIPELINE:
            if (auto *asset = ShowAssetReadResult(synmer::common::AssetManager::GetPipelineAssetReadOnly(entry.id)))
                showPipelineSettings(*asset);
            break;
        case synmer::common::ASSET_VF_SHADER:
            if (auto *asset = ShowAssetReadResult(synmer::common::AssetManager::GetVFShaderAssetReadOnly(entry.id)))
                ImGui::Text("Fragment Path: %s", synmer::common::PathToUTF8(asset->fragPath).c_str());
            break;
        case synmer::common::ASSET_FONT:
            if (auto *asset = ShowAssetReadResult(synmer::common::AssetManager::GetFontAssetReadOnly(entry.id)))
            {
                ImGui::Text("Pixel Size: %u", asset->pixelSize);
                ImGui::Text("First Codepoint: %u", asset->firstCodepoint);
                ImGui::Text("Character Count: %u", asset->characterCount);
            }
            break;
        case synmer::common::ASSET_NAV_AGENT:
        {
            auto *asset = ShowAssetReadResult(synmer::common::AssetManager::GetNavAgentConfigAsset(entry.id));
            if (asset == nullptr)
                break;
            synmer::navmesh::NavAgentConfig config = asset->config;
            bool changed = false;
            bool editFinished = false;
            changed |= ImGui::DragFloat("Radius", &config.radius, 0.05f, 0.01f, 10.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            editFinished |= ImGui::IsItemDeactivatedAfterEdit();
            changed |= ImGui::DragFloat("Height", &config.height, 0.05f, 0.1f, 20.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            editFinished |= ImGui::IsItemDeactivatedAfterEdit();
            changed |= ImGui::DragFloat("Max Slope Angle", &config.maxSlopeAngle, 0.5f, 0.0f, 89.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
            editFinished |= ImGui::IsItemDeactivatedAfterEdit();
            changed |= ImGui::DragFloat("Max Climb", &config.maxClimb, 0.05f, 0.0f, 10.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            editFinished |= ImGui::IsItemDeactivatedAfterEdit();
            if (changed)
            {
                if (auto valid = config.Validate(); valid)
                    asset->SetConfig(config);
                else
                    SYNMER_LOG_ERROR("Invalid nav agent config: {}", valid.error());
            }
            if (editFinished)
            {
                synmer::common::AssetDBBase *database = synmer::common::AssetManager::GetAssetDB();
                database->MarkDirtyNavAgentConfigAsset(entry.id);
                if (auto saved = database->SyncAll(); !saved)
                    SYNMER_LOG_ERROR("Cannot save nav agent config: {}", saved.error());
            }
            break;
        }
        case synmer::common::ASSET_NAV_MESH_TILES:
        {
            const auto *asset = ShowAssetReadResult(synmer::common::AssetManager::GetNavMeshTilesAssetReadOnly(entry.id));
            if (asset == nullptr)
                break;
            const synmer::navmesh::NavMeshBuildSettings &settings = asset->settings;
            ImGui::Text("NavMesh ID: %u", asset->navMeshId);
            ImGui::Text("Agent Config: %llu", static_cast<unsigned long long>(asset->agentConfig));
            ImGui::Text("Bounds Min: %.2f %.2f %.2f", settings.boundsMin.x, settings.boundsMin.y, settings.boundsMin.z);
            ImGui::Text("Bounds Max: %.2f %.2f %.2f", settings.boundsMax.x, settings.boundsMax.y, settings.boundsMax.z);
            ImGui::Text("Cell Size: %.3f  Cell Height: %.3f  Tile Size: %d",
                        settings.cellSize, settings.cellHeight, settings.tileSize);
            if (asset->val)
                ImGui::Text("Tiles: %zu", asset->val->tiles.size());
            else
            {
                auto error = navMeshErrors.find(entry.id);
                if (error == navMeshErrors.end())
                {
                    if (auto navMesh = synmer::common::AssetManager::LoadNavMeshTiles(entry.id); navMesh)
                        ImGui::Text("Tiles: %zu", (*navMesh)->tiles.size());
                    else
                        error = navMeshErrors.emplace(entry.id, navMesh.error()).first;
                }
                if (error != navMeshErrors.end())
                {
                    ImGui::TextWrapped("Navmesh load failed: %s", error->second.c_str());
                    const std::string retryID = "Retry##navmesh" + std::to_string(entry.id);
                    if (ImGui::Button(retryID.c_str()))
                        navMeshErrors.erase(error);
                }
            }
            break;
        }
        default:
            break;
        }
    }
}
