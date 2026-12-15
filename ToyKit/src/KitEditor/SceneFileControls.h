#pragma once

#include "KitCore/SceneDesc.h"
#include "Environment/SceneEnvironment.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <string>
#include <utility>

namespace toy::kit {

// Layout と Environment の別名保存ダイアログを共有する。
class SceneFileControls
{
public:
    explicit SceneFileControls(std::string root) : assetRoot(std::move(root)) {}

    // 別名保存では元のシーン ID と編集中の配置を変更しない。
    void SaveAs(const char* filename, std::string& status, const auto& save)
    {
        if (ImGui::Button("Save As..."))
        {
            saveID.clear();
            saveFailed = false;
            ImGui::OpenPopup("Save As");
        }
        if (!ImGui::BeginPopupModal("Save As", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
        ImGui::SetNextItemWidth(260);
        if (ImGui::InputText("Scene ID", &saveID)) saveFailed = false;
        const auto directory = SceneDirectory(saveID, assetRoot);
        const auto file = directory + filename;
        if (directory.empty()) ImGui::TextDisabled("Start with A-Z or a-z. Use letters, digits and _.");
        else ImGui::Text("Assets/%s", file.c_str());
        ImGui::BeginDisabled(directory.empty());
        if (ImGui::Button("Create"))
        {
            saveFailed = !save(file);
            if (!saveFailed)
            {
                status = "Created " + file;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        if (saveFailed) ImGui::TextUnformatted("Cannot create file. Check ID, values and permissions.");
        ImGui::EndPopup();
    }

    void DrawEnvironment(const char* sceneID, SceneEnvironment& environment)
    {
        const auto dir = SceneDirectory(sceneID, assetRoot);
        const bool saved = !environment.Path().empty();
        const auto file = dir + "Environment.json";
        if (saved || !dir.empty())
        {
            if (ImGui::Button("Save"))
            {
                const bool ok = saved ? environment.Save() : environment.SaveAs(file);
                environmentStatus = ok ? "Saved" : "Save failed. Check file and values.";
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", saved ? environment.Path().c_str() : file.c_str());
            ImGui::SameLine();
        }
        SaveAs("Environment.json", environmentStatus, [&](const std::string& path) {
            return environment.SaveAs(path, !saved && (dir.empty() || file == path));
        });
        if (saved)
        {
            ImGui::SameLine();
            if (ImGui::Button("Reload"))
                environmentStatus = environment.Reload() ? "Reloaded" : "Reload failed.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Reset"))
        {
            environment.Reset();
            environmentStatus = saved ? "Restored last saved settings" : "Restored initial settings";
        }
        if (!environmentStatus.empty()) ImGui::TextWrapped("%s", environmentStatus.c_str());
        else if (!saved && !dir.empty()) ImGui::TextDisabled("Assets/%s", file.c_str());
    }

private:
    const std::string assetRoot;
    std::string saveID;
    bool saveFailed = false;
    std::string environmentStatus;
};

} // namespace toy::kit
