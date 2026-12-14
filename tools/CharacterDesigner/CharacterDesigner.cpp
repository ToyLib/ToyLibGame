#include "Entry.h"
#include "Project.h"
#include "BehaviorTest.h"
#include "AppearancePanel.h"
#include "Physics/PhysWorld.h"
#include "Guides.h"
#include "ToyLib.h"
#include "Render/LightingManager.h"
#include "Engine/Debug/ImGuiSystem.h"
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

struct CharacterDesigner::Chooser
{
    std::future<std::string> selection;
    Project candidate;
    bool ready = false;
    std::string error;
    toy::ImGuiSystem::PanelHandle panel;

    // ゲームが未指定なら先に選び、次に JSON の作業フォルダを選ぶ。
    void Choose(const fs::path& game = {})
    {
        candidate = {game, {}};
        error.clear();
        auto reply = std::make_unique<std::promise<std::string>>();
        selection = reply->get_future();
        const auto props = SDL_CreateProperties();
        SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, game.empty()
            ? "Assets を含むゲームフォルダを選択" : "キャラクター JSON の作業フォルダを選択");
        if (!game.empty())
            SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_LOCATION_STRING, Utf8(game).c_str());
        SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFOLDER, Selected, reply.release(), props);
        SDL_DestroyProperties(props);
    }

    void Poll()
    {
        if (!selection.valid() || selection.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        try
        {
            const auto path = selection.get();
            if (path.empty()) return;
            fs::path folder = std::u8string(path.begin(), path.end());
            if (folder.filename().empty()) folder = folder.parent_path();
            if (candidate.game.empty())
            {
                if (Project{folder, {}}.HasGame()) Choose(folder);
                else error = "Assets があるゲームフォルダを選択してください。";
                return;
            }
            candidate.work = folder;
            ready = candidate.Ready();
            if (!ready) error = "ゲームと作業フォルダを確認してください。";
        }
        catch (const std::exception& e) { error = e.what(); }
    }
};

struct CharacterDesigner::Workspace
{
    CharacterDesigner& app;
    const Project project;
    bool changeGame = false;
    toy::SkeletalMeshComponent* skin;
    toy::ImGuiSystem::PanelHandle panel;
    toy::ImGuiSystem::PanelHandle controls;
    Character defaults; // 開いた定義、またはモデルを選び直した直後の値。
    bool showGrid = true;
    bool showAxes = true;
    Character character;
    AppearancePanel appearance{app};
    std::unique_ptr<BehaviorTest> test;
    Vector3 targetPosition{0, 0, 8};
    // Test AI で試す動き方。キャラクターJSONには保存しない。
    toy::kit::character::EnemyBehavior testEnemy{toy::kit::character::Routine::Wander,
                                                 toy::kit::character::CombatTrigger::OnSight};
    toy::kit::character::Routine testNPC = toy::kit::character::Routine::Flee;
    bool testTop = true;
    float testRadius = 18;
    toy::Cube meshBounds;
    bool showBody = true;
    bool showAttack = false;
    bool showSensor = false;
    bool top = false;
    std::vector<CharacterEntry> entries;
    fs::path opened, pending, targetFile;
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

    void Load(const Character& next)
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
        clip = character.motions.idle;
        skin->GetAnimPlayer()->Play(clip, true);
        rate = 1;
    }

    void ColliderEditor(const char* label, Collider& collider, const Collider& defaults)
    {
        if (!ImGui::TreeNode(label)) return;
        ImGui::DragFloat3("Offset", collider.offset.data(), .01f, -20, 20, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::DragFloat3("Scale", collider.scale.data(), .01f, .01f, 10, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        if (ImGui::SmallButton("Reset collider")) collider = defaults;
        ImGui::TreePop();
    }

    void ChooseModel(bool create)
    {
        newModel = create;
        auto reply = std::make_unique<std::promise<std::string>>();
        selection = reply->get_future();
        static constexpr SDL_DialogFileFilter filter{"Animated model", "gltf;glb;fbx;dae"};
        SDL_ShowOpenFileDialog(Selected, reply.release(), nullptr, &filter, 1, app.GetAssetManager()->GetAssetsPath().c_str(), false);
    }

    void Refresh()
    {
        try
        {
            entries = ListCharacters(project.work);
            if (std::none_of(entries.begin(), entries.end(), [&](const auto& e) { return e.file == targetFile; }))
                targetFile.clear();
        }
        catch (const std::exception& e) { error = e.what(); }
    }

    Character Read(const fs::path& file)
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
        auto next = newModel ? Character{} : character;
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
            if (index < 0 && binding.AppliesTo(next.hasCombat))
                missing += std::string(" ") + binding.label;
            next.motions.*binding.member = std::max(index, 0);
        }
        if (newModel && ValidId(next.id) && fs::exists(project.work / (next.id + ".json")))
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
        if (pending.empty()) ChooseModel(true);
        else OpenCharacter(pending);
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
        ImGui::SetNextItemWidth(-1);
        const auto label = opened.empty() ? std::string("New character") : Utf8(opened.stem());
        if (ImGui::BeginCombo("##characters", label.c_str()))
        {
            for (const auto& entry : entries)
                if (ImGui::Selectable(entry.label.c_str(), opened == entry.file))
                {
                    pending = entry.file;
                    change = true;
                }
            ImGui::EndCombo();
        }
        if (ImGui::Button("New")) { pending.clear(); change = true; }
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
            if (saveAs) ImGui::InputText("ID", &saveId);
            ImGui::PushTextWrapPos(400);
            ImGui::TextUnformatted(Utf8(project.work).c_str());
            ImGui::PopTextWrapPos();
            const bool valid = ValidId(saveId);
            const auto file = project.work / (valid ? saveId + ".json" : "");
            std::error_code ec;
            const bool exists = valid && fs::exists(file, ec);
            if (!valid) ImGui::TextUnformatted("半角英字で始まる有効な ID を入力してください。");
            else ImGui::Text("%s.json を保存します。", saveId.c_str());
            if (ec) ImGui::TextUnformatted("保存先を確認できません。");
            else if (saveAs && exists) ImGui::TextUnformatted("既存の ID です。別の ID を指定してください。");
            else if (exists) ImGui::TextUnformatted("上書き前に元のファイルをバックアップします。");
            ImGui::BeginDisabled(!valid || bool(ec) || (saveAs && exists));
            if (ImGui::Button(exists && !saveAs ? "Overwrite" : "Save"))
            {
                try
                {
                    auto copy = character;
                    copy.id = saveId;
                    toy::kit::character::SaveCharacter(project.work, copy, exists);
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
        if (!skin->GetMesh())
        {
            ImGui::TextWrapped("New で Assets 内のアニメーション付きモデルを選択してください。");
            return;
        }
        ImGui::TextWrapped("モデル変更時は名前と能力値を維持し、クリップを名前で照合します。");
        ImGui::InputText("ID", &c.id);
        ImGui::InputText("Name", &c.name);
        ImGui::Checkbox("Combat stats", &c.hasCombat);
        ImGui::SliderFloat("Scale", &c.scale, 0.1f, 6, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Yaw", &c.yaw, -180, 180, "%.0f", ImGuiSliderFlags_AlwaysClamp);
    }

    void Appearance() { appearance.Draw(character); }

    void Colliders()
    {
        auto& c = character;
        ImGui::SeparatorText("Collider   /   X Y Z");
        if (!skin->GetMesh()) return;
        ColliderEditor("Body", c.body, defaults.body);
        if (c.hasCombat) ColliderEditor("Attack", c.attack, defaults.attack);
    }

    void Sensor()
    {
        auto& c = character;
        ImGui::SeparatorText("Vision");
        ImGui::SliderFloat("FOV", &c.fov, 1, 180, "%.0f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Distance", &c.sight, 1, 50, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Near distance", &c.nearDistance, 0, 50, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::TextWrapped("黄色の円は全方向の検知範囲です。半径は最大でも Distance までです。");
        ImGui::Checkbox("Require LOS", &c.requireLOS);
        ImGui::TextWrapped("オンにすると、近距離でも壁や地面に遮られた相手を検知しません。ガイドは遮蔽物を考慮しません。");
    }

    void Parameters()
    {
        using namespace toy::kit::character;
        auto& c = character;
        auto& b = c.behavior;
        constexpr auto clamp = ImGuiSliderFlags_AlwaysClamp;
        ImGui::TextWrapped("ここで調整した数値は JSON に保存されます。行動は Test AI で試せます。ゲームで使う行動はコードで指定します。");
        if (ImGui::Button("Reset AI parameters")) b = defaults.behavior;
        if (c.hasCombat)
            ImGui::SliderInt("HP", &c.hp, 1, 500, "%d", clamp);
        ImGui::SliderFloat("Wander radius", &b.wander, .01f, 25, "%.2f", clamp);

        auto slider = [](auto& desc, const auto& p)
        {
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * .52f);
            return ImGui::SliderFloat(p.label, &(desc.*p.member), p.min, p.max, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        };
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
        ImGui::SeparatorText("Combat");
        ImGui::SliderInt("Damage", &c.damage, 1, 100, "%d", clamp);
        ImGui::SliderFloat("Disengage", &b.disengage, 1, 100, "%.1f", clamp);
        if (b.disengage <= b.personality.attackRange)
            ImGui::TextWrapped("戦闘をやめる距離（Disengage）が攻撃開始距離以下です。");
        ImGui::TextWrapped("確率と HP のしきい値は 0～1 で指定します。Attack range は攻撃を始める距離です。当たり判定は Collider で調整します。");
        ImGui::PushID("combat");
        for (const auto& p : CombatParameters) slider(b.personality, p);
        ImGui::PopID();
    }

    void Json()
    {
        if (!ValidId(character.id))
        {
            ImGui::TextWrapped("Character タブで有効な ID を入力してください。");
            return;
        }
        auto json = CharacterJson(character);
        if (ImGui::Button("Copy to clipboard"))
            copyStatus = SDL_SetClipboardText(json.c_str()) ? "JSON をコピーしました。" : SDL_GetError();
        ImGui::SameLine();
        ImGui::TextUnformatted(copyStatus.c_str());
        ImGui::InputTextMultiline("##json", &json, {-1, -1}, ImGuiInputTextFlags_ReadOnly);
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
        if (character.hasCombat)
        {
            ImGui::SameLine();
            toggle("Attack", showAttack, AttackColor);
        }
        ImGui::SameLine();
        toggle("Sensor", showSensor, VisionColor);
        if (!test)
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
        if (!test && ImGui::TreeNode("Camera"))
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
            character.motions = defaults.motions;
            preview(character.motions.idle, false);
        }
        if (!ImGui::BeginTable("Motion clips", 3, ImGuiTableFlags_RowBg)) return;
        ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthFixed, 112);
        ImGui::TableSetupColumn("Clip", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Preview", ImGuiTableColumnFlags_WidthFixed, 58);
        ImGui::TableHeadersRow();
        for (const auto& binding : toy::kit::character::MotionBindings)
        {
            if (!binding.AppliesTo(character.hasCombat)) continue;
            int& index = character.motions.*binding.member;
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
        }
        ImGui::EndTable();
    }

    void StartTest()
    {
        if (!skin->GetMesh()) return;
        Character target;
        try { target = targetFile.empty() ? character : Read(targetFile); }
        catch (const std::exception& e) { error = e.what(); return; }
        const auto mesh = app.GetAssetManager()->GetMesh(target.model);
        if (!mesh || size_t(target.motions.idle) >= mesh->GetAnimationClips().size())
        {
            error = "テスト用のターゲットを読み込めませんでした。";
            return;
        }
        app.GetRenderer()->WaitIdle();
        test.reset();
        const auto behavior = character.hasCombat ? testEnemy
            : toy::kit::character::EnemyBehavior{testNPC, toy::kit::character::CombatTrigger::None};
        test = std::make_unique<BehaviorTest>(app, character, behavior, targetPosition, target);
        skin->SetVisible(false);
    }

    void StopTest()
    {
        app.GetRenderer()->WaitIdle();
        test.reset();
        skin->SetVisible(true);
    }

    // 試す動き方を選ぶ。変更したら true。
    bool TestBehaviorControls()
    {
        using namespace toy::kit::character;
        auto& routine = character.hasCombat ? testEnemy.routine : testNPC;
        bool changed = false;
        ImGui::SeparatorText("Behavior Preview");
        ImGui::TextWrapped("ここで選んだ行動はテスト専用です。JSON には保存されません。");
        if (ImGui::BeginCombo("Routine", RoutineNames[static_cast<int>(routine)]))
        {
            for (auto value : {Routine::Idle, Routine::Wander, Routine::Flee})
            {
                if (!character.hasCombat && value == Routine::Wander) continue;
                if (ImGui::Selectable(RoutineNames[static_cast<int>(value)], routine == value))
                {
                    changed = routine != value;
                    routine = value;
                }
            }
            ImGui::EndCombo();
        }
        if (!character.hasCombat) return changed;
        if (ImGui::BeginCombo("Start combat", TriggerNames[static_cast<int>(testEnemy.trigger)]))
        {
            for (auto value : {CombatTrigger::None, CombatTrigger::OnSight, CombatTrigger::OnDamage})
                if (ImGui::Selectable(TriggerNames[static_cast<int>(value)], testEnemy.trigger == value))
                {
                    changed = changed || testEnemy.trigger != value;
                    testEnemy.trigger = value;
                }
            ImGui::EndCombo();
        }
        if (testEnemy.routine == Routine::Flee && testEnemy.trigger == CombatTrigger::OnSight)
            ImGui::TextWrapped("OnSight では逃走より戦闘を優先します。ダメージを受けるまで逃げる場合は OnDamage を選びます。");
        return changed;
    }

    void TestControls()
    {
        if (ImGui::Button("Stop test")) { StopTest(); return; }
        ImGui::SameLine();
        if (ImGui::Button("Restart")) StartTest();
        ImGui::SameLine();
        ImGui::Checkbox("Top view", &testTop);
        // 選び直した動き方は、最初の状態から確認できるように生成し直す。
        if (TestBehaviorControls()) StartTest();
        if (!test) return;
        ImGui::SeparatorText("Target");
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
        if (character.hasCombat && showAttack)
            ImGui::TextWrapped("円は攻撃を始める距離（%.2f）を示します。箱は攻撃の当たり判定で、有効な間は明るくなります。",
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
        if (showAttack && c.hasCombat)
        {
            if (test) guides.Range(c.behavior.personality.attackRange);
            const auto color = test && !test->AttackActive() ? IM_COL32(255, 112, 86, 100) : AttackColor;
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
            ImGui::Text("Game: %s", Utf8(project.game.filename()).c_str());
            ImGui::TextWrapped("作業フォルダ  %s", Utf8(project.work).c_str());
            ImGui::Separator();
            if (test)
            {
                TestControls();
                ImGui::End();
                return;
            }
            auto& chooser = *app.mChooser;
            if (!chooser.error.empty()) ImGui::TextWrapped("%s", chooser.error.c_str());
            if (chooser.selection.valid()) { ImGui::End(); return; }
            auto choose = [&] { chooser.Choose(changeGame ? fs::path{} : project.game); };
            if (!selection.valid())
            {
                const bool game = ImGui::Button("ゲームフォルダを変更...");
                const bool work = ImGui::Button("作業フォルダを変更...");
                if (game || work)
                {
                    changeGame = game;
                    if (skin->GetMesh() && savedJson != toy::kit::character::CharacterJson(character))
                        ImGui::OpenPopup("Change folder");
                    else choose();
                }
            }
            if (ImGui::BeginPopupModal("Change folder", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            {
                ImGui::TextUnformatted("フォルダを切り替えると未保存の変更は破棄されます。");
                if (ImGui::Button("続ける")) { ImGui::CloseCurrentPopup(); choose(); }
                ImGui::SameLine();
                if (ImGui::Button("キャンセル")) ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            if (!Files()) { ImGui::End(); return; }
            ImGui::BeginDisabled(!skin->GetMesh());
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * .46f);
            const auto targetLabel = targetFile.empty() ? std::string("Current") : Utf8(targetFile.stem());
            if (ImGui::BeginCombo("Target", targetLabel.c_str()))
            {
                if (ImGui::Selectable("Current", targetFile.empty())) targetFile.clear();
                for (const auto& entry : entries)
                    if (ImGui::Selectable(entry.label.c_str(), entry.file == targetFile)) targetFile = entry.file;
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if (ImGui::Button("Test AI"))
            {
                StartTest();
                ImGui::EndDisabled();
                ImGui::End();
                return;
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("標準の行動を試します。行動の選択は保存されません。");
            ImGui::EndDisabled();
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

void CharacterDesigner::Open()
{
    const auto& project = mChooser->candidate;
    GetAssetManager()->SetAssetsPath(Utf8(project.Assets()) + "/");
    mWorkspace = std::make_unique<Workspace>(*this, project);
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
    mChooser = std::make_unique<Chooser>();
    const auto last = LastProject();
    if (last.Ready())
    {
        mChooser->candidate = last;
        Open();
        return;
    }
    mChooser->Choose(last.HasGame() ? last.game : fs::path{});
    mChooser->panel = GetImGuiSystem()->RegisterPanel([this]
    {
        ImGui::SetNextWindowPos({24, 24}, ImGuiCond_Appearing);
        if (ImGui::Begin("Select game", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted("ゲームフォルダ（Assets を含む）と JSON の作業フォルダを順に選択してください。");
            if (!mChooser->error.empty()) ImGui::TextUnformatted(mChooser->error.c_str());
            if (!mChooser->selection.valid())
            {
                const auto game = mChooser->candidate.game;
                if (!game.empty())
                {
                    ImGui::Text("Game: %s", Utf8(game).c_str());
                    if (ImGui::Button("作業フォルダを選択...")) mChooser->Choose(game);
                }
                if (ImGui::Button("ゲームフォルダを選択...")) mChooser->Choose();
            }
        }
        ImGui::End();
    });
}

void CharacterDesigner::UpdateGame(float deltaTime)
{
    // パネルの登録を変えるので、選択の反映は描画の外で行う。
    mChooser->Poll();
    if (mChooser->ready)
    {
        if (mWorkspace)
        {
            GetRenderer()->WaitIdle();
            mWorkspace->skin->GetOwner()->DestroyActor();
            mWorkspace->appearance.RemoveActors();
            mWorkspace.reset();
            GetAssetManager()->UnloadData();
        }
        if (!RememberProject(mChooser->candidate))
            mChooser->error = "フォルダの設定を保存できませんでした。";
        mChooser->ready = false;
        mChooser->panel = {};
        Open();
    }
    if (!mWorkspace) return;
    mWorkspace->appearance.Update(mWorkspace->character, !mWorkspace->test && mWorkspace->skin->GetMesh());
    if (mWorkspace->test) mWorkspace->test->Update(deltaTime);
}

void CharacterDesigner::ShutdownGame()
{
    mChooser.reset();
    mWorkspace.reset();
}

} // namespace character_designer
