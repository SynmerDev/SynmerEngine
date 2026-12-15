#include <editor/editor.hpp>
#include <component/camera.hpp>
#include <glm/trigonometric.hpp>

namespace synmer::editor
{
    static void DrawReadOnlyFloat(const char *label, float value)
    {
        ImGui::BeginDisabled();
        ImGui::InputFloat(label, &value, 0.0f, 0.0f, "%.3f");
        ImGui::EndDisabled();
    }

    void Editor::drawCameraComponent()
    {
        auto *camera = sceneManager->registry.try_get<synmer::component::Camera>(selectedEntity);
        if (!camera || !ImGui::TreeNodeEx("Camera", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        synmer::component::CameraData data;
        camera->FillData(data);
        float fov = glm::degrees(data.fovRadians);

        bool changed = false;
        changed |= ImGui::InputFloat("FOV", &fov, 1.0f, 5.0f, "%.2f deg");
        changed |= ImGui::InputFloat("Near", &data.nearPlane, 0.01f, 0.1f, "%.4f");
        changed |= ImGui::InputFloat("Far", &data.farPlane, 1.0f, 10.0f, "%.3f");

        if (changed)
        {
            fov = glm::clamp(fov, 1.0f, 179.0f);
            data.nearPlane = glm::max(data.nearPlane, 0.0001f);
            data.farPlane = glm::max(data.farPlane, data.nearPlane + 0.0001f);

            camera->UpdateProjection(glm::radians(fov), data.nearPlane, data.farPlane);
        }

        DrawReadOnlyFloat("Aspect", camera->GetCameraInfo().aspect);
        DrawReadOnlyFloat("Width", data.width);
        DrawReadOnlyFloat("Height", data.height);

        ImGui::TreePop();
    }
}
