#include "KitEditor/SceneViewer.h"
#include "LayoutDraft.h"
#include "Engine/Debug/LightingEditor.h"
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
#include <cmath>
#include <cstdio>
#include <limits>

namespace toy::kit {

// 編集値とプレイ中の座標は分ける。重力などで JSON から移動済みの個体も
// キャンセル時には Viewer を開いた時点の位置に戻す。
struct SceneViewer::Session
{
    IScene* owner = nullptr;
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

    explicit Session(IScene& scene) : owner(&scene), environment(scene.EnsureEditorEnvironment())
    {
        if (const auto* layout = scene.GetSceneDesc()) draft = LayoutDraft(*layout);
    }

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
        const auto directory = SceneDirectory(saveID);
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
        const auto dir = SceneDirectory(owner->GetSceneID());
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

    void Preview(const LayoutDraft::Row& row)
    {
        if (!row.source) return;
        auto* target = owner->FindPreviewTarget(*row.source);
        if (!target) return;
        auto t = originals.try_emplace(row.source, target->get()).first->second;
        if (row.Position() != *row.source) t.position = row.Position();
        const float delta = row.data.value("yaw", 0.f) - row.initial.value("yaw", 0.f);
        if (delta != 0)
            t.rotation = Quaternion::Concatenate(t.rotation, Quaternion(Vector3::UnitY, Math::ToRadians(delta)));
        if (row.data.contains("scale")) t.scale = row.data.at("scale").get<float>();
        target->set(t);
    }

    void AddMenu(const char* title, LayoutDraft::Kind kind, const auto& registry)
    {
        ImGui::BeginDisabled(registry.empty());
        if (ImGui::Button(title)) ImGui::OpenPopup(title);
        if (ImGui::BeginPopup(title))
        {
            for (const auto& [type, factory] : registry)
            {
                const bool add = ImGui::MenuItem(type.c_str());
                if (kind != LayoutDraft::Static && ImGui::IsItemHovered())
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
                    const auto pos = r.Position();
                    const auto type = r.data.value("type", g.name);
                    const bool missing = (g.kind == LayoutDraft::NPC && !owner->NPCs().contains(type)) ||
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
                            ImGui::SetTooltip("Missing %s: %s. Check ID and Role. Placement will be kept.",
                                              g.kind == LayoutDraft::NPC ? "NPC" : "Enemy", type.c_str());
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
        ImGui::BeginDisabled(!hit);
        if (ImGui::Button("Ground Snap")) p.y = ground.y;
        ImGui::EndDisabled();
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
        axis("Y", p.y);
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
            number("yaw", "Yaw", 0, 0.5f, std::numeric_limits<float>::lowest());
            ImGui::SameLine();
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
                    owner->FindPreviewTarget(*row.source)->set(originals.at(row.source));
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

    bool Layout(const SceneDesc& scene, Application& app, float scale)
    {
        bool resume = false;
        ImGui::BeginChild("LayoutTab", {0, -ImGui::GetFrameHeightWithSpacing() - ImGui::GetTextLineHeightWithSpacing() - 8 * scale});
        AddMenu("+ Static", LayoutDraft::Static, owner->StaticObjects());
        ImGui::SameLine();
        AddMenu("+ NPC", LayoutDraft::NPC, owner->NPCs());
        ImGui::SameLine();
        AddMenu("+ Spawn", LayoutDraft::Enemy, owner->Enemies());
        ImGui::SameLine();
        if (owner->CanRefreshCharacters())
        {
            if (ImGui::Button("Refresh Characters")) owner->RefreshCharacters();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Reload placement choices. Existing actors stay unchanged.");
        }
        else ImGui::TextDisabled("Base layout");
        ImGui::TextDisabled("     Source layout          X        Y        Z");
        ImGui::BeginChild("Layout", {0, std::max(80.0f, ImGui::GetContentRegionAvail().y - 224 * scale)});
        Rows();
        ImGui::EndChild();
        ImGui::Separator();
        if (draft.selected) Inspector(*app.GetPhysWorld(), scale);
        else ImGui::TextDisabled("Select a row to focus or add at the origin.");
        ImGui::EndChild();
        ImGui::Separator();
        ImGui::BeginDisabled((!dirty && !scene.newLayout) || scene.sourcePath.empty());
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
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s\nSave Environment edits before restarting.", scene.sourcePath.c_str());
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
        }
        ImGui::SameLine();
        if (ImGui::Button("Reload"))
        {
            if (LoadSceneDesc(scene.sourcePath) && (reload = owner->CreateEditorReload())) resume = true;
            else failed = true;
        }
        if (!failed && !layoutStatus.empty()) ImGui::TextWrapped("%s", layoutStatus.c_str());
        else if (!failed && dirty) ImGui::TextDisabled("Add/delete on restart. Closing discards layout changes.");
        if (failed) ImGui::TextColored({1,0.5f,0.4f,1}, "File error. Check changes or permissions.");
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
    mScene = owner.GetSceneDesc();
    mSession = std::make_unique<Session>(owner);
    mPanel = GetApp()->GetImGuiSystem()->RegisterEditorPanel("Scene Editor",
        [this] { DrawPanel(); }, [this] { Close(); });
    mTab = SceneEditorTab::Environment;
    if (mScene) SelectTab(SceneEditorTab::Layout);
}

void SceneViewer::SelectTab(SceneEditorTab tab)
{
    if (!mSession) return;
    if (tab == SceneEditorTab::Layout)
    {
        if (!mScene) return;
        SetPaused(true);
        if (!IsOnUIStack()) return;
    }
    if (tab != mTab) GetApp()->GetSoundMixer()->StopBGMPreview();
    mTab = tab;
}

void SceneViewer::SetPaused(bool paused)
{
    if (paused == IsOnUIStack()) return;
    if (paused)
    {
        auto* ui = GetApp()->GetUIStack();
        if (ui->IsGamePaused() || ui->IsInputCaptured()) return;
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
    mScene = nullptr;
}

void SceneViewer::DrawPanel()
{
    if (!IsOpen() || (IsOnUIStack() && !HasFocus())) return;
    auto& session = *mSession;
    const bool separate = GetApp()->GetImGuiSystem()->HasEditorWindow();
    auto* lighting = GetApp()->GetLightingEditor();
    auto* ui = GetApp()->GetUIStack();
    const bool canPause = IsOnUIStack() || (!ui->IsGamePaused() && !ui->IsInputCaptured());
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
        ImGui::BeginDisabled(!canPause);
        if (ImGui::Button(IsOnUIStack() ? "Play" : "Pause")) SetPaused(!IsOnUIStack());
        ImGui::EndDisabled();
    }
    ImGui::SameLine(330 * scale);
    bool close = ImGui::Button(session.dirty ? "Discard & close" : "Close");
    ImGui::Separator();

    const float tabWidth = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * .5f;
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, {.5f, .5f});
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(.09f, .42f, .44f, 1));
    ImGui::BeginDisabled(!mScene || !canPause);
    if (ImGui::Selectable(session.dirty ? "Layout *" : "Layout",
                          mTab == SceneEditorTab::Layout, 0, {tabWidth, ImGui::GetFrameHeight()}))
        SelectTab(SceneEditorTab::Layout);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!lighting || !GetApp()->GetSceneEnvironment());
    if (ImGui::Selectable("Environment", mTab == SceneEditorTab::Environment, 0, {tabWidth, ImGui::GetFrameHeight()}))
        SelectTab(SceneEditorTab::Environment);
    ImGui::EndDisabled();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    ImGui::Separator();

    if (mTab == SceneEditorTab::Layout && mScene)
    {
        if (session.Layout(*mScene, *GetApp(), scale)) close = true;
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
    if (!session.draft.selected)
    {
        if (mMarker) GetApp()->GetRenderer()->SetViewMatrix(session.view);
        mMarker.reset();
        return;
    }
    if (!mMarker) mMarker = GetApp()->GetImGuiSystem()->RegisterPanel([this] { DrawMarker(); });
}

void SceneViewer::DrawMarker()
{
    if (!mSession || !HasFocus() || !mSession->draft.selected) return;
    auto& session = *mSession;
    const auto target = session.draft.Current().Position();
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
