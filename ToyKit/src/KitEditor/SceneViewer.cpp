#include "KitEditor/EditorPanel.h"
#include "KitCore/StudioPaths.h"
#include "KitEditor/SceneViewer.h"
#include "LayoutDraft.h"
#include "LayoutOverview.h"
#include "HudEditor.h"
#include "StagePanel.h"
#include "SceneFileControls.h"
#include "KitEditor/LightingEditor.h"
#include "UI/UIStack.h"
#include "KitCore/IScene.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"
#include "Render/LightingManager.h"
#include "Asset/AssetManager.h"
#include "Audio/SoundMixer.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <map>
#include <cstdio>
#include <limits>

namespace toy::kit {

// 編集値とプレイ中の座標は分ける。重力などで JSON から移動済みの個体も
// キャンセル時には Viewer を開いた時点の位置に戻す。
struct SceneViewer::Session
{
    IScene* owner { nullptr };
    const std::string assetRoot;
    const StudioPaths paths;
    const SceneDesc& scene;
    LayoutDraft draft;
    std::unique_ptr<HudEditor> hud;
    std::unordered_map<const Vector3*, IScene::PreviewTransform> originals;
    Matrix4 view   { Matrix4::Identity };
    LayoutOverview overview;
    bool overhead { false };
    bool fit { true };
    float panelShift {};
    std::optional<Matrix4> savedProjection;
    bool savedAtmosphere { true };

    const std::optional<PlayArea>& PreviewArea() const
    {
        if (draft.playArea && draft.playArea->Valid()) return draft.playArea;
        if (!draft.playArea && scene.playArea) return owner->GetTerrainArea();
        return owner->GetPlayArea();
    }

    void RestoreOverview(IRenderer& renderer)
    {
        if (!savedProjection) return;
        renderer.SetProjectionMatrix(*savedProjection);
        if (auto lighting = renderer.GetLightingManager()) lighting->SetAtmosphereEnabled(savedAtmosphere);
        savedProjection.reset();
    }

    float angle    { 0 };
    float distance { 18 };
    bool failed    { false };
    bool dirty     { false };
    bool reveal    { false };
    std::unique_ptr<IScene> reload;

    SceneEnvironment& environment;
    SceneFileControls files;
    StagePanel stagePanel;
    std::string layoutStatus;
    std::vector<std::string> diagnostics;

    // ID のないシーンや読込失敗時も空の下書きから別名保存できる。
    static const SceneDesc& LayoutSource(IScene& owner)
    {
        static const SceneDesc empty{.sourceJson = "{}"};
        if (const auto* layout = owner.GetSceneDesc())
        {
            return *layout;
        }
        return empty;
    }

    Session(IScene& owner, Application& app)
        : owner(&owner), assetRoot(StudioPaths::Base(*app.GetAssetManager()).string()), paths(assetRoot),
          scene(LayoutSource(owner)), draft(scene),
          environment(owner.EnsureEditorEnvironment()), files(assetRoot) {}

    void Restore()
    {
        for (const auto& [key, transform] : originals)
        {
            if (auto* target = owner->FindPreviewTarget(*key))
            {
                target->set(transform);
            }
        }
        originals.clear();
    }

    Vector3 PlacementPosition(const LayoutDraft::Row& row) const
    {
        auto p = row.Position();
        if (row.data.value("onTop", false))
        {
            owner->SnapToTop(p, row.source);
        }
        return p;
    }

    void Preview(const LayoutDraft::Row& row)
    {
        if (!row.source)
        {
            return;
        }
        auto* target = owner->FindPreviewTarget(*row.source);
        if (!target)
        {
            return;
        }
        auto t = originals.try_emplace(row.source, target->get()).first->second;
        const bool onTop = row.data.value("onTop", false);
        if (onTop || row.initial.value("onTop", false) || row.Position() != *row.source)
        {
            t.position = row.Position();
        }
        const float delta = row.data.value("yaw", 0.f) - row.initial.value("yaw", 0.f);
        if (delta != 0)
        {
            t.rotation = Quaternion::Concatenate(t.rotation, Quaternion(Vector3::UnitY, Math::ToRadians(delta)));
        }
        if (row.data.contains("scale"))
        {
            t.scale = row.data.at("scale").get<float>();
        }
        target->set(t);
        if (onTop && owner->SnapToTop(t.position, row.source))
        {
            target->set(t);
        }
    }

    void AddMenu(const char* title, LayoutDraft::Kind kind, const auto& registry)
    {
        ImGui::BeginDisabled(registry.empty());
        if (ImGui::Button(title))
        {
            if (kind == LayoutDraft::Static || kind == LayoutDraft::Particle)
            {
                owner->RefreshStudioObjects();
            }
            ImGui::OpenPopup(title);
        }
        if (registry.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        {
            ImGui::SetTooltip("No %s registered for this scene.",
                kind == LayoutDraft::Particle ? "particles" : kind == LayoutDraft::Static ? "static objects" : kind == LayoutDraft::NPC ? "NPCs" :
                kind == LayoutDraft::Companion ? "companions" : kind == LayoutDraft::Player ? "players" : "enemy types");
        }
        if (ImGui::BeginPopup(title))
        {
            for (const auto& [type, factory] : registry)
            {
                if (kind == LayoutDraft::Player)
                {
                    if (const auto* issue = owner->PlayerIssue(type))
                    {
                        ImGui::MenuItem(type.c_str(), nullptr, false, false);
                        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                            ImGui::SetTooltip("%s", issue);
                        continue;
                    }
                }
                const bool add = ImGui::MenuItem(type.c_str());
                if (kind != LayoutDraft::Static && kind != LayoutDraft::Particle && ImGui::IsItemHovered())
                {
                    const auto& names = owner->CharacterNames();
                    if (auto it = names.find(type); it != names.end())
                    {
                        ImGui::SetTooltip("%s", it->second.c_str());
                    }
                }
                if (!add)
                {
                    continue;
                }
                draft.Add(kind, type);
                dirty = reveal = true;
            }
            ImGui::EndPopup();
        }
        ImGui::EndDisabled();
    }

    void Rows()
    {
        for (size_t i = 0; i < draft.groups.size(); ++i)
        {
            const auto& g = draft.groups[i];
            ImGui::PushID(static_cast<int>(i));
            const auto title = (g.kind == LayoutDraft::Enemy ? "Spawn / " : "") + g.name +
                               " (" + std::to_string(g.rows.size()) + ")###group";
            if (reveal && draft.group == i && g.kind != LayoutDraft::Player)
            {
                ImGui::SetNextItemOpen(true);
            }
            if (g.kind == LayoutDraft::Player || ImGui::CollapsingHeader(title.c_str(),
                    g.kind == LayoutDraft::Static ? 0 : ImGuiTreeNodeFlags_DefaultOpen))
            {
                for (size_t j = 0; j < g.rows.size(); ++j)
                {
                    const auto& r = g.rows[j];
                    const auto pos = PlacementPosition(r);
                    const auto type = r.data.value(g.kind == LayoutDraft::Marker ? "id" : "type", g.name);
                    const bool missing = (g.kind == LayoutDraft::Player && owner->LayoutPlayerDefault() &&
                                          owner->PlayerIssue(r.data.value("type", *owner->LayoutPlayerDefault()))) ||
                                         (g.kind == LayoutDraft::Particle && !owner->Particles().contains(type)) ||
                                         (g.kind == LayoutDraft::Static && !owner->StaticObjects().contains(type)) ||
                                         (g.kind == LayoutDraft::Companion && !owner->Companions().contains(type)) ||
                                         (g.kind == LayoutDraft::NPC && !owner->NPCs().contains(type)) ||
                                         (g.kind == LayoutDraft::Enemy && !owner->Enemies().contains(g.name));
                    char text[192];
                    std::snprintf(text, sizeof(text), "%c %02zu  %-16s %8.2f %8.2f %8.2f###row",
                        missing ? '!' : !r.source ? '+' : r.initial != r.data ? '*' : ' ', j + 1,
                        type.c_str(), pos.x, pos.y, pos.z);
                    ImGui::PushID(static_cast<int>(j));
                    const bool active = draft.selected && draft.group == i && draft.index == j;
                    if (missing)
                    {
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.65f, 0.3f, 1));
                    }
                    if (ImGui::Selectable(text, active))
                    {
                        draft.group = i;
                        draft.index = j;
                        draft.selected = true;
                    }
                    if (missing)
                    {
                        ImGui::PopStyleColor();
                        if (ImGui::IsItemHovered())
                        {
                            ImGui::SetTooltip("Missing definition in %s for %s. Placement will be kept.",
                                              g.name.c_str(), type.c_str());
                        }
                    }
                    if (active && reveal)
                    {
                        ImGui::SetScrollHereY(0.5f);
                    }
                    ImGui::PopID();
                }
            }
            ImGui::PopID();
        }
        reveal = false;
    }

    void Inspector(float scale)
    {
        auto& row = draft.Current();
        auto& data = row.data;
        const auto& group = draft.groups[draft.group];
        const auto before = data;
        ImGui::PushID(static_cast<int>(draft.group));
        ImGui::PushID(static_cast<int>(draft.index));
        ImGui::TextColored({0.40f, 0.86f, 0.80f, 1}, "%s #%zu", data.value("type", group.name).c_str(), draft.index + 1);
        ImGui::SameLine();
        if (ImGui::Button("Reset"))
        {
            data = row.initial;
        }
        ImGui::SetItemTooltip("選択した配置だけを編集開始時または追加時の値に戻します。");
        auto p = row.Position();
        ImGui::SameLine();
        auto ground = p;
        const bool hit = owner->SnapToTerrain(ground);
        bool onTop = group.kind != LayoutDraft::Marker && data.value("onTop", false);
        ImGui::BeginDisabled(!hit || onTop);
        if (ImGui::Button("Ground Snap"))
        {
            p.y = ground.y;
            if (group.kind == LayoutDraft::Enemy)
            {
                data["onTop"] = false;
            }
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
        {
            ImGui::SetTooltip("%s", onTop ? "Place on top をオフにすると手動で接地できます。" :
                hit ? "現在の X/Z で地面の高さを Y に一度だけ反映します。" : "この位置には接地できる地面がありません。");
        }
        if (group.kind == LayoutDraft::Player && owner->LayoutPlayerDefault())
        {
            const auto& fallback = *owner->LayoutPlayerDefault();
            const auto selected = data.value("type", std::string{});
            const auto label = selected.empty() ? "Default: " + fallback : selected;
            ImGui::SetNextItemWidth(240 * scale);
            if (ImGui::BeginCombo("Player character", label.c_str()))
            {
                if (!fallback.empty() && !owner->PlayerIssue(fallback) && ImGui::Selectable(("Default: " + fallback).c_str(), selected.empty()))
                    data.erase("type");
                for (const auto& [id, entry] : owner->Players())
                {
                    if (const auto* issue = owner->PlayerIssue(id))
                    {
                        ImGui::Selectable(id.c_str(), selected == id, ImGuiSelectableFlags_Disabled);
                        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                            ImGui::SetTooltip("%s", issue);
                        continue;
                    }
                    if (ImGui::Selectable(id.c_str(), selected == id)) data["type"] = id;
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", entry.name.c_str());
                }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            ImGui::TextDisabled("再起動後に反映");
        }
        if (group.kind == LayoutDraft::NPC)
        {
            const auto current = data.value("patrolGroup", std::string{});
            ImGui::SetNextItemWidth(170 * scale);
            if (ImGui::BeginCombo("Patrol group", current.empty() ? "(None)" : current.c_str()))
            {
                if (ImGui::Selectable("(None)", current.empty()))
                {
                    data.erase("patrolGroup");
                    data.erase("patrolSpeed");
                }
                std::map<std::string, int> counts;
                for (const auto& g : draft.groups)
                    if (g.kind == LayoutDraft::Marker)
                        for (const auto& point : g.rows)
                            if (point.data.contains("group")) ++counts[point.data.at("group").get<std::string>()];
                for (const auto& [name, count] : counts)
                    if (count >= 2 && ImGui::Selectable(name.c_str(), name == current)) data["patrolGroup"] = name;
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("自動生成 NPC 用。マーカーが 2 個以上あるグループを配置順に巡回します。");
            if (data.contains("patrolGroup"))
            {
                float speed = data.value("patrolSpeed", ScenePlacement{}.patrolSpeed);
                ImGui::SetNextItemWidth(100 * scale);
                if (ImGui::InputFloat("Patrol speed", &speed) && speed > 0 && std::isfinite(speed))
                    data["patrolSpeed"] = speed;
            }
        }
        if (group.kind == LayoutDraft::Marker)
        {
            auto& id = data.at("id").get_ref<std::string&>();
            ImGui::SetNextItemWidth(200 * scale);
            ImGui::InputText("Marker ID", &id);
            if (id.find_first_not_of(" \t\r\n\f\v") == std::string::npos ||
                std::ranges::any_of(group.rows, [&](const auto& r) { return &r != &row && r.data.at("id") == id; }))
            {
                ImGui::SameLine();
                ImGui::TextColored({1, .5f, .3f, 1}, "Enter a unique ID");
            }
            auto name = data.value("group", std::string{});
            ImGui::SetNextItemWidth(200 * scale);
            if (ImGui::InputText("Group", &name))
            {
                if (name.empty()) data.erase("group");
                else data["group"] = name;
            }
            float wait = data.value("wait", 0.f);
            ImGui::SetNextItemWidth(110 * scale);
            if (ImGui::InputFloat("Patrol wait (s)", &wait) && wait >= 0 && std::isfinite(wait))
            {
                if (wait == 0) data.erase("wait");
                else data["wait"] = wait;
            }
            const auto target = data.contains("route") ? data.at("route").at("to").get<std::string>() : std::string{};
            ImGui::SetNextItemWidth(200 * scale);
            if (ImGui::BeginCombo("Route to", target.empty() ? "(None)" : target.c_str()))
            {
                if (ImGui::Selectable("(None)", target.empty())) data.erase("route");
                for (const auto& candidate : group.rows)
                {
                    const auto& dest = candidate.data.at("id").get_ref<const std::string&>();
                    if (&candidate == &row || dest.empty()) continue;
                    ImGui::PushID(&candidate);
                    if (ImGui::Selectable(dest.c_str(), target == dest)) data["route"]["to"] = dest;
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            if (data.contains("route"))
            {
                auto& route = data["route"];
                float period = route.value("period", MarkerRoute{}.period);
                float phase = route.value("phase", 0.f);
                ImGui::SetNextItemWidth(110 * scale);
                if (ImGui::InputFloat("Period (s)", &period) && period > 0 && std::isfinite(period))
                    route["period"] = period;
                ImGui::SameLine();
                ImGui::SetNextItemWidth(90 * scale);
                if (ImGui::InputFloat("Phase (deg)", &phase) && std::isfinite(phase))
                    route["phase"] = phase;
            }
        }
        else if (ImGui::Checkbox("Place on top", &onTop))
        {
            if (onTop || group.kind == LayoutDraft::Enemy)
            {
                data["onTop"] = onTop;
            }
            else
            {
                data.erase("onTop");
            }
        }
        if (group.kind != LayoutDraft::Marker)
            ImGui::SetItemTooltip("X/Z にある最も高い地形か Ground の上に配置します。\n床が見つからない場合は手動の Y を使います。");
        const auto manualY = row.Position().y;
        ImGui::SameLine();
        if (onTop)
        {
            if (owner->SnapToTop(p, row.source))
            {
                ImGui::TextDisabled("Manual Y %.2f", manualY);
            }
            else
            {
                ImGui::TextDisabled("No floor - using manual Y");
            }
        }
        else
        {
            ImGui::TextDisabled("Manual Y");
        }
        auto axis = [&](const char* name, float& value) {
            ImGui::PushID(name);
            ImGui::TextUnformatted(name);
            ImGui::SameLine();
            if (ImGui::Button("-"))
            {
                value -= 0.1f;
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(72 * scale);
            ImGui::DragFloat("##axis", &value, 0.1f, 0, 0, "%.2f");
            ImGui::SameLine();
            if (ImGui::Button("+"))
            {
                value += 0.1f;
            }
            ImGui::PopID();
        };
        axis("X", p.x);
        ImGui::SameLine();
        ImGui::BeginDisabled(onTop);
        axis("Y", p.y);
        ImGui::EndDisabled();
        if (onTop)
        {
            p.y = manualY;
        }
        else if (p.y != manualY && group.kind == LayoutDraft::Enemy)
        {
            data["onTop"] = false;
        }
        ImGui::SameLine();
        axis("Z", p.z);
        if (p != row.Position())
        {
            row.Move(p);
        }

        auto number = [&](const char* key, const char* label, float fallback, float speed, float min) {
            float v = data.value(key, fallback);
            ImGui::SetNextItemWidth(116 * scale);
            if (ImGui::DragFloat(label, &v, speed, 0, 0, "%.3f") && std::isfinite(v))
            {
                data[key] = std::round(double(std::max(min, v)) * 1000) / 1000;
            }
        };
        if (group.kind == LayoutDraft::Enemy)
        {
            number("radius", "Radius", 3, 0.1f, 0);
            ImGui::SameLine();
            int count = data.value("maxAlive", 1);
            ImGui::SetNextItemWidth(105 * scale);
            if (ImGui::InputInt("Max alive", &count))
            {
                data["maxAlive"] = std::clamp(count, 1, 1000);
            }
            number("respawnDelaySec", "Respawn (sec)", group.spawner.at("respawnDelaySec").get<float>(), 0.1f, 0);
            ImGui::SameLine();
            if (ImGui::Button("Use group delay"))
            {
                data.erase("respawnDelaySec");
            }
            ImGui::SetItemTooltip("個別の復活時間を解除し、グループの設定を使います。");
        }
        else if (group.kind == LayoutDraft::Marker)
        {
            number("yaw", "Yaw", 0, 0.5f, std::numeric_limits<float>::lowest());
        }
        else
        {
            if (group.kind != LayoutDraft::Particle)
            {
                number("yaw", "Yaw", 0, 0.5f, std::numeric_limits<float>::lowest());
                ImGui::SameLine();
            }
            auto* target = row.source ? owner->FindPreviewTarget(*row.source) : nullptr;
            number("scale", "Scale", target ? target->get().scale : 1.f, 0.001f, 0.001f);
            if (!data.contains("scale") && !target)
            {
                ImGui::TextDisabled("Scale uses the factory default until edited.");
            }
        }
        if (before != data)
        {
            dirty = true;
            Preview(row);
        }
        ImGui::BeginDisabled(overhead);
        ImGui::SetNextItemWidth(150 * scale);
        ImGui::SliderFloat("Orbit", &angle, -180, 180, "%.0f");
        ImGui::SetItemTooltip("選択した配置を中心にプレビューカメラを回します。");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(150 * scale);
        ImGui::SliderFloat("Distance", &distance, 3, 100, "%.1f");
        ImGui::SetItemTooltip("プレビューカメラと選択した配置の距離を調整します。");
        ImGui::EndDisabled();
        if (group.kind != LayoutDraft::Player)
        {
            const bool copy = ImGui::Button("Duplicate");
            ImGui::SetItemTooltip("選択した配置の設定をコピーして追加します。");
            ImGui::SameLine();
            const bool remove = ImGui::Button("Delete");
            ImGui::SetItemTooltip("選択した配置を削除します。元のアセットは残ります。");
            if (remove)
            {
                if (row.source && originals.contains(row.source))
                {
                    if (auto* target = owner->FindPreviewTarget(*row.source))
                    {
                        target->set(originals.at(row.source));
                    }
                }
                draft.Delete();
                dirty = true;
            }
            else if (copy)
            {
                draft.Duplicate();
                dirty = reveal = true;
            }
        }
        ImGui::PopID();
        ImGui::PopID();
    }

    void Placements(Application& app, float scale)
    {
        if (ImGui::Checkbox("Top View", &overhead)) fit = true;
        ImGui::SetItemTooltip("真上から配置を確認します。クリックで選択、右ドラッグで移動、ホイールで拡大縮小。");
        if (overhead)
        {
            ImGui::SameLine();
            if (ImGui::Button("Fit All")) fit = true;
            ImGui::SameLine();
            ImGui::BeginDisabled(!draft.selected);
            if (ImGui::Button("Center Selected") && draft.selected)
            {
                overview.center = draft.Current().Position();
                fit = false;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::SetNextItemWidth(105 * scale);
            ImGui::SliderFloat("Zoom", &overview.zoom, .25f, 10.f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
            const auto width = ImGui::GetIO().DisplaySize.x;
            float shift = 0;
            if (!app.GetImGuiSystem()->HasEditorWindow() && width > 0)
            {
                const auto left = ImGui::GetWindowPos().x;
                const auto right = left + ImGui::GetWindowWidth();
                shift = std::clamp(left > width - right ? 1 - left / width : -right / width, -.75f, .75f);
            }
            if (panelShift != shift) fit = true;
            panelShift = shift;
        }
        AddMenu("+ Static", LayoutDraft::Static, owner->StaticObjects());
        ImGui::SameLine();
        AddMenu("+ NPC", LayoutDraft::NPC, owner->NPCs());
        ImGui::SameLine();
        AddMenu("+ Spawn", LayoutDraft::Enemy, owner->Enemies());
        ImGui::SameLine();
        if (ImGui::Button("+ Marker"))
        {
            draft.Add(LayoutDraft::Marker, {});
            dirty = reveal = true;
        }
        ImGui::SetItemTooltip("選択中の配置の座標に、未選択なら原点に地点を追加します。");
        AddMenu("+ Companion", LayoutDraft::Companion, owner->Companions());
        ImGui::SameLine();
        AddMenu("+ Particle", LayoutDraft::Particle, owner->Particles());
        if (paths.Enabled() || !owner->CharacterNames().empty())
        {
            ImGui::SameLine();
            if (ImGui::Button("Refresh Assets"))
            {
                owner->RefreshStudioObjects();
                owner->RefreshCharacters();
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("配置候補を読み直します。配置済みのアクターは変わりません。");
            }
        }
        const bool noPlayer = draft.groups.front().rows.empty();
        if (noPlayer && owner->LayoutPlayerDefault())
            AddMenu("+ Player", LayoutDraft::Player, owner->Players());
        if (owner->Particles().empty() && owner->StaticObjects().empty() && owner->NPCs().empty() &&
            owner->Companions().empty() && owner->Enemies().empty() &&
            std::ranges::none_of(draft.groups, [](const auto& group) { return !group.rows.empty(); }))
        {
            ImGui::Spacing();
            ImGui::TextWrapped("No placement types or player start configured for this scene.");
            ImGui::TextDisabled("Use Stage for terrain or Environment for lighting and BGM.");
            return;
        }
        if (noPlayer && !owner->LayoutPlayerDefault())
        {
            ImGui::TextDisabled("Player (not configured)");
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("This layout has no player start position.");
            }
        }
        ImGui::TextDisabled("     Source layout          X        Y        Z");
        const bool marker = draft.selected && draft.groups[draft.group].kind == LayoutDraft::Marker;
        const bool player = draft.selected && draft.groups[draft.group].kind == LayoutDraft::Player;
        const bool npc = draft.selected && draft.groups[draft.group].kind == LayoutDraft::NPC;
        const float inspectorHeight = (marker ? 416.f : npc ? 330.f : player ? 284.f : 254.f) * scale;
        ImGui::BeginChild("Layout", {0, std::max(80.0f, ImGui::GetContentRegionAvail().y - inspectorHeight)});
        Rows();
        ImGui::EndChild();
        ImGui::Separator();
        if (draft.selected)
        {
            Inspector(scale);
        }
        else
        {
            ImGui::TextDisabled("Select a row to focus or add at the origin.");
        }
    }

    bool Layout(SceneEditorTab tab, Application& app, float scale)
    {
        const bool stage = tab == SceneEditorTab::Stage;
        bool resume = false;
        ImGui::BeginChild(stage ? "StageTab" : "LayoutTab",
            {0, -ImGui::GetFrameHeightWithSpacing() - ImGui::GetTextLineHeightWithSpacing() - 8 * scale});
        if (stage)
        {
            if (stagePanel.Draw(draft, paths, owner->GetPlayArea()))
            {
                fit = true;
                dirty = true;
            }
        }
        else
        {
            Placements(app, scale);
        }
        ImGui::EndChild();
        ImGui::Separator();
        const bool hudDirty = hud && hud->Dirty();
        const bool canRestart = !hudDirty && !scene.sourcePath.empty() && owner->CanEditorReload();
        ImGui::BeginDisabled(!canRestart || (!dirty && !scene.newLayout));
        if (editor::FileButton("Save JSON + restart", editor::Action::FirstSave))
        {
            auto next = owner->CreateEditorReload();
            if (next && SaveSceneLayout(scene, draft.Serialize().dump()))
            {
                reload = std::move(next);
                resume = true;
            }
            else
            {
                failed = true;
            }
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        {
            ImGui::SetTooltip("Stage と Layout を一緒に保存して再起動します。\nEnvironment と HUD の変更は先に別途保存してください。\n%s", scene.sourcePath.c_str());
        }
        files.SaveAs("Layout.json", layoutStatus, [&](const std::string& path) {
            SceneDesc copy;
            const std::filesystem::path assets(StudioPaths::Base(*app.GetAssetManager()));
            if (assets.empty())
            {
                return false;
            }
            copy.sourcePath = paths.Resolve(path).string();
            copy.newLayout = true;
            return SaveSceneLayout(copy, draft.Serialize().dump());
        });
        ImGui::BeginDisabled(!canRestart || scene.newLayout);
        if (editor::FileButton("Reload"))
        {
            if (LoadSceneDesc(scene.sourcePath) && (reload = owner->CreateEditorReload()))
            {
                resume = true;
            }
            else
            {
                failed = true;
            }
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
        {
            ImGui::SetTooltip("%s", hudDirty ? "HUD を保存するか、HUD タブで再読み込みしてください。" :
                !canRestart || scene.newLayout ? "再読み込み可能な保存済みシーンが必要です。" :
                "未保存の変更を破棄し、ファイルからシーンを読み直します。");
        }
        if (editor::FileButton("Reset All"))
        {
            Restore();
            draft = LayoutDraft(scene);
            dirty = failed = reveal = false;
            layoutStatus.clear();
        }
        ImGui::SetItemTooltip("Stage と Layout の変更をすべて編集開始時の状態に戻します。");
        if (failed)
        {
            ImGui::TextColored({1,0.5f,0.4f,1}, "File error. Check changes or permissions.");
        }
        else if (!layoutStatus.empty())
        {
            ImGui::TextWrapped("%s", layoutStatus.c_str());
        }
        else if (hudDirty)
        {
            ImGui::TextDisabled("Save or reload HUD before restarting the scene.");
        }
        else if (!canRestart)
        {
            ImGui::TextDisabled("Use Save As. %s",
                scene.sourcePath.empty() ? "No scene ID or layout failed to load." : "No scene restart factory.");
        }
        else
        {
            ImGui::TextDisabled("Stage and Layout share Layout.json. Save Environment first.");
        }
        return resume;
    }
};

SceneViewer::SceneViewer(toy::Application* app) : UIScreen(app)
{
    SetPausesGame(true);
    SetModal(true);
}

SceneViewer::~SceneViewer() = default;

void SceneViewer::Open(IScene& owner)
{
    if (IsOpen())
    {
        return;
    }
    owner.RefreshStudioObjects();
    owner.RefreshCharacters();
    mSession = std::make_unique<Session>(owner, *GetApp());
    mPanel = toy::kit::RegisterStudioPanel(*GetApp()->GetImGuiSystem(), "Scene Editor",
        [this] { DrawPanel(); }, [this] { Close(); });
    mTab = SceneEditorTab::Environment;
    SelectTab(SceneEditorTab::Layout);
}

void SceneViewer::SelectTab(SceneEditorTab tab)
{
    if (!mSession)
    {
        return;
    }
    if (tab != SceneEditorTab::Environment)
    {
        SetPaused(true);
    }
    if (tab != mTab)
    {
        mSession->RestoreOverview(*GetApp()->GetRenderer());
        GetApp()->GetSoundMixer()->StopBGMPreview();
        if (mTab == SceneEditorTab::HUD)
        {
            mSession->hud->CancelDrag();
            mSession->owner->Hud().SetImagePreview(false);
        }
        if (tab == SceneEditorTab::HUD)
        {
            if (!mSession->hud)
                mSession->hud = std::make_unique<HudEditor>(mSession->assetRoot, mSession->owner->GetSceneID());
            GetApp()->GetRenderer()->SetViewMatrix(mSession->view);
        }
    }
    mTab = tab;
}

void SceneViewer::SetPaused(bool paused)
{
    if (paused == IsOnUIStack())
    {
        return;
    }
    if (paused)
    {
        // 再開時にカメラを戻せるように視点を保存し、下書きで変更した行だけプレビューに反映する。
        mSession->view = GetApp()->GetRenderer()->GetViewMatrix();
        PushToUIStack();
        for (const auto& group : mSession->draft.groups)
        {
            for (const auto& row : group.rows)
            {
                if (row.data != row.initial)
                {
                    mSession->Preview(row);
                }
            }
        }
    }
    else
    {
        // 再生中は配置プレビューを実体から外し、下書きだけを保持する。
        mMarker.reset();
        mSession->RestoreOverview(*GetApp()->GetRenderer());
        mSession->Restore();
        GetApp()->GetRenderer()->SetViewMatrix(mSession->view);
        RemoveFromUIStack();
    }
}

void SceneViewer::Close()
{
    if (!IsOpen())
    {
        return;
    }
    GetApp()->GetSoundMixer()->StopBGMPreview();
    if (mSession->hud)
    {
        mSession->owner->Hud().SetImagePreview(false);
        mSession->owner->ReloadHud();
    }
    mPanel.reset();
    SetPaused(false);
    mSession.reset();
}

void SceneViewer::DrawPanel()
{
    if (!IsOpen() || (IsOnUIStack() && !HasFocus()))
    {
        return;
    }
    auto& session = *mSession;
    const bool separate = GetApp()->GetImGuiSystem()->HasEditorWindow();
    auto* lighting = session.owner->GetLightingEditor();
    // 共通フレームのウィンドウ座標を使う。縮小時も中央の注視点を隠さず、
    // 左側の F3 パネルにはフォントや余白の変更を持ち越さない。
    const auto size = ImGui::GetIO().DisplaySize;
    const float scale = separate ? 1.f : std::clamp((size.x * 0.5f - 36) / 510, 0.65f, 1.0f);
    const auto& style = ImGui::GetStyle();
    ImGui::PushFont(nullptr, style.FontSizeBase * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {style.WindowPadding.x * scale, style.WindowPadding.y * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {style.FramePadding.x * scale, style.FramePadding.y * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {style.ItemSpacing.x * scale, style.ItemSpacing.y * scale});
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse;
    if (separate)
    {
        flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
    }
    else
    {
        // 初期配置だけを指定し、タブ切り替え後もドラッグした位置とサイズを保つ。
        const float width = std::max(1.f, size.x - 24);
        const float height = std::max(1.f, size.y - 24);
        ImGui::SetNextWindowPos({size.x - 12, 12}, ImGuiCond_Once, {1, 0});
        ImGui::SetNextWindowSize({510 * scale, 660 * scale}, ImGuiCond_Once);
        ImGui::SetNextWindowSizeConstraints({std::min(width, 510 * scale), std::min(height, 360 * scale)},
                                            {width, height});
    }
    ImGui::Begin("Scene Editor", nullptr, flags);
    if (separate)
    {
        ImGui::TextColored({0.40f, 0.86f, 0.80f, 1}, "SCENE EDITOR");
        ImGui::SameLine(150 * scale);
    }
    ImGui::TextDisabled(IsOnUIStack() ? "PAUSED" : "LIVE");
    ImGui::SameLine();
    if (ImGui::Button("Check"))
    {
        const auto layout = session.dirty ? session.draft.Serialize().dump() : std::string{};
        session.diagnostics = session.owner->CheckScene(session.dirty ? &layout : nullptr,
            session.hud && session.hud->Dirty() ? &session.hud->hud : nullptr);
        ImGui::OpenPopup("Scene Check");
    }
    ImGui::SetItemTooltip("現在のシーンを検査します。Stage、Layout、HUD の下書きも含みます。保存は行いません。");
    ImGui::SetNextWindowSizeConstraints({0,0}, {size.x * .9f, size.y * .75f});
    if (ImGui::BeginPopup("Scene Check"))
    {
        ImGui::PushTextWrapPos(std::min(580.f * scale, size.x * .8f));
        if (session.diagnostics.empty()) ImGui::TextUnformatted("No issues found.");
        for (const auto& issue : session.diagnostics)
        {
            ImGui::TextUnformatted(issue.c_str());
            ImGui::Separator();
        }
        ImGui::PopTextWrapPos();
        ImGui::EndPopup();
    }
    if (mTab == SceneEditorTab::Environment)
    {
        ImGui::SameLine();
        if (ImGui::Button(IsOnUIStack() ? "Play" : "Pause"))
        {
            SetPaused(!IsOnUIStack());
        }
        ImGui::SetItemTooltip("環境をプレビューしながらゲームの進行を再開・一時停止します。");
    }
    ImGui::SameLine();
    const bool hudDirty = session.hud && session.hud->Dirty();
    bool close = ImGui::Button((session.dirty || hudDirty) ? "Discard & close" : "Close");
    ImGui::SetItemTooltip("エディタを閉じます。Stage、Layout、HUD の未保存の変更は破棄されます。");
    ImGui::Separator();

    const float tabWidth = (ImGui::GetContentRegionAvail().x - 3 * ImGui::GetStyle().ItemSpacing.x) / 4;
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, {.5f, .5f});
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(.09f, .42f, .44f, 1));
    auto tab = [&](const char* label, SceneEditorTab id, const char* help) {
        if (ImGui::Selectable(label, mTab == id, 0, {tabWidth, ImGui::GetFrameHeight()}))
        {
            SelectTab(id);
        }
        ImGui::SetItemTooltip("%s", help);
    };
    tab(session.dirty ? "Stage *" : "Stage", SceneEditorTab::Stage, "地形のモデルや当たり判定を編集します。Layout と一緒に保存します。");
    ImGui::SameLine();
    tab(session.dirty ? "Layout *" : "Layout", SceneEditorTab::Layout, "キャラクターやオブジェクトの配置を編集します。Stage と一緒に保存します。");
    ImGui::SameLine();
    tab("Environment", SceneEditorTab::Environment, "時刻、天候、照明、BGM などを編集します。環境設定は個別に保存します。");
    ImGui::SameLine();
    tab(hudDirty ? "HUD *" : "HUD", SceneEditorTab::HUD, "ゲーム画面上で HUD の表示枠を移動・リサイズします。");
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    ImGui::Separator();

    if (mTab == SceneEditorTab::HUD)
    {
        session.hud->DrawPanel(GetUIRootRect(GetApp()->GetRenderer()));
    }
    else if (mTab != SceneEditorTab::Environment)
    {
        if (session.Layout(mTab, *GetApp(), scale))
        {
            close = true;
        }
    }
    else if (lighting)
    {
        lighting->DrawContents(false);
        session.files.DrawEnvironment(session.owner->GetSceneID(), session.environment);
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopFont();
    if (close)
    {
        auto* owner = session.owner;
        auto reload = std::move(session.reload);
        Close();
        if (reload)
        {
            owner->ReloadFromEditor(std::move(reload));
        }
        return;
    }

    if (!IsOnUIStack())
    {
        return;
    }
    if (!session.overhead) session.RestoreOverview(*GetApp()->GetRenderer());
    if (mTab != SceneEditorTab::HUD && (mTab != SceneEditorTab::Layout || (!session.overhead && !session.draft.selected)))
    {
        if (mMarker)
        {
            GetApp()->GetRenderer()->SetViewMatrix(session.view);
        }
        if (mTab != SceneEditorTab::Layout)
        {
            mMarker.reset();
            return;
        }
    }
    if (!mMarker)
    {
        mMarker = GetApp()->GetImGuiSystem()->RegisterPanel([this] { DrawMarker(); });
    }
}

void SceneViewer::DrawMarker()
{
    if (!mSession || !HasFocus()) return;
    if (mTab == SceneEditorTab::HUD)
    {
        mSession->hud->DrawOverlay(*GetApp());
        mSession->hud->Preview(mSession->owner->Hud(), GetUIRootRect(GetApp()->GetRenderer()));
        return;
    }
    if (mTab != SceneEditorTab::Layout) return;
    auto& session = *mSession;
    auto* renderer = GetApp()->GetRenderer();
    auto* draw = ImGui::GetBackgroundDrawList();
    const auto* viewport = ImGui::GetMainViewport();
    if (viewport->Size.x <= 0 || viewport->Size.y <= 0) return;
    const bool interactive = session.overhead && !ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow)
        && !ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId);
    if (session.overhead)
    {
        auto& map = session.overview;
        const float aspect = viewport->Size.x / viewport->Size.y;
        if (!session.savedProjection)
        {
            session.savedProjection = renderer->GetProjectionMatrix();
            if (auto lighting = renderer->GetLightingManager())
            {
                session.savedAtmosphere = lighting->IsAtmosphereEnabled();
                lighting->SetAtmosphereEnabled(false);
            }
        }
        if (session.fit)
        {
            map.Fit(session.draft, session.PreviewArea(), aspect, 1 - std::abs(session.panelShift));
            session.fit = false;
        }
        if (interactive)
        {
            const auto& io = ImGui::GetIO();
            map.zoom = std::clamp(map.zoom * std::pow(1.15f, io.MouseWheel), .25f, 10.f);
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Right))
                map.center += Vector3(-io.MouseDelta.x, 0, io.MouseDelta.y) * (map.height / map.zoom / viewport->Size.y);
        }
        renderer->SetViewMatrix(map.View(aspect, session.panelShift));
        renderer->SetProjectionMatrix(map.Projection(aspect));
    }
    else if (session.draft.selected)
    {
        const auto target = session.PlacementPosition(session.draft.Current());
        const float a = Math::ToRadians(session.angle);
        const auto eye = target + Vector3(std::sin(a), 0.6f, std::cos(a)) * session.distance;
        renderer->SetViewMatrix(Matrix4::CreateLookAt(eye, target, Vector3::UnitY));
        const auto center = viewport->GetCenter();
        constexpr auto color = IM_COL32(255, 205, 60, 255);
        draw->AddCircle(center, 16, color, 0, 2);
        draw->AddCircleFilled(center, 3, color);
    }

    if (renderer->GetScreenWidth() <= 0 || renderer->GetScreenHeight() <= 0) return;
    auto screen = [&](Vector2 p) {
        return ImVec2(viewport->Pos.x + p.x * viewport->Size.x / renderer->GetScreenWidth(),
                      viewport->Pos.y + p.y * viewport->Size.y / renderer->GetScreenHeight());
    };
    if (session.overhead)
    {
        auto& draft = session.draft;
        auto project = [&](Vector3 p) { return screen(renderer->WorldToScreen(p).screen); };
        if (const auto& area = session.PreviewArea())
        {
            const auto a = project(area->min), b = project(area->max);
            if (renderer->WorldToScreen(area->min).visible && renderer->WorldToScreen(area->max).visible)
                draw->AddRect({a.x, b.y}, {b.x, a.y}, IM_COL32(120, 220, 255, 200), 0.f, 2.f);
        }
        std::map<std::string, std::vector<Vector3>> patrols;
        for (const auto& group : draft.groups)
            if (group.kind == LayoutDraft::NPC)
                for (const auto& row : group.rows)
                    if (row.data.contains("patrolGroup"))
                        patrols.try_emplace(row.data.at("patrolGroup").get<std::string>());
        for (const auto& group : draft.groups)
            if (group.kind == LayoutDraft::Marker)
                for (const auto& row : group.rows)
                    if (auto it = patrols.find(row.data.value("group", std::string{})); it != patrols.end())
                        it->second.push_back(row.Position());
        constexpr auto pathColor = IM_COL32(255, 190, 75, 230);
        for (const auto& [name, points] : patrols)
        {
            for (size_t i = 0; i < points.size(); ++i)
            {
                const auto& from = points[i];
                const auto& to = points[(i + 1) % points.size()];
                if (!renderer->WorldToScreen(from).visible || !renderer->WorldToScreen(to).visible) continue;
                auto a = project(from), b = project(to);
                const float length = std::hypot(b.x - a.x, b.y - a.y);
                if (length < 20) continue;
                const float x = (b.x - a.x) / length, y = (b.y - a.y) / length;
                draw->AddLine(a, b, pathColor, 2);
                const ImVec2 tip{b.x - x * 10, b.y - y * 10};
                draw->AddTriangleFilled(tip, {tip.x - x*9 + y*5, tip.y - y*9 - x*5},
                    {tip.x - x*9 - y*5, tip.y - y*9 + x*5}, pathColor);
            }
        }

        const auto mouse = ImGui::GetMousePos();
        float closest = 14;
        for (size_t i = 0; i < draft.groups.size(); ++i)
        {
            const auto& group = draft.groups[i];
            for (size_t j = 0; j < group.rows.size(); ++j)
            {
                const auto& row = group.rows[j];
                const auto point = renderer->WorldToScreen(row.Position());
                if (!point.visible) continue;
                const auto p = screen(point.screen);
                if (group.kind != LayoutDraft::Marker)
                {
                    draw->AddCircleFilled(p, 6, IM_COL32(20, 30, 40, 220));
                    draw->AddCircleFilled(p, 4, IM_COL32(235, 245, 255, 255));
                }
                if (draft.selected && draft.group == i && draft.index == j)
                    draw->AddCircle(p, 12, IM_COL32(255, 212, 70, 255), 0, 3);
                const float distance = std::hypot(mouse.x - p.x, mouse.y - p.y);
                if (interactive && distance < closest && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                {
                    closest = distance;
                    draft.group = i;
                    draft.index = j;
                    draft.selected = session.reveal = true;
                }
            }
        }
    }
    constexpr auto color = IM_COL32(70, 240, 220, 255);
    for (const auto& group : session.draft.groups)
    {
        if (group.kind != LayoutDraft::Marker) continue;
        for (const auto& row : group.rows)
        {
            const auto pos = row.Position();
            const auto point = renderer->WorldToScreen(pos);
            if (!point.visible) continue;
            const auto p = screen(point.screen);
            draw->AddCircle(p, 7, color, 0, 2);
            const float yaw = Math::ToRadians(row.data.value("yaw", 0.f));
            const auto tip = renderer->WorldToScreen(pos + Vector3(std::sin(yaw), 0, std::cos(yaw)));
            if (tip.visible)
            {
                draw->AddLine(p, screen(tip.screen), color, 2);
                draw->AddCircleFilled(screen(tip.screen), 3, color);
            }
            const auto& id = row.data.at("id").get_ref<const std::string&>();
            draw->AddText({p.x + 11, p.y - 21}, IM_COL32_BLACK, id.c_str());
            draw->AddText({p.x + 10, p.y - 22}, color, id.c_str());
        }
    }
}

} // namespace toy::kit
