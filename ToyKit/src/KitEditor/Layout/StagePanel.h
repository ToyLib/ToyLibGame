#pragma once

#include "LayoutDraft.h"
#include "KitStudio/StudioPaths.h"
#include <imgui.h>
#include <algorithm>
#include <array>
#include <filesystem>
#include <limits>

namespace toy::kit {

//=============================================================================
// StagePanel
//  地形の変更は下書きに記録し、保存後の再起動で反映する。
//  編集中の接地処理（Ground Snap）には現在のシーンの地形を使う。
//=============================================================================
class StagePanel
{
public:
    // この描画で下書きが変更されたかを返す。ファイルへの保存は呼び出し側が行う。
    bool Draw(LayoutDraft& draft, const StudioPaths& paths, const std::optional<PlayArea>& current)
    {
        bool dirty = false;
        ImGui::SeparatorText("Play Area");
        bool custom = draft.playArea.has_value();
        if (ImGui::Checkbox("Custom bounds", &custom))
        {
            if (custom)
                draft.playArea = current.value_or(PlayArea{Vector3(-10,0,-10), Vector3(10,0,10)});
            else
                draft.playArea.reset();
            dirty = true;
        }
        ImGui::SetItemTooltip("地形から計算した範囲を上書きします。Layout の Top View で確認できます。");
        if (draft.playArea)
        {
            auto corner = [&](const char* label, Vector3& p) {
                float xz[] = {p.x, p.z};
                if (ImGui::DragFloat2(label, xz, .1f))
                {
                    p = Vector3(xz[0], 0, xz[1]);
                    dirty = true;
                }
            };
            corner("Min X/Z", draft.playArea->min);
            corner("Max X/Z", draft.playArea->max);
            if (!draft.playArea->Valid())
                ImGui::TextColored({1,.5f,.3f,1}, "Min must be less than Max on both axes.");
        }
        ImGui::SeparatorText("Ground");
        ImGui::TextWrapped("Save JSON + restart to apply. Ground Snap uses the current terrain.");
        for (size_t i = 0; i < draft.grounds.size(); ++i)
        {
            ImGui::PushID(static_cast<int>(i));
            auto& entry = draft.grounds[i];
            const bool plane = entry.contains("planeSize");
            if (plane)
            {
                float size = entry.at("planeSize").get<float>();
                if (ImGui::DragFloat("Plane Size", &size, .5f, .001f, std::numeric_limits<float>::max(),
                                     "%.3f", ImGuiSliderFlags_AlwaysClamp))
                {
                    entry["planeSize"] = size;
                    dirty = true;
                }
                auto color = entry.value("color", std::array<float, 3>{1, 1, 1});
                if (ImGui::ColorEdit3("Color", color.data()))
                {
                    entry["color"] = color;
                    dirty = true;
                }
            }
            else
            {
                auto model = entry.at("model").get<std::string>();
                if (MeshPicker(paths, "Mesh", model))
                {
                    entry["model"] = model;
                    dirty = true;
                }
                std::error_code ec;
                if (!std::filesystem::is_regular_file(paths.Resolve(model), ec))
                {
                    ImGui::TextColored({1, .5f, .4f, 1}, "Missing mesh: %s", model.c_str());
                }
            }
            auto vector = [&](const char* label, const char* key, float speed, bool scale = false) {
                const float initial = scale ? 1.f : 0.f;
                std::array<float, 3> v{initial, initial, initial};
                if (entry.contains(key))
                {
                    entry.at(key).get_to(v);
                }
                if (ImGui::DragFloat3(label, v.data(), speed, scale ? .001f : 0.f,
                                      scale ? std::numeric_limits<float>::max() : 0.f, "%.3f",
                                      scale ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None))
                {
                    entry[key] = v;
                    dirty = true;
                }
            };
            vector("Position", "position", .1f);
            if (!plane)
            {
                vector("Rotation (deg)", "rotation", 1);
                ImGui::SetItemTooltip("X、Y、Z 軸まわりの回転角を度単位で指定します。");
                vector("Scale", "scale", .01f, true);
                ImGui::SetItemTooltip("各軸の倍率を指定します。1 が元のサイズです。");
            }
            bool collision = entry.value("collision", true);
            if (ImGui::Checkbox("Collision", &collision))
            {
                entry["collision"] = collision;
                dirty = true;
            }
            ImGui::SetItemTooltip("この地形の当たり判定を有効にします。");
            int area = entry.value("playArea", "Auto") == "Auto" ? 0 : 1;
            if (ImGui::Combo("Play Area", &area, "Auto\0None\0"))
            {
                entry["playArea"] = area == 0 ? "Auto" : "None";
                dirty = true;
            }
            ImGui::SetItemTooltip("Auto は地形全体の外周から最大 1 単位内側を移動範囲にします。None は計算から除外します。");
            const bool remove = ImGui::Button("Remove ground");
            ImGui::SetItemTooltip("この地形をステージから外します。モデルファイルは残ります。");
            ImGui::PopID();
            ImGui::Separator();
            if (remove)
            {
                draft.grounds.erase(draft.grounds.begin() + i);
                dirty = true;
                break;
            }
        }
        std::string model;
        if (MeshPicker(paths, draft.grounds.empty() ? "Mesh" : "+ Ground", model))
        {
            draft.grounds.push_back({{"model", model}, {"position", {0,0,0}}, {"rotation", {0,0,0}},
                                     {"scale", {1,1,1}}, {"collision", true}, {"playArea", "Auto"}});
            dirty = true;
        }
        if (ImGui::Button("+ Ground Plane"))
        {
            draft.grounds.push_back({{"planeSize", 2000.f}, {"position", {0,0,0}},
                                     {"collision", false}, {"playArea", "None"}});
            dirty = true;
        }
        ImGui::Separator();
        return dirty;
    }

private:
    std::vector<std::string> meshes;
    bool MeshPicker(const StudioPaths& paths, const char* label, std::string& model)
    {
        if (!ImGui::BeginCombo(label, model.empty() ? "Select mesh..." : model.c_str()))
        {
            return false;
        }
        if (ImGui::IsWindowAppearing())
        {
            meshes = paths.Meshes(paths.Enabled() ? StudioPaths::Terrain : nullptr);
            if (!paths.Enabled())
            {
                std::stable_partition(meshes.begin(), meshes.end(), [](const auto& path) {
                    return path.starts_with("Terrain/");
                });
            }
        }
        bool changed = false;
        if (meshes.empty())
        {
            ImGui::TextDisabled("No terrain meshes found");
        }
        for (const auto& file : meshes)
        {
            if (ImGui::Selectable(file.c_str(), model == file))
            {
                changed = model != file;
                model = file;
            }
            if (model == file)
            {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
        return changed;
    }
};

} // namespace toy::kit
