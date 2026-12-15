#include "Asset/StudioPaths.h"
#include "KitEditor/SceneViewer.h"
#include "LayoutDraft.h"
#include "Engine/Developer/LightingEditor.h"
#include "UI/UIStack.h"
#include "Physics/PhysWorld.h"
#include "KitCore/IScene.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"
#include "Asset/AssetManager.h"
#include "Audio/SoundMixer.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <filesystem>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

namespace toy::kit {

// 編集値とプレイ中の座標は分ける。重力などで JSON から移動済みの個体も
// キャンセル時には Viewer を開いた時点の位置に戻す。
struct SceneViewer::Session
{
    IScene* owner = nullptr;
    const std::string assetRoot;
    const StudioPaths paths;
    const SceneDesc& scene;
    LayoutDraft draft;
    std::unordered_map<const Vector3*, IScene::PreviewTransform> originals;
    Matrix4 view = Matrix4::Identity;
    float angle = 0, distance = 18;
    bool failed = false, dirty = false, reveal = false;
    std::unique_ptr<IScene> reload;

    SceneEnvironment& environment;
    std::string saveID;
    bool saveFailed = false;
    std::string environmentStatus, layoutStatus;

    // ID のないシーンや読込失敗時も空の下書きから別名保存できる。
    static const SceneDesc& LayoutSource(IScene& owner)
    {
        static const SceneDesc empty{.sourceJson = "{}"};
        if (const auto* layout = owner.GetSceneDesc()) return *layout;
        return empty;
    }

    Session(IScene& owner, Application& app)
        : owner(&owner), assetRoot(app.GetAssetManager()->GetAssetsPath()), paths(assetRoot),
          scene(LayoutSource(owner)), draft(scene),
          environment(owner.EnsureEditorEnvironment()) {}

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

    void EnvironmentFiles()
    {
        const auto dir = SceneDirectory(owner->GetSceneID(), assetRoot);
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

    void Restore()
    {
        for (const auto& [key, transform] : originals)
            if (auto* target = owner->FindPreviewTarget(*key)) target->set(transform);
        originals.clear();
    }

    Vector3 PlacementPosition(const LayoutDraft::Row& row) const
    {
        auto p = row.Position();
        if (row.data.value("onTop", false)) owner->SnapToTop(p, row.source);
        return p;
    }

    void Preview(const LayoutDraft::Row& row)
    {
        if (!row.source) return;
        auto* target = owner->FindPreviewTarget(*row.source);
        if (!target) return;
        auto t = originals.try_emplace(row.source, target->get()).first->second;
        const bool onTop = row.data.value("onTop", false);
        if (onTop || row.initial.value("onTop", false) || row.Position() != *row.source)
            t.position = row.Position();
        const float delta = row.data.value("yaw", 0.f) - row.initial.value("yaw", 0.f);
        if (delta != 0)
            t.rotation = Quaternion::Concatenate(t.rotation, Quaternion(Vector3::UnitY, Math::ToRadians(delta)));
        if (row.data.contains("scale")) t.scale = row.data.at("scale").get<float>();
        target->set(t);
        if (onTop && owner->SnapToTop(t.position, row.source)) target->set(t);
    }

    void AddMenu(const char* title, LayoutDraft::Kind kind, const auto& registry)
    {
        ImGui::BeginDisabled(registry.empty());
        if (ImGui::Button(title))
        {
            if (kind == LayoutDraft::Static || kind == LayoutDraft::Particle) owner->RefreshStudioObjects();
            ImGui::OpenPopup(title);
        }
        if (registry.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("No %s registered for this scene.",
                kind == LayoutDraft::Particle ? "particles" : kind == LayoutDraft::Static ? "static objects" : kind == LayoutDraft::NPC ? "NPCs" :
                kind == LayoutDraft::Companion ? "companions" : "enemy types");
        if (ImGui::BeginPopup(title))
        {
            for (const auto& [type, factory] : registry)
            {
                const bool add = ImGui::MenuItem(type.c_str());
                if (kind != LayoutDraft::Static && kind != LayoutDraft::Particle && ImGui::IsItemHovered())
                {
                    const auto& names = owner->CharacterNames();
                    if (auto it = names.find(type); it != names.end())
                        ImGui::SetTooltip("%s", it->second.c_str());
                }
                if (!add) continue;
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
            if (reveal && draft.group == i && g.kind != LayoutDraft::Player) ImGui::SetNextItemOpen(true);
            if (g.kind == LayoutDraft::Player || ImGui::CollapsingHeader(title.c_str(),
                    g.kind == LayoutDraft::Static ? 0 : ImGuiTreeNodeFlags_DefaultOpen))
            {
                for (size_t j = 0; j < g.rows.size(); ++j)
                {
                    const auto& r = g.rows[j];
                    const auto pos = PlacementPosition(r);
                    const auto type = r.data.value("type", g.name);
                    const bool missing = (g.kind == LayoutDraft::Particle && !owner->Particles().contains(type)) ||
                                         (g.kind == LayoutDraft::Static && !owner->StaticObjects().contains(type)) ||
                                         (g.kind == LayoutDraft::Companion && !owner->Companions().contains(type)) ||
                                         (g.kind == LayoutDraft::NPC && !owner->NPCs().contains(type) && !owner->Companions().contains(type)) ||
                                         (g.kind == LayoutDraft::Enemy && !owner->Enemies().contains(g.name));
                    char text[192];
                    std::snprintf(text, sizeof(text), "%c %02zu  %-16s %8.2f %8.2f %8.2f###row",
                        missing ? '!' : !r.source ? '+' : r.initial != r.data ? '*' : ' ', j + 1,
                        type.c_str(), pos.x, pos.y, pos.z);
                    ImGui::PushID(static_cast<int>(j));
                    const bool active = draft.selected && draft.group == i && draft.index == j;
                    if (missing) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.65f, 0.3f, 1));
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
                            ImGui::SetTooltip("Missing definition in %s for %s. Placement will be kept.",
                                              g.name.c_str(), type.c_str());
                    }
                    if (active && reveal) ImGui::SetScrollHereY(0.5f);
                    ImGui::PopID();
                }
            }
            ImGui::PopID();
        }
        reveal = false;
    }

    void Inspector(PhysWorld& world, float scale)
    {
        auto& row = draft.Current();
        auto& data = row.data;
        const auto& group = draft.groups[draft.group];
        const auto before = data;
        ImGui::PushID(static_cast<int>(draft.group));
        ImGui::PushID(static_cast<int>(draft.index));
        ImGui::TextColored({0.40f, 0.86f, 0.80f, 1}, "%s #%zu", data.value("type", group.name).c_str(), draft.index + 1);
        ImGui::SameLine();
        if (ImGui::Button("Reset")) data = row.initial;
        auto p = row.Position();
        ImGui::SameLine();
        GroundHit ground;
        const bool hit = world.GetGroundHitAt(p, ground);
        bool onTop = data.value("onTop", false);
        ImGui::BeginDisabled(!hit || onTop);
        if (ImGui::Button("Ground Snap"))
        {
            p.y = ground.y;
            if (group.kind == LayoutDraft::Enemy) data["onTop"] = false;
        }
        ImGui::EndDisabled();
        if (ImGui::Checkbox("Place on top", &onTop))
        {
            if (onTop || group.kind == LayoutDraft::Enemy) data["onTop"] = onTop;
            else data.erase("onTop");
        }
        ImGui::SetItemTooltip("Use the highest terrain or Ground collider at X/Z. Keeps manual Y as fallback.");
        const auto manualY = row.Position().y;
        ImGui::SameLine();
        if (onTop)
        {
            if (owner->SnapToTop(p, row.source)) ImGui::TextDisabled("Manual Y %.2f", manualY);
            else ImGui::TextDisabled("No floor - using manual Y");
        }
        else if (group.kind == LayoutDraft::Enemy && !data.contains("onTop"))
            ImGui::TextDisabled("Terrain height until Y is edited");
        else ImGui::TextDisabled("Manual Y");
        auto axis = [&](const char* name, float& value) {
            ImGui::PushID(name);
            ImGui::TextUnformatted(name);
            ImGui::SameLine();
            if (ImGui::Button("-")) value -= 0.1f;
            ImGui::SameLine();
            ImGui::SetNextItemWidth(72 * scale);
            ImGui::DragFloat("##axis", &value, 0.1f, 0, 0, "%.2f");
            ImGui::SameLine();
            if (ImGui::Button("+")) value += 0.1f;
            ImGui::PopID();
        };
        axis("X", p.x);
        ImGui::SameLine();
        ImGui::BeginDisabled(onTop);
        axis("Y", p.y);
        ImGui::EndDisabled();
        if (onTop) p.y = manualY;
        else if (p.y != manualY && group.kind == LayoutDraft::Enemy) data["onTop"] = false;
        ImGui::SameLine();
        axis("Z", p.z);
        if (p != row.Position()) row.Move(p);

        auto number = [&](const char* key, const char* label, float fallback, float speed, float min) {
            float v = data.value(key, fallback);
            ImGui::SetNextItemWidth(116 * scale);
            if (ImGui::DragFloat(label, &v, speed, 0, 0, "%.3f") && std::isfinite(v))
                data[key] = std::round(double(std::max(min, v)) * 1000) / 1000;
        };
        if (group.kind == LayoutDraft::Enemy)
        {
            number("radius", "Radius", 3, 0.1f, 0);
            ImGui::SameLine();
            int count = data.value("maxAlive", 1);
            ImGui::SetNextItemWidth(105 * scale);
            if (ImGui::InputInt("Max alive", &count)) data["maxAlive"] = std::clamp(count, 1, 1000);
            number("respawnDelaySec", "Respawn (sec)", group.spawner.at("respawnDelaySec").get<float>(), 0.1f, 0);
            ImGui::SameLine();
            if (ImGui::Button("Use group delay")) data.erase("respawnDelaySec");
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
            if (!data.contains("scale") && !target) ImGui::TextDisabled("Scale uses the factory default until edited.");
        }
        if (before != data)
        {
            dirty = true;
            Preview(row);
        }
        ImGui::SetNextItemWidth(150 * scale);
        ImGui::SliderFloat("Orbit", &angle, -180, 180, "%.0f");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(150 * scale);
        ImGui::SliderFloat("Distance", &distance, 3, 100, "%.1f");
        if (group.kind != LayoutDraft::Player)
        {
            const bool copy = ImGui::Button("Duplicate");
            ImGui::SameLine();
            if (ImGui::Button("Delete"))
            {
                if (row.source && originals.contains(row.source))
                {
                    if (auto* target = owner->FindPreviewTarget(*row.source)) target->set(originals.at(row.source));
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

    std::vector<std::string> meshes;
    bool MeshPicker(const char* label, std::string& model)
    {
        if (!ImGui::BeginCombo(label, model.empty() ? "Select mesh..." : model.c_str())) return false;
        if (ImGui::IsWindowAppearing())
        {
            meshes = paths.Meshes(paths.Enabled() ? StudioPaths::Terrain : nullptr);
            if (!paths.Enabled())
                std::stable_partition(meshes.begin(), meshes.end(), [](const auto& path) {
                    return path.starts_with("Terrain/");
                });
        }
        bool changed = false;
        if (meshes.empty()) ImGui::TextDisabled("No terrain meshes found");
        for (const auto& file : meshes)
        {
            if (ImGui::Selectable(file.c_str(), model == file))
            {
                changed = model != file;
                model = file;
            }
            if (model == file) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
        return changed;
    }

    void GroundEditor(const std::filesystem::path& assets)
    {
        ImGui::SeparatorText("Ground");
        ImGui::TextWrapped("Save JSON + restart to apply. Ground Snap uses the current terrain.");
        for (size_t i = 0; i < draft.grounds.size(); ++i)
        {
            ImGui::PushID(static_cast<int>(i));
            auto& entry = draft.grounds[i];
            auto model = entry.at("model").get<std::string>();
            if (MeshPicker("Mesh", model))
            {
                entry["model"] = model;
                dirty = true;
            }
            std::error_code ec;
            if (!std::filesystem::is_regular_file(assets / model, ec))
                ImGui::TextColored({1, .5f, .4f, 1}, "Missing mesh: %s", model.c_str());
            auto vector = [&](const char* label, const char* key, float speed, bool scale = false) {
                const float initial = scale ? 1.f : 0.f;
                std::array<float, 3> v{initial, initial, initial};
                if (entry.contains(key)) entry.at(key).get_to(v);
                if (ImGui::DragFloat3(label, v.data(), speed, scale ? .001f : 0.f,
                                      scale ? std::numeric_limits<float>::max() : 0.f, "%.3f",
                                      scale ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None))
                {
                    entry[key] = v;
                    dirty = true;
                }
            };
            vector("Position", "position", .1f);
            vector("Rotation (deg)", "rotation", 1);
            vector("Scale", "scale", .01f, true);
            bool collision = entry.value("collision", true);
            if (ImGui::Checkbox("Collision", &collision))
            {
                entry["collision"] = collision;
                dirty = true;
            }
            int area = entry.value("playArea", "Auto") == "Auto" ? 0 : 1;
            if (ImGui::Combo("Play Area", &area, "Auto\0None\0"))
            {
                entry["playArea"] = area == 0 ? "Auto" : "None";
                dirty = true;
            }
            const bool remove = ImGui::Button("Remove ground");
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
        if (MeshPicker(draft.grounds.empty() ? "Mesh" : "+ Ground", model))
        {
            draft.grounds.push_back({{"model", model}, {"position", {0,0,0}}, {"rotation", {0,0,0}},
                                     {"scale", {1,1,1}}, {"collision", true}, {"playArea", "Auto"}});
            dirty = true;
        }
        ImGui::Separator();
    }

    void Placements(Application& app, float scale)
    {
        AddMenu("+ Static", LayoutDraft::Static, owner->StaticObjects());
        ImGui::SameLine();
        AddMenu("+ NPC", LayoutDraft::NPC, owner->NPCs());
        ImGui::SameLine();
        AddMenu("+ Spawn", LayoutDraft::Enemy, owner->Enemies());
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
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Reload placement choices. Existing actors stay unchanged.");
        }
        if (owner->Particles().empty() && owner->StaticObjects().empty() && owner->NPCs().empty() &&
            owner->Companions().empty() && owner->Enemies().empty() &&
            std::ranges::none_of(draft.groups, [](const auto& group) { return !group.rows.empty(); }))
        {
            ImGui::Spacing();
            ImGui::TextWrapped("No placement types or player start configured for this scene.");
            ImGui::TextDisabled("Use Stage for terrain or Environment for lighting and BGM.");
            return;
        }
        if (!scene.player)
        {
            ImGui::TextDisabled("Player (not configured)");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("This layout has no player start position.");
        }
        ImGui::TextDisabled("     Source layout          X        Y        Z");
        ImGui::BeginChild("Layout", {0, std::max(80.0f, ImGui::GetContentRegionAvail().y - 254 * scale)});
        Rows();
        ImGui::EndChild();
        ImGui::Separator();
        if (draft.selected) Inspector(*app.GetPhysWorld(), scale);
        else ImGui::TextDisabled("Select a row to focus or add at the origin.");
    }

    bool Layout(SceneEditorTab tab, Application& app, float scale)
    {
        const bool stage = tab == SceneEditorTab::Stage;
        bool resume = false;
        ImGui::BeginChild(stage ? "StageTab" : "LayoutTab",
            {0, -ImGui::GetFrameHeightWithSpacing() - ImGui::GetTextLineHeightWithSpacing() - 8 * scale});
        if (stage) GroundEditor(app.GetAssetManager()->GetAssetsPath());
        else Placements(app, scale);
        ImGui::EndChild();
        ImGui::Separator();
        const bool canRestart = !scene.sourcePath.empty() && owner->CanEditorReload();
        ImGui::BeginDisabled(!canRestart || (!dirty && !scene.newLayout));
        if (ImGui::Button("Save JSON + restart"))
        {
            auto next = owner->CreateEditorReload();
            if (next && SaveSceneLayout(scene, draft.Serialize().dump()))
            {
                reload = std::move(next);
                resume = true;
            }
            else failed = true;
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Save Stage and Layout together. Save Environment first.\n%s", scene.sourcePath.c_str());
        ImGui::SameLine();
        SaveAs("Layout.json", layoutStatus, [&](const std::string& path) {
            SceneDesc copy;
            const std::filesystem::path assets(app.GetAssetManager()->GetAssetsPath());
            if (assets.empty()) return false;
            copy.sourcePath = (assets / path).string();
            copy.newLayout = true;
            return SaveSceneLayout(copy, draft.Serialize().dump());
        });
        ImGui::SameLine();
        if (ImGui::Button("Reset All"))
        {
            Restore();
            draft = LayoutDraft(scene);
            dirty = failed = reveal = false;
            layoutStatus.clear();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!canRestart || scene.newLayout);
        if (ImGui::Button("Reload"))
        {
            if (LoadSceneDesc(scene.sourcePath) && (reload = owner->CreateEditorReload())) resume = true;
            else failed = true;
        }
        ImGui::EndDisabled();
        if (failed) ImGui::TextColored({1,0.5f,0.4f,1}, "File error. Check changes or permissions.");
        else if (!layoutStatus.empty()) ImGui::TextWrapped("%s", layoutStatus.c_str());
        else if (!canRestart) ImGui::TextDisabled("Use Save As. %s",
            scene.sourcePath.empty() ? "No scene ID or layout failed to load." : "No scene restart factory.");
        else ImGui::TextDisabled("Stage and Layout share Layout.json. Save Environment first.");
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
    if (IsOpen()) return;
    owner.RefreshStudioObjects();
    owner.RefreshCharacters();
    mSession = std::make_unique<Session>(owner, *GetApp());
    mPanel = GetApp()->GetImGuiSystem()->RegisterEditorPanel("Scene Editor",
        [this] { DrawPanel(); }, [this] { Close(); });
    mTab = SceneEditorTab::Environment;
    SelectTab(SceneEditorTab::Layout);
}

void SceneViewer::SelectTab(SceneEditorTab tab)
{
    if (!mSession) return;
    if (tab != SceneEditorTab::Environment) SetPaused(true);
    if (tab != mTab) GetApp()->GetSoundMixer()->StopBGMPreview();
    mTab = tab;
}

void SceneViewer::SetPaused(bool paused)
{
    if (paused == IsOnUIStack()) return;
    if (paused)
    {
        mSession->view = GetApp()->GetRenderer()->GetViewMatrix();
        PushToUIStack();
        for (const auto& group : mSession->draft.groups)
            for (const auto& row : group.rows)
                if (row.data != row.initial) mSession->Preview(row);
    }
    else
    {
        // 再生中は配置プレビューを実体から外し、下書きだけを保持する。
        mMarker.reset();
        mSession->Restore();
        GetApp()->GetRenderer()->SetViewMatrix(mSession->view);
        RemoveFromUIStack();
    }
}

void SceneViewer::Close()
{
    if (!IsOpen()) return;
    GetApp()->GetSoundMixer()->StopBGMPreview();
    mPanel.reset();
    SetPaused(false);
    mSession.reset();
}

void SceneViewer::DrawPanel()
{
    if (!IsOpen() || (IsOnUIStack() && !HasFocus())) return;
    auto& session = *mSession;
    const bool separate = GetApp()->GetImGuiSystem()->HasEditorWindow();
    auto* lighting = GetApp()->GetLightingEditor();
    // 共通フレームのウィンドウ座標を使う。縮小時も中央の注視点を隠さず、
    // 左側の F3 パネルにはフォントや余白の変更を持ち越さない。
    const auto size = ImGui::GetIO().DisplaySize;
    const float scale = separate ? 1.f : std::clamp((size.x * 0.5f - 36) / 510, 0.65f, 1.0f);
    ImGui::PushFont(nullptr, 16 * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14 * scale, 12 * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8 * scale, 5 * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6 * scale, 6 * scale});
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse;
    if (separate)
        flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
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
    if (mTab == SceneEditorTab::Environment)
    {
        ImGui::SameLine(235 * scale);
        if (ImGui::Button(IsOnUIStack() ? "Play" : "Pause")) SetPaused(!IsOnUIStack());
    }
    ImGui::SameLine(330 * scale);
    bool close = ImGui::Button(session.dirty ? "Discard & close" : "Close");
    ImGui::Separator();

    const float tabWidth = (ImGui::GetContentRegionAvail().x - 2 * ImGui::GetStyle().ItemSpacing.x) / 3;
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, {.5f, .5f});
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(.09f, .42f, .44f, 1));
    auto tab = [&](const char* label, SceneEditorTab id) {
        if (ImGui::Selectable(label, mTab == id, 0, {tabWidth, ImGui::GetFrameHeight()})) SelectTab(id);
    };
    tab(session.dirty ? "Stage *" : "Stage", SceneEditorTab::Stage);
    ImGui::SameLine();
    tab(session.dirty ? "Layout *" : "Layout", SceneEditorTab::Layout);
    ImGui::SameLine();
    tab("Environment", SceneEditorTab::Environment);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    ImGui::Separator();

    if (mTab != SceneEditorTab::Environment)
    {
        if (session.Layout(mTab, *GetApp(), scale)) close = true;
    }
    else if (lighting)
    {
        lighting->DrawContents(false);
        session.EnvironmentFiles();
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopFont();
    if (close)
    {
        auto* owner = session.owner;
        auto reload = std::move(session.reload);
        Close();
        if (reload) owner->ReloadFromEditor(std::move(reload));
        return;
    }

    if (!IsOnUIStack()) return;
    if (mTab == SceneEditorTab::Stage || !session.draft.selected)
    {
        if (mMarker) GetApp()->GetRenderer()->SetViewMatrix(session.view);
        mMarker.reset();
        return;
    }
    if (!mMarker) mMarker = GetApp()->GetImGuiSystem()->RegisterPanel([this] { DrawMarker(); });
}

void SceneViewer::DrawMarker()
{
    if (!mSession || mTab == SceneEditorTab::Stage || !HasFocus() || !mSession->draft.selected) return;
    auto& session = *mSession;
    const auto target = session.PlacementPosition(session.draft.Current());
    const float a = Math::ToRadians(session.angle);
    const auto eye = target + Vector3(std::sin(a), 0.6f, std::cos(a)) * session.distance;
    GetApp()->GetRenderer()->SetViewMatrix(Matrix4::CreateLookAt(eye, target, Vector3::UnitY));

    // 注視点はシーンの手前、パネルの背面に描く。
    auto* draw = ImGui::GetBackgroundDrawList();
    const auto center = ImGui::GetMainViewport()->GetCenter();
    constexpr auto color = IM_COL32(255, 205, 60, 255);
    draw->AddCircle(center, 16, color, 0, 2);
    draw->AddCircleFilled(center, 3, color);
}

} // namespace toy::kit
