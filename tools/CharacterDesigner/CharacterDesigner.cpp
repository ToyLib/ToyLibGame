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
#include <map>
#include <set>
#include <vector>

namespace character_designer {
namespace fs = std::filesystem;

struct CharacterDesigner::Workspace
{
    CharacterDesigner& app;
    const Project& project = CurrentProject();
    toy::SkeletalMeshComponent* skin;
    toy::ImGuiSystem::PanelHandle panel;
    toy::ImGuiSystem::PanelHandle controls;
    // クリップ名を番号に直した初期値。モデルを読む時点で解決する。
    toy::kit::character::CharacterPresets presets = project.presets;
    std::set<std::string> resolved;
    std::map<std::string, std::string> missingClips;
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
    std::vector<std::string> models;
    std::string error;
    std::string status;
    std::future<std::string> selection;
    bool choosingFolder = false;
    fs::path directory;
    int clip = 0;
    float rate = 1;
    float angle = 0;
    float height = 1.6f;
    float distance = 8;
    std::string copyStatus;

    explicit Workspace(CharacterDesigner& owner) : app(owner)
    {
        skin = app.CreateActor<toy::Actor>()->CreateComponent<toy::SkeletalMeshComponent>();
        const fs::path root = app.GetAssetManager()->GetAssetsPath();
        std::error_code ec;
        const auto font = root / project.panelFont;
        if (fs::is_regular_file(font, ec)) app.GetImGuiSystem()->SetPanelFallbackFont(font.string());
        for (const auto& [path, preset] : presets) models.push_back(path);
        if (!models.empty())
            Load(project.presets.contains(project.initialModel) ? project.initialModel : models.front());
        else if (!project.error.empty()) error = project.error;
        else error = project.assets.empty() ? "No Game/*/Assets/studio.json found." : "No character models found.";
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

    const Character& Defaults(const std::string& model)
    {
        auto& preset = presets.at(model);
        const auto wanted = project.motionNames.find(model);
        if (wanted == project.motionNames.end() || !resolved.insert(model).second) return preset;
        const auto clips = ClipNames(model);
        for (const auto& binding : toy::kit::character::MotionBindings)
        {
            if (!binding.AppliesTo(preset.hasCombat)) continue;
            const auto name = wanted->second.find(binding.key);
            if (name == wanted->second.end()) continue;
            const int index = FindClip(clips, name->second);
            preset.motions.*binding.member = std::max(index, 0);
            if (index < 0) missingClips[model] += std::string(" ") + binding.label + "=" + name->second;
        }
        return preset;
    }

    void Load(const std::string& path, const Character* saved = nullptr)
    {
        auto mesh = app.GetAssetManager()->GetMesh(path);
        if (!mesh || mesh->GetAnimationClips().empty())
        {
            error = "キャラクターを読み込めませんでした。 " + path;
            return;
        }
        const auto next = saved ? *saved : Defaults(path);
        if (!ValidMotions(next, mesh->GetAnimationClips().size()))
        {
            error = "割り当てたクリップが見つかりません。 " + path;
            return;
        }
        error.clear();
        status.clear();
        if (!next.appearance.rootBone.empty())
        {
            mesh->SetCancelRootTranslation(true);
            mesh->SetCancelNodeName(next.appearance.rootBone);
        }

        app.GetRenderer()->WaitIdle();
        character = next;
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

    static std::string Utf8(const fs::path& path)
    {
        const auto text = path.u8string();
        return {reinterpret_cast<const char*>(text.data()), text.size()};
    }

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

    void Choose(bool folder)
    {
        choosingFolder = folder;
        auto reply = std::make_unique<std::promise<std::string>>();
        selection = reply->get_future();
        const auto start = Utf8(directory);
        const char* location = start.empty() ? nullptr : start.c_str();
        static constexpr SDL_DialogFileFilter filter{"Character JSON", "json"};
        if (folder)
            SDL_ShowOpenFolderDialog(Selected, reply.release(), nullptr, location, false);
        else
            SDL_ShowOpenFileDialog(Selected, reply.release(), nullptr, &filter, 1, location, false);
    }

    void OpenCharacter(const fs::path& file)
    {
        // 旧形式のJSONはモデルの初期値で補うので、先にクリップ名を解決しておく。
        std::ifstream input(file);
        const auto data = nlohmann::json::parse(input, nullptr, false);
        if (data.is_object() && data.contains("model") && data["model"].is_string() &&
            presets.contains(data["model"].get<std::string>()))
            Defaults(data["model"].get<std::string>());
        auto saved = toy::kit::character::ReadCharacter(file, presets);
        if (std::find(models.begin(), models.end(), saved.model) == models.end())
            throw std::runtime_error("このモデルは使用できません。");
        Load(saved.model, &saved);
        if (error.empty()) status = "読み込みました。 " + Utf8(file);
    }

    bool Files()
    {
        if (selection.valid())
        {
            if (selection.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            {
                ImGui::TextDisabled("ファイル選択画面での操作を待っています。");
                return false;
            }
            try
            {
                const auto path = selection.get();
                if (!path.empty())
                {
                    const fs::path chosen = std::u8string(
                        reinterpret_cast<const char8_t*>(path.data()), path.size());
                    directory = choosingFolder ? chosen : chosen.parent_path();
                    if (choosingFolder) ImGui::OpenPopup("Save character");
                    else OpenCharacter(chosen);
                }
            }
            catch (const std::exception& e) { error = e.what(); }
        }
        if (ImGui::Button("Load JSON")) Choose(false);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("ファイルを開くと、編集中の内容が置き換わります。");
        ImGui::SameLine();
        ImGui::BeginDisabled(!skin->GetMesh() || !ValidId(character.id));
        if (ImGui::Button("Save JSON")) Choose(true);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s.json の保存先フォルダを選択します。", character.id.c_str());
        if (selection.valid()) return false;

        if (ImGui::BeginPopupModal("Save character", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            try
            {
                const auto file = directory / (character.id + ".json");
                const bool exists = fs::exists(file);
                ImGui::Text("%s.json を保存します。", character.id.c_str());
                ImGui::TextWrapped("%s", Utf8(directory).c_str());
                if (exists) ImGui::TextUnformatted("上書き前に元のファイルをバックアップします。");
                if (ImGui::Button(exists ? "Overwrite" : "Save"))
                {
                    toy::kit::character::SaveCharacter(directory, character, exists);
                    error.clear();
                    status = "保存しました。 " + Utf8(file);
                    ImGui::CloseCurrentPopup();
                }
            }
            catch (const std::exception& e) { error = e.what(); ImGui::CloseCurrentPopup(); }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        return true;
    }

    void Inspector()
    {
        auto& c = character;
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##model", c.model.c_str()))
        {
            for (const auto& path : models)
                if (ImGui::Selectable(path.c_str(), path == c.model)) Load(path);
            ImGui::EndCombo();
        }
        if (!skin->GetMesh()) return;
        ImGui::TextDisabled("モデルを変更すると設定がリセットされます。");
        ImGui::Spacing();
        ImGui::InputText("ID", &c.id);
        ImGui::InputText("Name", &c.name);
        ImGui::SliderFloat("Scale", &c.scale, 0.1f, 6, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Yaw", &c.yaw, -180, 180, "%.0f", ImGuiSliderFlags_AlwaysClamp);
    }

    void Appearance() { appearance.Draw(character); }

    void Colliders()
    {
        auto& c = character;
        ImGui::SeparatorText("Collider   /   X Y Z");
        if (!skin->GetMesh()) return;
        const auto& defaults = Defaults(c.model);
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

    void Behavior()
    {
        using namespace toy::kit::character;
        auto& c = character;
        auto& b = c.behavior;
        constexpr auto clamp = ImGuiSliderFlags_AlwaysClamp;
        if (ImGui::Button("Reset behavior")) b = Defaults(c.model).behavior;
        ImGui::TextWrapped("ここは標準の行動で使う数値です。どの行動をするかはゲームのコードで指定します。Test AI では行動を選んで試せます。");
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
            character.motions = Defaults(character.model).motions;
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
        const auto mesh = project.target.model.empty() ? nullptr :
            app.GetAssetManager()->GetMesh(project.target.model, project.target.isRightHanded);
        const int idle = !mesh ? -1 : project.targetIdleName.empty() ? project.targetIdle
            : FindClip(ClipNames(project.target.model), project.targetIdleName);
        if (idle < 0 || size_t(idle) >= mesh->GetAnimationClips().size())
        {
            error = "テスト用のターゲットを読み込めませんでした。";
            return;
        }
        app.GetRenderer()->WaitIdle();
        test.reset();
        const auto behavior = character.hasCombat ? testEnemy
            : toy::kit::character::EnemyBehavior{testNPC, toy::kit::character::CombatTrigger::None};
        test = std::make_unique<BehaviorTest>(app, character, behavior, targetPosition, idle);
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
        ImGui::SeparatorText("Test behavior (not saved)");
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
            if (!project.name.empty())
            {
                ImGui::Text("Game: %s", project.name.c_str());
                ImGui::Separator();
            }
            if (test)
            {
                TestControls();
                ImGui::End();
                return;
            }
            if (!Files()) { ImGui::End(); return; }
            ImGui::SameLine();
            ImGui::BeginDisabled(!skin->GetMesh());
            if (ImGui::Button("Test AI"))
            {
                StartTest();
                ImGui::EndDisabled();
                ImGui::End();
                return;
            }
            ImGui::EndDisabled();
            if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
            else if (!status.empty()) ImGui::TextWrapped("%s", status.c_str());
            if (const auto it = missingClips.find(character.model); it != missingClips.end())
                ImGui::TextWrapped("次のクリップが見つからないため、クリップ 0 を使用します。%s", it->second.c_str());
            if (!ValidId(character.id))
                ImGui::TextWrapped("ID は半角英字で始め、半角英数字と _ のみを使ってください。_ は連続して使えません。");
            ImGui::SeparatorText(character.id.c_str());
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
                tab("Behavior", &Workspace::Behavior);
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

struct CharacterDesigner::Chooser
{
    std::vector<fs::path> files;
    fs::path selected;
    toy::ImGuiSystem::PanelHandle panel;
};

CharacterDesigner::CharacterDesigner()
{
    // 1つだけならすぐに開く。複数ある場合は InitGame で選ぶ。
    const auto projects = FindProjects();
    if (projects.size() == 1) Open(projects.front());
    else if (projects.size() > 1) mChooser = std::make_unique<Chooser>(Chooser{projects, {}, {}});
}

CharacterDesigner::~CharacterDesigner() = default;

void CharacterDesigner::Open(const fs::path& projectFile)
{
    OpenProject(projectFile);
    GetAssetManager()->SetAssetsPath(CurrentProject().assets);
}

void CharacterDesigner::InitGame()
{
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
    if (!mChooser)
    {
        mWorkspace = std::make_unique<Workspace>(*this);
        return;
    }
    mChooser->panel = GetImGuiSystem()->RegisterPanel([this]
    {
        ImGui::SetNextWindowPos({24, 24}, ImGuiCond_Appearing);
        if (ImGui::Begin("Open project", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            for (const auto& file : mChooser->files)
                if (ImGui::Button(file.generic_string().c_str())) mChooser->selected = file;
        ImGui::End();
    });
}

void CharacterDesigner::UpdateGame(float deltaTime)
{
    // パネルの登録を変えるので、選択の反映は描画の外で行う。
    if (mChooser && !mChooser->selected.empty())
    {
        Open(mChooser->selected);
        mChooser.reset();
        mWorkspace = std::make_unique<Workspace>(*this);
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
