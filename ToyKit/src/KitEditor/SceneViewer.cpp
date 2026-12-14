#include "KitEditor/SceneViewer.h"
#include "LayoutDraft.h"
#include "Physics/PhysWorld.h"
#include "KitCore/IScene.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"
#include <imgui.h>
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

    explicit Session(const SceneDesc& scene) : draft(scene) {}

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

    bool Layout(const SceneDesc& scene, PhysWorld& world, bool separate)
    {
        // 共通フレームのウィンドウ座標を使う。縮小時も中央の注視点を隠さず、
        // 右側の F3 パネルにはフォントや余白の変更を持ち越さない。
        const auto size = ImGui::GetIO().DisplaySize;
        const float scale = separate ? 1.f : std::clamp((size.x * 0.5f - 36) / 510, 0.65f, 1.0f);
        ImGui::PushFont(nullptr, 16 * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14 * scale, 12 * scale});
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8 * scale, 5 * scale});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6 * scale, 6 * scale});
        if (!separate)
        {
            ImGui::SetNextWindowPos({12, 12});
            ImGui::SetNextWindowSize({510 * scale, std::clamp(size.y - 24, 1.0f, 660 * scale)});
        }
        ImGui::Begin("Scene Viewer", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextColored({0.40f, 0.86f, 0.80f, 1}, "SCENE VIEWER");
        ImGui::SameLine(160 * scale);
        ImGui::TextDisabled(dirty ? "PAUSED / modified" : "PAUSED");
        ImGui::SameLine(365 * scale);
        bool resume = ImGui::Button(dirty ? "F10  Discard" : "F10  Resume");
        ImGui::Separator();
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
        ImGui::BeginChild("Layout", {0, std::max(80.0f, ImGui::GetContentRegionAvail().y - 282 * scale)});
        Rows();
        ImGui::EndChild();
        ImGui::Separator();
        if (draft.selected) Inspector(world, scale);
        else ImGui::TextDisabled("Select a row to focus or add at the origin.");
        ImGui::Separator();
        ImGui::BeginDisabled(!dirty || scene.sourcePath.empty());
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
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", scene.sourcePath.c_str());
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
        if (!failed && dirty) ImGui::TextDisabled("Add/delete on restart. F10 discards changes.");
        if (failed) ImGui::TextColored({1,0.5f,0.4f,1}, "File error. Check changes or permissions.");
        ImGui::End();
        ImGui::PopStyleVar(3);
        ImGui::PopFont();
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
    if (mScene) return;
    mScene = owner.GetSceneDesc();
    if (!mScene) return;

    mSession = std::make_unique<Session>(*mScene);
    mSession->owner = &owner;
    mSession->view = GetApp()->GetRenderer()->GetViewMatrix();
    mPanel = GetApp()->GetImGuiSystem()->RegisterEditorPanel("F10  Scene",
        [this] { DrawPanel(); }, [this] { Close(); });
    PushToUIStack();
}

void SceneViewer::Close()
{
    if (!mScene) return;
    mPanel.reset();
    mMarker.reset();
    mSession->Restore();
    GetApp()->GetRenderer()->SetViewMatrix(mSession->view);
    mSession.reset();
    mScene = nullptr;
    RemoveFromUIStack();
}

void SceneViewer::DrawPanel()
{
    if (!mScene || !HasFocus()) return;
    auto& session = *mSession;
    auto* ui = GetApp()->GetImGuiSystem();
    if (session.Layout(*mScene, *GetApp()->GetPhysWorld(), ui->HasEditorWindow()))
    {
        // Close でセッションを破棄する前に遷移先を取り出す。
        auto* owner = session.owner;
        auto reload = std::move(session.reload);
        Close();
        if (reload) owner->ReloadFromEditor(std::move(reload));
        return;
    }

    if (!session.draft.selected)
    {
        if (mMarker) GetApp()->GetRenderer()->SetViewMatrix(session.view);
        mMarker.reset();
        return;
    }
    if (!mMarker) mMarker = ui->RegisterPanel([this] { DrawMarker(); });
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
