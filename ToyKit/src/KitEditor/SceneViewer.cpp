#include "KitEditor/SceneViewer.h"
#include "KitCore/SceneDesc.h"
#include "KitCore/IScene.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace toy::kit {

// 編集値とプレイ中の座標は分ける。重力などで JSON から移動済みの個体も
// キャンセル時には Viewer を開いた時点の位置に戻す。
struct SceneViewer::Session
{
    IScene* owner = nullptr;
    const Vector3* selected = nullptr;
    std::string label;
    PositionEdits edits;
    PositionEdits originals;
    Matrix4 view = Matrix4::Identity;
    float angle = 0, distance = 18;
    bool failed = false;
    std::unique_ptr<IScene> reload;

    Vector3 Value(const Vector3& p) const
    {
        auto it = edits.find(&p);
        return it == edits.end() ? p : it->second;
    }

    void Move(const Vector3& p)
    {
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return;
        if (p == *selected) edits.erase(selected);
        else edits[selected] = p;
        if (auto* target = owner->FindPreviewTarget(*selected))
        {
            auto it = originals.try_emplace(selected, target->get()).first;
            target->set(p == *selected ? it->second : p);
        }
    }

    void Row(const std::string& type, size_t index, const Vector3& source)
    {
        const auto p = Value(source);
        char text[160];
        std::snprintf(text, sizeof(text), "%c %02zu  %-16s %8.2f %8.2f %8.2f",
                      edits.contains(&source) ? '*' : ' ', index + 1, type.c_str(), p.x, p.y, p.z);
        ImGui::PushID(&source);
        if (ImGui::Selectable(text, selected == &source))
        {
            selected = &source;
            label = type + "  #" + std::to_string(index + 1);
        }
        ImGui::PopID();
    }

    void Placement(const ScenePlacement& item, size_t index)
    {
        Row(item.type.empty() ? "Player" : item.type, index, item.position);
        if (ImGui::IsItemHovered())
        {
            ImGui::BeginTooltip();
            ImGui::Text("Yaw: %.1f deg", 360.0f * std::atan2(item.rotation.y, item.rotation.w) / Math::Pi);
            if (item.scale) ImGui::Text("Scale: %.2f", *item.scale);
            else ImGui::TextUnformatted("Scale: default");
            ImGui::EndTooltip();
        }
    }

    bool Layout(const SceneDesc& scene)
    {
        // 共通フレームのウィンドウ座標を使う。縮小時も中央の注視点を隠さず、
        // 右側の F3 パネルにはフォントや余白の変更を持ち越さない。
        const auto size = ImGui::GetIO().DisplaySize;
        const float scale = std::clamp((size.x * 0.5f - 36) / 510, 0.65f, 1.0f);
        ImGui::PushFont(nullptr, 16 * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14 * scale, 12 * scale});
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8 * scale, 5 * scale});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6 * scale, 6 * scale});
        ImGui::SetNextWindowPos({12, 12});
        ImGui::SetNextWindowSize({510 * scale, std::clamp(size.y - 24, 1.0f, 660 * scale)});
        ImGui::Begin("Scene Viewer", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextColored({0.40f, 0.86f, 0.80f, 1}, "SCENE VIEWER");
        ImGui::SameLine(160 * scale);
        ImGui::TextDisabled("PAUSED  /  %zu edit%s", edits.size(), edits.size() == 1 ? "" : "s");
        ImGui::SameLine(365 * scale);
        bool resume = ImGui::Button(edits.empty() ? "F10  Resume" : "F10  Discard");
        ImGui::Separator();
        ImGui::TextDisabled("     Source layout          X        Y        Z");
        ImGui::BeginChild("Layout", {0, std::max(80.0f, ImGui::GetContentRegionAvail().y - 185 * scale)});
        if (scene.player) Placement(*scene.player, 0);
        const auto group = [this](const char* name, const std::vector<ScenePlacement>& items, bool open)
        {
            const auto title = std::string(name) + "  (" + std::to_string(items.size()) + ")";
            if (ImGui::CollapsingHeader(title.c_str(), open ? ImGuiTreeNodeFlags_DefaultOpen : 0))
                for (size_t i = 0; i < items.size(); ++i) Placement(items[i], i);
        };
        group("NPCs", scene.npcs, true);
        group("Static objects", scene.staticObjects, false);
        for (size_t i = 0; i < scene.spawners.size(); ++i)
        {
            const auto& spawner = scene.spawners[i];
            ImGui::PushID(static_cast<int>(i));
            const auto title = "Spawn / " + spawner.type + "  (" + std::to_string(spawner.points.size()) + ")";
            if (ImGui::CollapsingHeader(title.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
            {
                for (size_t j = 0; j < spawner.points.size(); ++j)
                {
                    const auto& point = spawner.points[j];
                    Row(spawner.type, j, point.position);
                    ImGui::TextDisabled("     Max %zu    Radius %.1f    Respawn %.1fs", point.maxAlive,
                                        point.radius, point.respawnDelaySec.value_or(spawner.respawnDelaySec));
                }
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::Separator();
        if (selected)
        {
            ImGui::TextColored({0.40f, 0.86f, 0.80f, 1}, "%s", label.c_str());
            ImGui::SameLine();
            ImGui::TextDisabled(owner->FindPreviewTarget(*selected) ? "Position" : "Spawn position");
            ImGui::SameLine(410 * scale);
            if (ImGui::Button("Reset")) Move(*selected);
            auto p = Value(*selected);
            float xyz[] = {p.x, p.y, p.z};
            for (int i = 0; i < 3; ++i)
            {
                ImGui::PushID(i);
                const float before = xyz[i];
                if (i) ImGui::SameLine();
                ImGui::Text("%c", 'X' + i);
                ImGui::SameLine();
                if (ImGui::Button("-")) xyz[i] -= 0.1f;
                ImGui::SameLine();
                ImGui::SetNextItemWidth(76 * scale);
                ImGui::DragFloat("##axis", &xyz[i], 0.1f, 0, 0, "%.2f", ImGuiSliderFlags_NoInput);
                ImGui::SameLine();
                if (ImGui::Button("+")) xyz[i] += 0.1f;
                if (before != xyz[i]) xyz[i] = float(std::round(double(xyz[i]) * 100.0) / 100.0);
                ImGui::PopID();
            }
            Vector3 next(xyz[0], xyz[1], xyz[2]);
            if (next != p) Move(next);
            ImGui::SetNextItemWidth(150 * scale);
            ImGui::SliderFloat("Orbit", &angle, -180, 180, "%.0f");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(150 * scale);
            ImGui::SliderFloat("Distance", &distance, 3, 100, "%.1f");
        }
        else ImGui::TextDisabled("Select a row to focus. Drag X, Y or Z to move.");
        ImGui::Separator();
        ImGui::BeginDisabled(edits.empty() || scene.sourcePath.empty());
        if (ImGui::Button("Save JSON + restart"))
        {
            auto next = owner->CreateEditorReload();
            if (next && SaveScenePositions(scene, edits))
            {
                reload = std::move(next);
                resume = true;
            }
            else failed = true;
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", scene.sourcePath.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("Before difficulty scaling");
        if (!failed && !edits.empty()) ImGui::TextDisabled("Save restarts the stage. F10 discards all edits.");
        if (failed) ImGui::TextColored({1,0.5f,0.4f,1}, "Save failed. Check file changes / permissions.");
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

    mSession = std::make_unique<Session>();
    mSession->owner = &owner;
    mSession->view = GetApp()->GetRenderer()->GetViewMatrix();
    mPanel = GetApp()->GetImGuiSystem()->RegisterPanel([this] { DrawPanel(); });
    PushToUIStack();
}

void SceneViewer::Close()
{
    if (!mScene) return;
    mPanel.reset();
    for (const auto& [key, pos] : mSession->originals)
        if (auto* target = mSession->owner->FindPreviewTarget(*key)) target->set(pos);
    GetApp()->GetRenderer()->SetViewMatrix(mSession->view);
    mSession.reset();
    mScene = nullptr;
    RemoveFromUIStack();
}

void SceneViewer::DrawPanel()
{
    if (!mScene || !HasFocus()) return;
    auto& session = *mSession;
    if (session.Layout(*mScene))
    {
        // Close でセッションを破棄する前に遷移先を取り出す。
        auto* owner = session.owner;
        auto reload = std::move(session.reload);
        Close();
        if (reload) owner->ReloadFromEditor(std::move(reload));
        return;
    }

    if (!session.selected) return;
    const auto target = session.Value(*session.selected);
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
