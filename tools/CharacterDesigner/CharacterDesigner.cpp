#include "Entry.h"
#include "Project.h"
#include "BehaviorTest.h"
#include "PlayerTest.h"
#include "AppearancePanel.h"
#include "Physics/PhysWorld.h"
#include "Guides.h"
#include "ToyLib.h"
#include "Render/LightingManager.h"
#include "Engine/Developer/ImGuiSystem.h"
#include "Engine/Runtime/AnimationPlayer.h"
#include "Asset/Animation/AnimationClip.h"
#include "Utils/JsonHelper.h"
#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_stdlib.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <future>
#include <vector>

namespace character_designer {
namespace fs = std::filesystem;

// SDL may finish on another thread, even after the workspace has closed.
static void SDLCALL Selected(void* data, const char* const* paths, int)
{
    std::unique_ptr<std::promise<std::string>> reply(
        static_cast<std::promise<std::string>*>(data));
    if (!paths)
        reply->set_exception(std::make_exception_ptr(std::runtime_error(SDL_GetError())));
    else
        reply->set_value(paths[0] ? paths[0] : "");
}

struct CharacterDesigner::GameList
{
    std::vector<fs::path> games;
    fs::path selected;
    std::string error;
    toy::ImGuiSystem::PanelHandle panel;
};

struct CharacterDesigner::Workspace
{
    CharacterDesigner& app;
    const Project project;
    std::vector<fs::path> games; // 一覧を開いたときに調べ直す。
    fs::path selectedGame, nextGame; // nextGame は UpdateGame で開く。
    toy::SkeletalMeshComponent* skin;
    toy::ImGuiSystem::PanelHandle panel;
    toy::ImGuiSystem::PanelHandle controls;
    CharacterData defaults; // 開いた定義、またはモデルを選び直した直後の値。
    bool showGrid = true;
    bool showAxes = true;
    CharacterData character;
    AppearancePanel appearance{app};
    std::unique_ptr<BehaviorTest> test;
    std::unique_ptr<PlayerTest> playerTest;
    PlayerTestMode playerMode = PlayerTestMode::Free;
    Vector3 targetPosition{0, 0, 8};
    bool testTop = true;
    float testRadius = 18;
    toy::Cube meshBounds;
    bool showBody = true;
    bool showAttack = false;
    bool showSensor = false;
    bool top = false;
    std::vector<CharacterEntry> entries;
    fs::path opened, pending, targetFile, pendingModel;
    std::vector<std::string> models;
    std::string savedJson, saveId;
    bool newModel = false;
    bool saveAs = false;
    std::string error;
    std::string status;
    std::future<std::string> selection;
    int clip = 0;
    float rate = 1;
    float angle = 0;
    float height = 1.6f;
    float distance = 8;
    std::string copyStatus;
    bool includeDefaults = false;

    Workspace(CharacterDesigner& owner, const Project& folders) : app(owner), project(folders)
    {
        skin = app.CreateActor<toy::Actor>()->CreateComponent<toy::SkeletalMeshComponent>();
        Refresh();
        for (const auto& entry : entries)
        {
            OpenCharacter(entry.file);
            if (skin->GetMesh()) break;
        }
        OpenControls();
        panel = app.GetImGuiSystem()->RegisterPanel([this] { Draw(); });
    }

    std::vector<std::string> ClipNames(const std::string& model)
    {
        std::vector<std::string> names;
        if (auto mesh = app.GetAssetManager()->GetMesh(model))
            for (const auto& item : mesh->GetAnimationClips()) names.push_back(item.mName);
        return names;
    }

    bool IsPlayer() const { return character.role == toy::kit::character::CharacterRole::Player; }

    int IdleClip() const { return IsPlayer() ? character.player.motions.idle : character.motions.idle; }

    void Load(const CharacterData& next)
    {
        const auto& path = next.model;
        auto mesh = app.GetAssetManager()->GetMesh(path);
        if (!mesh || mesh->GetAnimationClips().empty())
        {
            error = "キャラクターを読み込めませんでした。 " + path;
            return;
        }
        if (!ValidMotions(next, mesh->GetAnimationClips().size()))
        {
            error = "割り当てたクリップが見つかりません。 " + path;
            return;
        }
        error.clear();
        status.clear();
        app.GetRenderer()->WaitIdle();
        mesh->SetCancelRootTranslation(!next.appearance.rootBone.empty());
        mesh->SetCancelNodeName(next.appearance.rootBone);
        character = next;
        // 非戦闘の JSON に省略されたクリップも、後で戦闘を有効にできるようにする。
        for (const auto& binding : toy::kit::character::MotionBindings)
            if (size_t(character.motions.*binding.member) >= mesh->GetAnimationClips().size())
                character.motions.*binding.member = 0;
        defaults = character;
        appearance.Reload();
        skin->SetMesh(mesh);
        skin->SetToonRender(next.appearance.toon);
        skin->SetContourFactor(next.appearance.contour);
        meshBounds = toy::BoundingVolumeComponent::MeshBounds(mesh->GetVertexArray());
        clip = IdleClip();
        skin->GetAnimPlayer()->Play(clip, true);
        rate = 1;
    }

    void ColliderEditor(const char* label, const char* tooltip, Collider& collider, const Collider& defaults)
    {
        const bool open = ImGui::TreeNode(label);
        ImGui::SetItemTooltip("%s", tooltip);
        if (!open) return;
        ImGui::DragFloat3("Offset", collider.offset.data(), .01f, -20, 20, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("判定の箱をずらす量です（X, Y, Z）。\n元モデルの単位で指定し、キャラクターの Scale に合わせて変わります。");
        ImGui::DragFloat3("Scale", collider.scale.data(), .01f, .01f, 10, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("モデルの大きさから求めた箱に掛ける倍率です（X: 幅, Y: 高さ, Z: 奥行き）。");
        if (ImGui::SmallButton("Reset collider")) collider = defaults;
        ImGui::SetItemTooltip("キャラクターを開いた時点（モデルを選び直した場合はその直後）の値に戻します。");
        ImGui::TreePop();
    }

    void ChooseModel(bool create)
    {
        newModel = create;
        auto reply = std::make_unique<std::promise<std::string>>();
        selection = reply->get_future();
        static constexpr SDL_DialogFileFilter filter{"Animated model", "gltf;glb;fbx;dae"};
        SDL_ShowOpenFileDialog(Selected, reply.release(), nullptr, &filter, 1, Utf8(project.Paths().Directory(toy::StudioPaths::Models)).c_str(), false);
    }

    void Refresh()
    {
        try
        {
            entries = ListCharacters(project.Characters());
            if (std::none_of(entries.begin(), entries.end(), [&](const auto& e) { return e.file == targetFile; }))
                targetFile.clear();
        }
        catch (const std::exception& e) { error = e.what(); }
    }

    CharacterData Read(const fs::path& file)
    {
        std::ifstream input(file);
        const auto data = nlohmann::json::parse(input);
        toy::kit::character::CharacterPresets legacy;
        if (data.at("version").get<int>() < 4)
        {
            // 旧形式には表示設定がない。ゲーム固有の値を仮定せず、標準値で補う。
            const auto model = data.at("model").get<std::string>();
            auto& base = legacy[model];
            base.hasCombat = data.at("type") == "enemy";
            for (const auto& binding : toy::kit::character::MotionBindings)
                base.motions.*binding.member = 0;
        }
        auto c = toy::kit::character::ParseCharacter(data.dump(), legacy);
        if (c.id != Utf8(file.stem())) throw std::runtime_error("ファイル名と ID が一致しません。");
        return c;
    }

    void OpenCharacter(const fs::path& file)
    {
        try
        {
            Load(Read(file));
            if (!error.empty()) return;
            opened = file;
            savedJson = toy::kit::character::CharacterJson(character);
        }
        catch (const std::exception& e) { error = Utf8(file.filename()) + "  " + e.what(); }
    }

    void ApplyModel(const fs::path& file)
    {
        const auto path = ModelPath(project.Assets(), file);
        if (!newModel && path == character.model) { error.clear(); return; }
        const auto clips = ClipNames(path);
        if (clips.empty())
            throw std::runtime_error("アニメーション付きのモデルを選択してください。");
        auto next = newModel ? CharacterData{} : character;
        next.model = path;
        next.appearance.rootBone.clear();
        if (newModel)
        {
            next.name = Utf8(file.stem());
            if (ValidId(next.name)) next.id = next.name;
        }
        const auto oldClips = newModel ? std::vector<std::string>{} : ClipNames(character.model);
        std::string missing;
        for (const auto& binding : toy::kit::character::MotionBindings)
        {
            const auto old = character.motions.*binding.member;
            int index = size_t(old) < oldClips.size() ? FindClip(clips, oldClips[old]) : -1;
            if (index < 0) index = FindClip(clips, binding.key);
            if (index < 0 && next.role != toy::kit::character::CharacterRole::Player && next.UsesMotion(binding))
                missing += std::string(" ") + binding.label;
            next.motions.*binding.member = std::max(index, 0);
        }
        for (const auto& binding : toy::kit::character::PlayerMotionBindings)
        {
            const int old = character.player.motions.*binding.member;
            int index = size_t(old) < oldClips.size() ? FindClip(clips, oldClips[old]) : -1;
            if (index < 0) index = FindClip(clips, binding.key);
            if (index < 0 && binding.alias) index = FindClip(clips, binding.alias);
            if (index < 0 && next.role == toy::kit::character::CharacterRole::Player) missing += std::string(" ") + binding.label;
            next.player.motions.*binding.member = std::max(index, 0);
        }
        if (newModel && ValidId(next.id) && std::any_of(entries.begin(), entries.end(),
            [&](const auto& entry) { return entry.file.stem() == next.id; }))
            next.id.clear();
        Load(next);
        if (!error.empty()) return;
        if (newModel)
        {
            opened.clear();
            savedJson.clear();
        }
        if (!missing.empty()) status = "クリップ 0 を仮に割り当てました。Animation で確認してください。" + missing;
    }

    void SwitchCharacter()
    {
        if (!pending.empty()) OpenCharacter(pending);
        else if (pendingModel.empty()) ChooseModel(true);
        else
        {
            newModel = true;
            try { ApplyModel(pendingModel); }
            catch (const std::exception& e) { error = e.what(); }
        }
    }

    bool Files()
    {
        if (selection.valid())
        {
            if (selection.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            {
                ImGui::TextDisabled("モデルを選択してください。");
                return false;
            }
            try
            {
                const auto path = selection.get();
                if (!path.empty()) ApplyModel(std::u8string(path.begin(), path.end()));
            }
            catch (const std::exception& e) { error = e.what(); }
        }

        bool change = false;
        const auto label = opened.empty() ? std::string("New character") : Utf8(opened.stem());
        if (ImGui::BeginCombo("編集中", label.c_str()))
        {
            if (ImGui::IsWindowAppearing()) Refresh();
            for (const auto& entry : entries)
                if (ImGui::Selectable(entry.label.c_str(), opened == entry.file))
                {
                    pending = entry.file;
                    change = true;
                }
            ImGui::EndCombo();
        }
        if (ImGui::Button("New")) ImGui::OpenPopup("New model");
        if (ImGui::BeginPopup("New model"))
        {
            if (ImGui::IsWindowAppearing())
                models = project.Paths().Files(toy::StudioPaths::Models, {".gltf", ".glb", ".fbx", ".dae"});
            auto choose = [&](const fs::path& path) {
                pending.clear();
                pendingModel = path;
                change = true;
            };
            if (ImGui::Selectable("Browse...")) choose({});
            ImGui::Separator();
            if (models.empty()) ImGui::TextDisabled("Place animated models in Studio/Models");
            for (const auto& model : models)
                if (ImGui::Selectable(model.c_str())) choose(project.Assets() / std::u8string(model.begin(), model.end()));
            ImGui::EndPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Refresh")) { error.clear(); Refresh(); }
        if (change)
        {
            if (skin->GetMesh() && savedJson != toy::kit::character::CharacterJson(character))
                ImGui::OpenPopup("Unsaved changes");
            else SwitchCharacter();
        }
        if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted("未保存の変更を破棄して切り替えますか？");
            if (ImGui::Button("Discard")) { ImGui::CloseCurrentPopup(); SwitchCharacter(); }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        ImGui::SameLine();
        ImGui::BeginDisabled(!skin->GetMesh());
        ImGui::BeginDisabled(!ValidId(character.id));
        if (ImGui::Button("Save")) { saveAs = false; saveId = character.id; ImGui::OpenPopup("Save character"); }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Save As")) { saveAs = true; saveId.clear(); ImGui::OpenPopup("Save character"); }
        ImGui::EndDisabled();
        if (ImGui::BeginPopupModal("Save character", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            if (ImGui::IsWindowAppearing()) Refresh();
            if (saveAs) ImGui::InputText("ID", &saveId);
            ImGui::PushTextWrapPos(400);
            const auto directory = opened.empty() || saveAs ? project.Characters() : opened.parent_path();
            ImGui::TextUnformatted(Utf8(directory).c_str());
            ImGui::PopTextWrapPos();
            const bool valid = ValidId(saveId);
            const auto file = directory / (valid ? saveId + ".json" : "");
            std::error_code ec;
            const bool exists = valid && fs::exists(file, ec);
            const bool duplicate = valid && std::any_of(entries.begin(), entries.end(), [&](const auto& entry) {
                return entry.file != file && entry.file.stem() == saveId;
            });
            if (!valid) ImGui::TextUnformatted("半角英字で始まる有効な ID を入力してください。");
            else ImGui::Text("%s.json を保存します。", saveId.c_str());
            if (ec) ImGui::TextUnformatted("保存先を確認できません。");
            else if (duplicate || (saveAs && exists)) ImGui::TextUnformatted("既存の ID です。別の ID を指定してください。");
            else if (exists) ImGui::TextUnformatted("上書き前に元のファイルをバックアップします。");
            ImGui::BeginDisabled(!valid || bool(ec) || duplicate || (saveAs && exists));
            if (ImGui::Button(exists && !saveAs ? "Overwrite" : "Save"))
            {
                try
                {
                    auto copy = character;
                    copy.id = saveId;
                    toy::kit::character::SaveCharacter(directory, copy, exists);
                    character.id = saveId;
                    opened = file;
                    savedJson = toy::kit::character::CharacterJson(character);
                    error.clear();
                    status = "保存しました。 " + Utf8(file);
                    Refresh();
                }
                catch (const std::exception& e) { error = e.what(); }
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        return !selection.valid();
    }

    void Inspector()
    {
        auto& c = character;
        ImGui::TextWrapped("Model  %s", c.model.c_str());
        if (ImGui::Button("Open Model...")) ChooseModel(!skin->GetMesh());
        ImGui::SetItemTooltip("モデルだけを差し替えます。名前と能力値を維持し、\nクリップは名前で照合します。");
        if (!skin->GetMesh())
        {
            ImGui::TextWrapped("New で Studio/Models 内のアニメーション付きモデルを選択してください。");
            return;
        }
        ImGui::InputText("ID", &c.id);
        ImGui::SetItemTooltip("ファイル名になる識別子です（<ID>.json）。\n半角英字で始め、半角英数字と _ を使います。");
        ImGui::InputText("Name", &c.name);
        ImGui::SetItemTooltip("ネームボードに表示する名前です。");
        using namespace toy::kit::character;
        if (ImGui::BeginCombo("Role", RoleNames[static_cast<int>(c.role)]))
        {
            for (auto role : {CharacterRole::None, CharacterRole::Player, CharacterRole::NPC, CharacterRole::Enemy, CharacterRole::Companion})
            {
                if (!ImGui::Selectable(RoleNames[static_cast<int>(role)], role == c.role)) continue;
                c.role = role;
                if (role == CharacterRole::Companion)
                {
                    c.hasCombat = true;
                    c.behavior.standard = {Routine::Idle, CombatTrigger::OnSight};
                }
                clip = IdleClip();
                skin->GetAnimPlayer()->Play(clip, true);
                if (role != CharacterRole::NPC && c.behavior.standard.routine == Routine::Chase)
                    c.behavior.standard.routine = Routine::Idle;
            }
            ImGui::EndCombo();
        }
        ImGui::BeginDisabled(c.role == CharacterRole::Companion);
        ImGui::Checkbox("Combat stats", &c.hasCombat);
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("HP、攻撃力、攻撃判定、戦闘の性格を持たせます。\n戦わない NPC はオフにします。");
        ImGui::Checkbox("Align to ground", &c.enableGroundPose);
        ImGui::SetItemTooltip("オンにすると、斜面に合わせて体が傾きます。オフでは直立を保ちます。");
        ImGui::SliderFloat("Scale", &c.scale, 0.1f, 6, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("キャラクター全体の大きさの倍率です。");
        ImGui::SliderFloat("Yaw", &c.yaw, -180, 180, "%.0f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("モデルの向きの補正です（度）。\nモデルの正面と進む向きを合わせます。");
    }

    void Appearance() { appearance.Draw(character); }

    void Colliders()
    {
        auto& c = character;
        ImGui::SeparatorText("Collider   /   X Y Z");
        if (!skin->GetMesh()) return;
        ColliderEditor("Body", "体の当たり判定です。", c.body, defaults.body);
        if (c.hasCombat) ColliderEditor("Attack", "攻撃が当たる範囲です。攻撃モーション中だけ有効になります。", c.attack, defaults.attack);
    }

    void Sensor()
    {
        auto& c = character;
        ImGui::SeparatorText("Vision");
        ImGui::SliderFloat("FOV", &c.fov, 1, 180, "%.0f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("正面の視野角です（度）。");
        ImGui::SliderFloat("Distance", &c.sight, 1, 50, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("視界の最大距離です。");
        ImGui::SliderFloat("Near distance", &c.nearDistance, 0, 50, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("この距離以内では、背後の相手も検知します（黄色の円）。\n0 で無効になります。半径は最大でも Distance までです。");
        ImGui::Checkbox("Require LOS", &c.requireLOS);
        ImGui::SetItemTooltip("オンにすると、近距離でも壁や地面に遮られた相手を検知しません。\nガイドは遮蔽物を考慮しません。");
    }

    void Parameters()
    {
        using namespace toy::kit::character;
        auto& c = character;
        auto& b = c.behavior;
        constexpr auto clamp = ImGuiSliderFlags_AlwaysClamp;
        if (c.hasCombat)
        {
            ImGui::SliderInt("HP", &c.hp, 1, 500, "%d", clamp);
            ImGui::SetItemTooltip("最大 HP です。");
            if (c.role == CharacterRole::Companion || c.role == CharacterRole::Enemy)
            {
                ImGui::Checkbox("Despawn on death", &c.despawnOnDeath);
                ImGui::SetItemTooltip("OFF では死亡モーションの最後の姿勢で残ります。退場するまで同じ枠の敵は再出現しません。");
            }
            ImGui::SliderInt("Damage", &c.damage, 1, 100, "%d", clamp);
            ImGui::SetItemTooltip("攻撃が当たったときに与えるダメージです。");
            ImGui::Checkbox("Knockback", &c.knockback.enabled);
            ImGui::SetItemTooltip("攻撃が命中したときに相手を押し出します。");
            ImGui::BeginDisabled(!c.knockback.enabled);
            ImGui::SliderFloat("Knockback distance", &c.knockback.distance, 0, 20, "%.2f", clamp);
            ImGui::SliderFloat("Knockback duration (s)", &c.knockback.duration, 0.01f, 5, "%.2f", clamp);
            ImGui::EndDisabled();
        }
        if (IsPlayer())
        {
            ImGui::SeparatorText("Player");
            ImGui::Checkbox("Lock on", &c.player.lockOn);
            ImGui::BeginDisabled(!c.player.lockOn);
            ImGui::SliderFloat("Break distance", &c.player.breakDistance, 1, 100, "%.1f", clamp);
            ImGui::SliderFloat("Lost grace (s)", &c.player.lostGraceSec, 0, 5, "%.2f", clamp);
            ImGui::EndDisabled();
            if (!c.hasCombat) ImGui::TextWrapped("Combat stats がオフのため、通常攻撃は無効です。");
            return;
        }
        const bool companion = c.role == CharacterRole::Companion;
        if (!companion && c.role != CharacterRole::Enemy && c.role != CharacterRole::NPC) return;
        BehaviorControls();
        if (ImGui::Button("Reset AI parameters"))
        {
            const auto standard = b.standard;
            b = defaults.behavior;
            c.companion = defaults.companion;
            b.standard = standard;
        }
        ImGui::SetItemTooltip("AI の数値を、キャラクターを開いた時点（モデルを選び直した場合はその直後）に戻します。\nHP と Damage は戻りません。");
        if (c.role == CharacterRole::Enemy || b.standard.routine == Routine::Wander)
        {
            ImGui::SliderFloat("Wander radius", &b.wanderRadius, .01f, 25, "%.2f", clamp);
            ImGui::SetItemTooltip("出現地点を中心に歩き回る半径です。");
        }
        auto slider = [](auto& desc, const auto& p)
        {
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * .52f);
            const bool changed = ImGui::SliderFloat(p.label, &(desc.*p.member), p.min, p.max, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SetItemTooltip("%s", p.help);
            return changed;
        };
        if (companion)
        {
            ImGui::SeparatorText("Companion");
            auto& f = c.companion;
            ImGui::SliderFloat("Follow distance", &f.followDistance, 0, 100, "%.1f", clamp);
            ImGui::SliderFloat("Stop distance", &f.stopDistance, 0, 100, "%.1f", clamp);
            ImGui::SliderFloat("Max leader distance", &f.maxLeaderDistance, 0, 100, "%.1f", clamp);
            ImGui::SliderFloat("Return distance", &f.returnDistance, 0, 100, "%.1f", clamp);
            ImGui::TextWrapped("Follow で追従し Stop で停止。Max を超えると戦闘を中断し Return まで合流します。");
            if (!f.IsValid()) ImGui::TextWrapped("Stop < Follow <= Return < Max にしてください。");
        }
        else if (c.role == CharacterRole::NPC && b.standard.routine == Routine::Chase)
        {
            ImGui::SeparatorText("Chase");
            for (const auto& p : ChaseParameters) slider(b.chase, p);
            const float limit = b.chase.loseDistance * b.chase.loseRangeMultiplier;
            ImGui::Text("Lose target at %.2f m", limit);
            if (b.chase.stopRange >= limit || b.chase.stopRange >= c.sight)
                ImGui::TextWrapped("Stop range は視界距離と追跡終了距離より小さくしてください。");
        }
        else if (c.role == CharacterRole::Enemy || b.standard.routine == Routine::Flee)
        {
            ImGui::SeparatorText("Flee and observe");
            auto& f = b.flee;
            for (const auto& p : FleeParameters)
            {
                if (!slider(f, p)) continue;
                // 最小値・最大値が逆転したら、操作中の端を優先して反対側を合わせる。
                auto pair = [&](float& low, float& high)
                {
                    if (low <= high) return;
                    if (&(f.*p.member) == &low) high = low;
                    else low = high;
                };
                pair(f.fleeDurationMin, f.fleeDurationMax);
                pair(f.observeDurationMin, f.observeDurationMax);
            }
            if (f.stopRange >= f.resumeFleeDistance || f.resumeFleeDistance >= f.loseDistance)
                ImGui::TextWrapped("逃走を繰り返すには、Stop range < Resume distance < Lose distance になるように設定してください。");
        }
        if (!c.hasCombat) return;
        if (companion || c.role == CharacterRole::Enemy)
        {
            ImGui::SeparatorText("Targeting");
            auto& t = b.targeting;
            using namespace toy::kit;
            if (ImGui::BeginCombo("Target policy", TargetPolicyNames[static_cast<int>(t.policy)]))
            {
                for (auto value : {TargetPolicy::Nearest, TargetPolicy::LowestHp})
                    if (ImGui::Selectable(TargetPolicyNames[static_cast<int>(value)], t.policy == value))
                        t.policy = value;
                ImGui::EndCombo();
            }
            ImGui::SliderFloat("Switch cooldown (s)", &t.switchCooldownSec, 0, 10, "%.2f", clamp);
            ImGui::SetItemTooltip("反撃先を変更後、別の相手に切り替えない時間です。");
        }
        ImGui::SeparatorText("Combat");
        if (ImGui::BeginCombo("Combat Style", CombatStyleNames[static_cast<int>(b.style)]))
        {
            for (auto style : {CombatStyle::Aggressive, CombatStyle::Balanced, CombatStyle::Defensive, CombatStyle::Custom})
            {
                if (ImGui::Selectable(CombatStyleNames[static_cast<int>(style)], style == b.style))
                    b.SetCombatStyle(style);
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("攻撃重視 / バランス / 生存重視 / 個別設定。攻撃範囲と移動速度は維持します。");
        if (c.role == CharacterRole::NPC)
            ImGui::TextWrapped("戦闘 AI を使う NPC 用です。通常の NPC プレビューでは戦闘しません。");
        ImGui::SliderFloat("Disengage", &b.disengageDistance, 1, 100, "%.1f", clamp);
        ImGui::SetItemTooltip("相手がこの距離以上離れると、戦闘をやめます。");
        if (b.disengageDistance <= b.personality.attackRange)
            ImGui::TextWrapped("戦闘をやめる距離（Disengage）が攻撃開始距離以下です。");
        ImGui::PushID("combat");
        ImGui::Checkbox("Approach on attack", &b.personality.approachOnAttack);
        ImGui::SetItemTooltip("攻撃時に相手へ踏み込みます。OFF では攻撃が届くまで歩いて近づきます。");
        ImGui::BeginDisabled(!b.personality.approachOnAttack);
        ImGui::SliderFloat("Max approach", &b.personality.maxApproach, 0, 20, "%.2f", clamp);
        ImGui::SetItemTooltip("攻撃時に踏み込める最大距離です。すでに届く場合は踏み込みません。");
        ImGui::EndDisabled();
        for (const auto& p : CombatParameters)
        {
            if (!slider(b.personality, p)) continue;
            b.style = b.GetCombatStyle();
        }
        ImGui::PopID();
    }

    void Json() { Source(false); }
    void Cpp() { Source(true); }

    void Source(bool cpp)
    {
        if (ImGui::IsWindowAppearing()) copyStatus.clear();
        if (!ValidId(character.id))
        {
            ImGui::TextWrapped("Character タブで有効な ID を入力してください。");
            return;
        }
        if (cpp)
        {
            ImGui::TextWrapped("KitCharacter/CharacterFactory.h をインクルードし、関数内の JSON 読み込み部分と置き換えます。");
            if (ImGui::Checkbox("Include defaults", &includeDefaults)) copyStatus.clear();
            ImGui::SetItemTooltip("ToyKit の初期値と同じ項目も出力します。");
        }
        auto text = cpp ? CharacterCpp(character, includeDefaults) : CharacterJson(character);
        if (ImGui::Button("Copy to clipboard"))
            copyStatus = SDL_SetClipboardText(text.c_str())
                ? (cpp ? "C++ をコピーしました。" : "JSON をコピーしました。") : SDL_GetError();
        ImGui::SameLine();
        ImGui::TextUnformatted(copyStatus.c_str());
        ImGui::InputTextMultiline("##source", &text, {-1, -1}, ImGuiInputTextFlags_ReadOnly);
    }

    bool CanShowAttack() const
    {
        using namespace toy::kit::character;
        return character.hasCombat && (!test || character.role == CharacterRole::Companion || (character.role == CharacterRole::Enemy &&
               character.behavior.standard.trigger != CombatTrigger::None));
    }

    void GuideControls()
    {
        auto toggle = [](const char* label, bool& value, ImU32 color)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, color);
            ImGui::Checkbox(label, &value);
            ImGui::PopStyleColor();
        };
        toggle("Body", showBody, BodyColor);
        if (CanShowAttack())
        {
            ImGui::SameLine();
            toggle("Attack", showAttack, AttackColor);
        }
        ImGui::SameLine();
        toggle("Sensor", showSensor, VisionColor);
        if (!test && !playerTest)
        {
            ImGui::SameLine();
            if (ImGui::Checkbox("Top view", &top) && top) showSensor = true;
        }
        ImGui::Checkbox("Grid", &showGrid);
        ImGui::SameLine();
        ImGui::Checkbox("Axes", &showAxes);
        if (showSensor)
        {
            ImGui::SameLine();
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(NearColor), "Near  %.1f", NearRadius(character));
        }
        if (!test && !playerTest && ImGui::TreeNode("Camera"))
        {
            ImGui::BeginDisabled(top);
            ImGui::SliderFloat("Height", &height, -2, 8, "%.1f");
            ImGui::SliderFloat("Zoom", &distance, 2, 30, "%.1f", ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::Button("Reset view")) { height = 1.6f; distance = 8; angle = 0; }
            ImGui::EndDisabled();
            ImGui::TreePop();
        }
    }

    void Animations()
    {
        auto* player = skin->GetAnimPlayer();
        if (!player) return;
        const auto& clips = skin->GetMesh()->GetAnimationClips();
        auto label = [&](int i) { return std::to_string(i) + "   " + clips[i].mName; };
        auto preview = [&](int index, bool once)
        {
            clip = index;
            // 単発モーションは終端で止め、同じ行の再生ボタンで何度でも確認できる。
            if (once) player->PlayOnce(clip, -1);
            else player->Play(clip, true);
            player->Pause(false);
        };
        ImGui::Text("Preview   %s", label(clip).c_str());
        if (player->IsFinished() && !player->IsLooping())
        {
            if (ImGui::Button("Replay")) preview(clip, true);
        }
        else if (ImGui::Button(player->IsPaused() ? "Play" : "Pause"))
            player->Pause(!player->IsPaused());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-50);
        ImGui::SliderFloat("Rate", &rate, .1f, 2, "%.1fx", ImGuiSliderFlags_AlwaysClamp);
        player->SetPlayRate(rate);

        if (ImGui::BeginCombo("Browse clips", label(clip).c_str()))
        {
            for (int i = 0; i < int(clips.size()); ++i)
                if (ImGui::Selectable(label(i).c_str(), clip == i)) preview(i, false);
            ImGui::EndCombo();
        }
        ImGui::SeparatorText("Action assignments");
        if (ImGui::Button("Reset assignments"))
        {
            if (IsPlayer()) character.player.motions = defaults.player.motions;
            else character.motions = defaults.motions;
            preview(IdleClip(), false);
        }
        if (!ImGui::BeginTable("Motion clips", 3, ImGuiTableFlags_RowBg)) return;
        ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthFixed, 112);
        ImGui::TableSetupColumn("Clip", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Preview", ImGuiTableColumnFlags_WidthFixed, 58);
        ImGui::TableHeadersRow();
        auto row = [&](const auto& binding, int& index)
        {
            ImGui::PushID(binding.key);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(binding.label);
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-1);
            if (ImGui::BeginCombo("##clip", label(index).c_str()))
            {
                for (int i = 0; i < int(clips.size()); ++i)
                {
                    if (ImGui::Selectable(label(i).c_str(), index == i))
                    {
                        index = i;
                        preview(index, binding.once);
                    }
                    if (i == index) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            ImGui::TableNextColumn();
            if (ImGui::Button(binding.once ? "Once" : "Loop", {-1, 0})) preview(index, binding.once);
            ImGui::PopID();
        };
        if (IsPlayer())
        {
            for (const auto& binding : toy::kit::character::PlayerMotionBindings)
                row(binding, character.player.motions.*binding.member);
        }
        else
        {
            for (const auto& binding : toy::kit::character::MotionBindings)
                if (character.UsesMotion(binding)) row(binding, character.motions.*binding.member);
        }
        ImGui::EndTable();
        if (IsPlayer() && character.player.motions.jump == character.player.motions.idle)
            ImGui::TextWrapped("Jump と Idle が同じです。ジャンプ用のクリップを確認してください。");
    }

    void StartTest()
    {
        if (!skin->GetMesh()) return;
        error.clear();
        if (character.role == toy::kit::character::CharacterRole::Companion && !character.companion.IsValid())
        {
            error = "Companion: Stop < Follow <= Return < Max にしてください。";
            return;
        }
        CharacterData target;
        if (!IsPlayer() || playerMode != PlayerTestMode::Free)
        {
            try { target = targetFile.empty() ? character : Read(targetFile); }
            catch (const std::exception& e) { error = e.what(); return; }
            if (IsPlayer() && playerMode == PlayerTestMode::Enemy &&
                target.role != toy::kit::character::CharacterRole::Enemy)
            {
                error = "テスト相手に Role が Enemy のキャラクターを選んでください。";
                return;
            }
            const auto mesh = app.GetAssetManager()->GetMesh(target.model);
            if (!mesh || !ValidMotions(target, mesh->GetAnimationClips().size()))
            {
                error = "テスト相手のモデルまたはモーションを読み込めませんでした。";
                return;
            }
        }
        app.GetRenderer()->WaitIdle();
        test.reset();
        playerTest.reset();
        if (IsPlayer()) playerTest = std::make_unique<PlayerTest>(app, character, playerMode, target);
        else test = std::make_unique<BehaviorTest>(app, character, targetPosition, target);
        skin->SetVisible(false);
    }

    void StopTest()
    {
        app.GetRenderer()->WaitIdle();
        test.reset();
        playerTest.reset();
        skin->SetVisible(true);
    }

    bool BehaviorControls()
    {
        using namespace toy::kit::character;
        auto& standard = character.behavior.standard;
        auto& routine = standard.routine;
        if (character.role == CharacterRole::Companion) return false;
        const bool npc = character.role == CharacterRole::NPC;
        bool changed = false;
        ImGui::SeparatorText("Standard Behavior");
        ImGui::TextWrapped("標準の行動を JSON に保存します。");
        if (ImGui::BeginCombo("Routine", RoutineNames[static_cast<int>(routine)]))
        {
            for (auto value : {Routine::Idle, Routine::Wander, Routine::Flee, Routine::Chase})
            {
                if (!npc && value == Routine::Chase) continue;
                if (ImGui::Selectable(RoutineNames[static_cast<int>(value)], routine == value))
                {
                    changed = routine != value;
                    routine = value;
                }
            }
            ImGui::EndCombo();
        }
        if (npc) return changed;
        if (!character.hasCombat)
        {
            ImGui::TextWrapped("Combat stats がオフのため、戦闘開始条件は無効です。");
            return changed;
        }
        if (ImGui::BeginCombo("Start combat", TriggerNames[static_cast<int>(standard.trigger)]))
        {
            for (auto value : {CombatTrigger::None, CombatTrigger::OnSight, CombatTrigger::OnDamage})
                if (ImGui::Selectable(TriggerNames[static_cast<int>(value)], standard.trigger == value))
                {
                    changed = changed || standard.trigger != value;
                    standard.trigger = value;
                }
            ImGui::EndCombo();
        }
        if (standard.routine == Routine::Flee && standard.trigger == CombatTrigger::OnSight)
            ImGui::TextWrapped("OnSight では逃走より戦闘を優先します。ダメージを受けるまで逃げる場合は OnDamage を選びます。");
        return changed;
    }

    void TestControls()
    {
        if (ImGui::Button("Stop test")) { StopTest(); return; }
        ImGui::SameLine();
        if (ImGui::Button("Restart")) { StartTest(); return; }
        if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
        if (playerTest)
        {
            playerTest->DrawStatus();
            GuideControls();
            return;
        }
        ImGui::SameLine();
        ImGui::Checkbox("Top view", &testTop);
        // 選び直した動き方は、最初の状態から確認できるように生成し直す。
        if (BehaviorControls()) StartTest();
        if (!test) return;
        ImGui::SeparatorText(character.role == toy::kit::character::CharacterRole::Companion ? "Leader" : "Target");
        ImGui::TextWrapped("Top view ではクリックまたはドラッグでプレイヤーを移動できます。ホイールでズームします。");
        bool moved = ImGui::SliderFloat("Target X", &targetPosition.x, -48, 48, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        moved |= ImGui::SliderFloat("Target Z", &targetPosition.z, -48, 48, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        auto place = [&](const char* label, float z)
        {
            if (ImGui::Button(label))
            {
                targetPosition = test->Body().GetPosition() + test->Body().GetForward() * z;
                moved = true;
            }
        };
        place("Close", 1);
        ImGui::SameLine();
        place("In front", std::min(8.f, character.sight * .7f));
        ImGui::SameLine();
        place("Behind", -7);
        ImGui::SameLine();
        place("Far", character.sight + 5);
        if (moved)
        {
            test->MoveTarget(targetPosition);
            targetPosition = test->TargetPosition();
        }
        if (testTop)
            ImGui::SliderFloat("View radius", &testRadius, 5, 70, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        test->DrawStatus();
        if (CanShowAttack() && showAttack)
            ImGui::TextWrapped("円は攻撃開始距離の上限（%.2f）を示します。箱は攻撃の当たり判定で、有効な間は明るくなります。",
                               character.behavior.personality.attackRange);
        ImGui::SeparatorText("Guides");
        GuideControls();
    }

    void TestViewport(const ImVec2& size, float width, const Matrix4& projection)
    {
        const auto& io = ImGui::GetIO();
        const auto& body = test->Body();
        const float w = size.x - width;
        ImGui::Text("%s   /   %s", test->StateName(), testTop ? "クリックでターゲットを移動" : "ドラッグで回転");
        const auto area = ImGui::GetContentRegionAvail();
        ImGui::InvisibleButton("Test area", {std::max(area.x, 1.f), std::max(area.y, 1.f)});
        Matrix4 view;
        if (testTop)
        {
            if (ImGui::IsItemHovered()) testRadius = std::clamp(testRadius - io.MouseWheel, 5.f, 70.f);
            // 真上から +Z を上に表示。ガイドと同じ投影倍率でマウスを地面のXZへ戻す。
            const float scale = std::max(projection.mat[0][0] * size.x / w, projection.mat[1][1]);
            const float elevation = testRadius * scale;
            view = Matrix4::CreateLookAt(Vector3(0, elevation, 0), Vector3::Zero, Vector3::UnitZ);
            if (ImGui::IsItemActive())
            {
                const float x = (2 * io.MousePos.x - w) / (size.x * projection.mat[0][0]);
                const float z = (1 - 2 * io.MousePos.y / size.y) / projection.mat[1][1];
                test->MoveTarget(Vector3(x * elevation, 0, z * elevation));
                targetPosition = test->TargetPosition();
            }
        }
        else
        {
            if (ImGui::IsItemActive()) angle += io.MouseDelta.x * .01f;
            if (ImGui::IsItemHovered()) distance = std::clamp(distance - io.MouseWheel, 2.f, 30.f);
            const Vector3 at = body.GetPosition() + Vector3(0, height, 0);
            view = Matrix4::CreateLookAt(at + Vector3(std::sin(angle) * distance, 3, std::cos(angle) * distance),
                                         at, Vector3::UnitY);
        }
        app.GetRenderer()->SetViewMatrix(view);
        Guides world{view, projection, size, ImGui::GetWindowDrawList()};
        if (showGrid) world.Grid(48);
        if (showAxes) world.Axes();
        const auto target = test->TargetPosition();
        constexpr auto color = IM_COL32(255, 136, 210, 255);
        world.Line(target - Vector3::UnitX, target + Vector3::UnitX, color);
        world.Line(target - Vector3::UnitZ, target + Vector3::UnitZ, color);
        world.Line(target, target + Vector3(0, 3.5f, 0), color);
        if (body.IsDespawned()) return;
        // 本体のローカル座標で作った判定と視野を、移動・回転後の位置に重ねる。
        Guides local{body.GetWorldTransform() * view, projection, size, world.draw};
        local.Line(Vector3::Zero, Vector3(0, 0, 2), VisionColor);
        DrawGuides(local, testTop);
    }

    void DrawGuides(const Guides& guides, bool overhead)
    {
        const auto& c = character;
        if (showSensor) guides.Sensor(c, overhead);
        if (showBody) guides.Box(ColliderBounds(meshBounds, c.scale, c.body), BodyColor);
        if (showAttack && CanShowAttack())
        {
            if (test) guides.Range(c.behavior.personality.attackRange);
            const bool inactive = (test && !test->AttackActive()) ||
                                  (playerTest && !playerTest->Body().IsAttackColliderActive());
            const auto color = inactive ? IM_COL32(255, 112, 86, 100) : AttackColor;
            guides.Box(ColliderBounds(meshBounds, c.scale, c.attack), color);
        }
    }

    void OpenControls()
    {
        controls = app.GetImGuiSystem()->RegisterEditorPanel("ToyKit Character Designer",
            [this] { DrawControls(); }, [this] { controls.reset(); });
    }

    static float PanelWidth(float width)
    {
        return std::min(480.f, width * .46f);
    }

    void GameSelector()
    {
        bool confirm = false;
        if (ImGui::BeginCombo("Game", Utf8(project.game.filename()).c_str()))
        {
            if (ImGui::IsWindowAppearing()) games = FindGames();
            for (const auto& game : games)
            {
                const bool current = game.filename() == project.game.filename();
                if (!ImGui::Selectable(Utf8(game.filename()).c_str(), current) || current) continue;
                if (skin->GetMesh() && savedJson != toy::kit::character::CharacterJson(character))
                {
                    selectedGame = game;
                    confirm = true;
                }
                else nextGame = game;
            }
            ImGui::EndCombo();
        }
        if (confirm) ImGui::OpenPopup("Change game");
        if (ImGui::BeginPopupModal("Change game", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted("ゲームを切り替えると未保存の変更は破棄されます。");
            if (ImGui::Button("続ける")) { nextGame = selectedGame; ImGui::CloseCurrentPopup(); }
            ImGui::SameLine();
            if (ImGui::Button("キャンセル")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    void DrawControls()
    {
        // 別ウィンドウでは共通エディタがツールバー下の描画領域を指定する。
        if (!app.GetImGuiSystem()->HasEditorWindow())
        {
            const auto size = ImGui::GetIO().DisplaySize;
            const float w = PanelWidth(size.x);
            ImGui::SetNextWindowPos({size.x - w, 0});
            ImGui::SetNextWindowSize({w, size.y});
        }
        constexpr auto flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
        if (ImGui::Begin("Character Designer controls", nullptr, flags))
        {
            if (test || playerTest)
            {
                TestControls();
                ImGui::End();
                return;
            }
            if (!selection.valid()) GameSelector();
            if (!Files()) { ImGui::End(); return; }
            using toy::kit::character::CharacterRole;
            const bool canTest = character.role != CharacterRole::None;
            if (IsPlayer())
            {
                int mode = static_cast<int>(playerMode);
                const char* modes[] = {"Free", "Dummy", "Enemy"};
                if (ImGui::Combo("Player test", &mode, modes, IM_ARRAYSIZE(modes)))
                    playerMode = static_cast<PlayerTestMode>(mode);
            }
            ImGui::BeginDisabled(!skin->GetMesh() || !canTest);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * .46f);
            ImGui::BeginDisabled(IsPlayer() && playerMode == PlayerTestMode::Free);
            const auto targetLabel = targetFile.empty() ? std::string("Current") : Utf8(targetFile.stem());
            if (ImGui::BeginCombo("テスト相手", targetLabel.c_str()))
            {
                if (ImGui::Selectable("Current", targetFile.empty())) targetFile.clear();
                for (const auto& entry : entries)
                    if (ImGui::Selectable(entry.label.c_str(), entry.file == targetFile)) targetFile = entry.file;
                ImGui::EndCombo();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Test Character"))
            {
                StartTest();
                ImGui::EndDisabled();
                ImGui::End();
                return;
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", IsPlayer() ? "ToyKit 標準のプレイヤー操作を試します。" : "Parameters の標準行動を試します。");
            ImGui::EndDisabled();
            if (!canTest) ImGui::TextWrapped("動作テストには Character で Role を選んでください。");
            if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
            else if (!status.empty()) ImGui::TextWrapped("%s", status.c_str());
            if (skin->GetMesh() && !ValidId(character.id))
                ImGui::TextWrapped("ID は半角英字で始め、半角英数字と _ のみを使ってください。_ は連続して使えません。");
            ImGui::SeparatorText(character.id.empty() ? "Character" : character.id.c_str());
            GuideControls();
            if (ImGui::BeginTabBar("Settings", ImGuiTabBarFlags_FittingPolicyScroll))
            {
                auto tab = [&](const char* title, auto method)
                {
                    if (!ImGui::BeginTabItem(title)) return;
                    if (ImGui::BeginChild(title, {0, 0}) && (skin->GetMesh() || method == &Workspace::Inspector))
                        (this->*method)();
                    ImGui::EndChild();
                    ImGui::EndTabItem();
                };
                tab("Character", &Workspace::Inspector);
                tab("Appearance", &Workspace::Appearance);
                tab("Animation", &Workspace::Animations);
                tab("Collider", &Workspace::Colliders);
                tab("Sensor", &Workspace::Sensor);
                tab("Parameters", &Workspace::Parameters);
                tab("JSON", &Workspace::Json);
                tab("C++", &Workspace::Cpp);
                ImGui::EndTabBar();
            }
        }
        ImGui::End();
    }

    void Viewport(const ImVec2& size, float width)
    {
        const auto& io = ImGui::GetIO();
        const auto& c = character;
        skin->SetLocalScale(c.scale);
        skin->SetYawOffset(Math::ToRadians(c.yaw));
        // 統合表示は投影中心だけを左へ移す。ガイドも同じ投影行列を使う。
        auto projection = app.GetRenderer()->GetProjectionMatrix();
        projection.mat[2][0] = -width / size.x;
        app.GetRenderer()->SetProjectionMatrix(projection);
        if (playerTest)
        {
            // カメラのビューは Character 側で更新する。編集用の視点で上書きしない。
            const auto view = app.GetRenderer()->GetViewMatrix();
            Guides world{view, projection, size, ImGui::GetWindowDrawList()};
            if (showGrid) world.Grid(48);
            if (showAxes) world.Axes();
            Guides local{playerTest->Body().GetWorldTransform() * view, projection, size, world.draw};
            DrawGuides(local, false);
            return;
        }
        if (test)
        {
            TestViewport(size, width, projection);
            return;
        }
        Matrix4 view;
        if (top)
        {
            ImGui::TextUnformatted("上面図（前方は +Z 方向）");
            // サイドパネルを除いた表示領域に、全方位の近距離判定も含めて収める。
            const float r = NearRadius(c);
            const float extent = std::max(r, c.sight * std::sin(Math::ToRadians(c.fov * .5f)));
            const float dx = extent * projection.mat[0][0] * size.x / (size.x - width);
            const float dy = (c.sight + r) * .5f * projection.mat[1][1];
            const Vector3 target(0, 0, (c.sight - r) * .5f);
            const float above = std::max(meshBounds.max.y * c.scale + 2, 1.2f * std::max(dx, dy));
            view = Matrix4::CreateLookAt(target + Vector3(0, above, 0), target, Vector3::UnitZ);
        }
        else
        {
            ImGui::TextUnformatted("ドラッグで回転 / ホイールでズーム");
            const auto area = ImGui::GetContentRegionAvail();
            ImGui::InvisibleButton("Orbit", {std::max(area.x, 1.f), std::max(area.y, 1.f)});
            if (ImGui::IsItemActive()) angle += io.MouseDelta.x * .01f;
            if (ImGui::IsItemHovered()) distance = std::clamp(distance - io.MouseWheel, 2.f, 30.f);
            const Vector3 at(0, height, 0);
            const Vector3 eye = at + Vector3(std::sin(angle) * distance, 0.5f, std::cos(angle) * distance);
            view = Matrix4::CreateLookAt(eye, at, Vector3::UnitY);
        }
        app.GetRenderer()->SetViewMatrix(view);
        if (!skin->GetMesh()) return;
        Guides guides{view, projection, size, ImGui::GetWindowDrawList()};
        if (showGrid) guides.Grid(top ? c.sight : distance);
        if (showAxes) guides.Axes();
        DrawGuides(guides, top);
    }

    void Draw()
    {
        const auto size = ImGui::GetIO().DisplaySize;
        if (size.x <= 0 || size.y <= 0) return;
        const float width = controls && !app.GetImGuiSystem()->HasEditorWindow() ? PanelWidth(size.x) : 0;
        constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground;
        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize({size.x - width, size.y});
        if (ImGui::Begin("Viewport", nullptr, flags))
        {
            if (!controls && ImGui::Button("Controls")) OpenControls();
            Viewport(size, width);
        }
        ImGui::End();
    }
};

CharacterDesigner::CharacterDesigner() = default;

CharacterDesigner::~CharacterDesigner() = default;

void CharacterDesigner::Open(const fs::path& game)
{
    const Project project{game};
    std::error_code ec;
    if (!project.Paths().EnsureDirectories(ec))
    {
        mGameList->error = "Studio フォルダを準備できません。 " + ec.message();
        ShowGameList();
        return;
    }
    mGameList->error.clear();
    GetAssetManager()->SetAssetsPath(Utf8(project.Assets()) + "/");
    mWorkspace = std::make_unique<Workspace>(*this, project);
}

void CharacterDesigner::ShowGameList()
{
    mGameList->panel = GetImGuiSystem()->RegisterPanel([this]
    {
        ImGui::SetNextWindowPos({24, 24}, ImGuiCond_Appearing);
        if (ImGui::Begin("Select game", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            if (!mGameList->error.empty()) ImGui::TextWrapped("%s", mGameList->error.c_str());
            if (mGameList->games.empty())
                ImGui::TextUnformatted("Game/<ゲーム名>/Assets/Studio を作成して Refresh を押してください。");
            for (const auto& game : mGameList->games)
                if (ImGui::Button(Utf8(game.filename()).c_str(), {240, 0})) mGameList->selected = game;
            if (ImGui::Button("Refresh")) mGameList->games = FindGames();
        }
        ImGui::End();
    });
}

void CharacterDesigner::InitGame()
{
    // ゲーム側にフォント設定がなくてもランチャーと同じ日本語フォントを使う。
    const auto font = fs::path(GetSysAssetManager()->GetAssetsPath()) / "rounded-mplus-1c-bold.ttf";
    if (fs::is_regular_file(font)) GetImGuiSystem()->SetPanelFallbackFont(Utf8(font));
    GetRenderer()->SetClearColor(Vector3(0.085f, 0.105f, 0.14f));
    auto lights = GetRenderer()->GetLightingManager();
    lights->SetAmbientColor(Vector3(0.55f, 0.56f, 0.6f));
    lights->SetDirectionalLight({
        .Position = Vector3{-4, 8, 5},
        .DiffuseColor = Vector3{0.65f, 0.62f, 0.58f},
        .SpecColor = Vector3{0.18f, 0.18f, 0.18f},
    });
    // テスト中もゲームと同じ接地・重力処理を通すための水平な床。
    const Vector3 a(-60, 0, -60), b(-60, 0, 60), c(60, 0, 60), d(60, 0, -60);
    GetPhysWorld()->SetGroundPolygons({{a, b, c}, {a, c, d}});
    mGameList = std::make_unique<GameList>();
    mGameList->games = FindGames();
    // 1つだけならすぐに開く。
    if (mGameList->games.size() == 1) Open(mGameList->games.front());
    else ShowGameList();
}

void CharacterDesigner::ProcessInput(const toy::InputState& input)
{
    if (!mWorkspace || !mWorkspace->playerTest) return;
    if (SDL_GetKeyboardFocus() != GetSDLWindow() || GetImGuiSystem()->WantsKeyboard()) return;
    mWorkspace->playerTest->ProcessInput(input);
}

void CharacterDesigner::UpdateGame(float deltaTime)
{
    // パネルの登録を変えるので、選択の反映は描画の外で行う。
    if (!mGameList->selected.empty())
    {
        const auto game = mGameList->selected;
        mGameList->selected.clear();
        mGameList->panel = {};
        Open(game);
    }
    else if (mWorkspace && !mWorkspace->nextGame.empty())
    {
        const auto game = mWorkspace->nextGame;
        GetRenderer()->WaitIdle();
        mWorkspace->skin->GetOwner()->DestroyActor();
        mWorkspace->appearance.RemoveActors();
        mWorkspace.reset();
        GetAssetManager()->UnloadData();
        Open(game);
    }
    if (!mWorkspace) return;
    mWorkspace->appearance.Update(mWorkspace->character, !mWorkspace->test && !mWorkspace->playerTest && mWorkspace->skin->GetMesh());
    if (mWorkspace->test) mWorkspace->test->Update(deltaTime);
    if (mWorkspace->playerTest) mWorkspace->playerTest->Update(deltaTime);
}

void CharacterDesigner::ShutdownGame()
{
    mGameList.reset();
    mWorkspace.reset();
}

} // namespace character_designer
