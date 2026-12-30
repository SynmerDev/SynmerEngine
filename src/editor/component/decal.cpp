#include <editor/editor.hpp>
#include <editor/assets.hpp>

namespace synmer::editor
{
    void Editor::drawDecalComponent()
    {
        auto *decal = sceneManager->registry.try_get<synmer::component::Decal>(selectedEntity);
        if (!decal || !ImGui::TreeNodeEx("Decal", ImGuiTreeNodeFlags_DefaultOpen))
            return;
        const auto &material = decal->GetMaterial();
        const auto handle = material ? material->handle : 0;
        std::string label = "None";
        if (material)
        {
            auto *asset = ShowAssetReadResult(synmer::common::AssetManager::GetMaterialAssetReadOnly(handle));
            label = std::to_string(handle) + "  " + (asset ? asset->name : "Missing material");
        }
        if (ImGui::BeginCombo("Material", label.c_str()))
        {
            if (ImGui::Selectable("None", !material))
                (void)decal->SetMaterial(nullptr);
            ShowAssetIterationResult(synmer::common::AssetManager::IterateMaterialAsset([&](const synmer::common::MaterialAsset &candidate)
                                                                                    {
                auto *pipeline = ShowAssetReadResult(synmer::common::AssetManager::GetPipelineAssetReadOnly(candidate.pipeline));
                if (!pipeline || pipeline->pass != synmer::render::DECAL_PASS)
                    return;
                const bool selected = candidate.id == handle;
                const std::string name = std::to_string(candidate.id) + "  " + candidate.name;
                if (ImGui::Selectable(name.c_str(), selected))
                {
                    auto loaded = synmer::common::AssetManager::LoadMaterial(candidate.id);
                    if (!loaded)
                        SYNMER_LOG_ERROR("Cannot load decal material: {}", loaded.error())
                    else if (auto result = decal->SetMaterial(*loaded); !result)
                        SYNMER_LOG_ERROR("Cannot set decal material: {}", result.error())
                }
                if (selected)
                    ImGui::SetItemDefaultFocus(); }));
            ImGui::EndCombo();
        }
        ImGui::TextUnformatted("Transform scale controls width, height and depth.");
        ImGui::TreePop();
    }
}
