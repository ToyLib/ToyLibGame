#include "Entry.h"
#include "Factory.h"
#include "Guides.h"
#include "ToyLib.h"
#include "Render/LightingManager.h"
#include "Engine/Debug/ImGuiSystem.h"
#include "Engine/Runtime/AnimationPlayer.h"
#include "Asset/Animation/AnimationClip.h"
#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_stdlib.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <vector>

namespace studio {
namespace fs = std::filesystem;

struct Studio::Workspace
{
    Studio& app;
    toy::SkeletalMeshComponent* skin;
    toy::ImGuiSystem::PanelHandle panel;
    Character character;
    toy::Cube meshBounds;
    bool showBody = true;
    bool showAttack = false;
    bool showSensor = false;
    bool top = false;
    std::vector<std::string> models;
    std::string error;
    std::string status;
    std::vector<fs::path> files;
    int clip = 0;
    float rate = 1;
    float angle = 0;
    float height = 1.6f;
    float distance = 8;
    std::string copyStatus;

    explicit Workspace(Studio& owner) : app(owner)
    {
        skin = app.CreateActor<toy::Actor>()->CreateComponent<toy::SkeletalMeshComponent>();
        const fs::path root = app.GetAssetManager()->GetAssetsPath();
        std::error_code ec;
        const auto font = root / "Font/rounded-mplus-1c-bold.ttf";
        if (fs::is_regular_file(font, ec)) app.GetImGuiSystem()->SetPanelFallbackFont(font.string());
        for (fs::directory_iterator it(root / "Monsters/Big", ec), end; !ec && it != end; it.increment(ec))
            if (it->path().extension() == ".gltf")
                models.push_back(it->path().lexically_relative(root).generic_string());
        std::sort(models.begin(), models.end());
        models.push_back("Field/noriko.glb");
        Load("Monsters/Big/Ninja.gltf");
        panel = app.GetImGuiSystem()->RegisterPanel([this] { Draw(); });
    }

    void Load(const std::string& path, const Character* saved = nullptr)
    {
        auto mesh = app.GetAssetManager()->GetMesh(path);
        if (!mesh || mesh->GetAnimationClips().size() < 2)
        {
            error = "Cannot load character: " + path;
            return;
        }
        if (saved && saved->npc && size_t(std::max(saved->idle, saved->flee)) >= mesh->GetAnimationClips().size())
        {
            error = "Invalid NPC clip index.";
            return;
        }
        error.clear();
        status.clear();
        const auto next = saved ? *saved : onitaiji::DefaultCharacter(path);
        if (next.npc)
        {
            mesh->SetCancelRootTranslation(true);
            mesh->SetCancelNodeName("Hip");
        }

        app.GetRenderer()->WaitIdle();
        character = next;
        skin->SetMesh(mesh);
        meshBounds = toy::BoundingVolumeComponent::MeshBounds(mesh->GetVertexArray());
        clip = !next.npc && mesh->GetAnimationClips().size() > 3 ? 3 : 0;
        if (character.npc) clip = character.idle;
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

    void OpenCharacter(const fs::path& file)
    {
        auto saved = onitaiji::ReadCharacter(file);
        if (std::find(models.begin(), models.end(), saved.model) == models.end())
            throw std::runtime_error("Model is not available.");
        Load(saved.model, &saved);
        if (error.empty()) status = "Loaded " + file.filename().string();
    }

    void Files()
    {
        if (ImGui::Button("Load JSON"))
        {
            try
            {
                files = onitaiji::CharacterFiles(onitaiji::CharacterDirectory());
                ImGui::OpenPopup("Load character");
            }
            catch (const std::exception& e) { error = e.what(); }
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!skin->GetMesh() || !ValidId(character.id));
        if (ImGui::Button("Save JSON")) ImGui::OpenPopup("Save character");
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Path"))
        {
            try
            {
                auto path = onitaiji::CharacterDirectory().u8string();
                if (SDL_SetClipboardText(reinterpret_cast<const char*>(path.c_str()))) status = "Folder path copied.";
                else error = SDL_GetError();
            }
            catch (const std::exception& e) { error = e.what(); }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Copy character folder path");

        if (ImGui::BeginPopupModal("Load character", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted("Loading replaces the current edits.");
            if (files.empty()) ImGui::TextDisabled("No saved characters.");
            if (ImGui::BeginListBox("##files", {360, 200}))
            {
                for (const auto& file : files)
                    if (ImGui::Selectable(file.filename().string().c_str()))
                    {
                        try { OpenCharacter(file); }
                        catch (const std::exception& e) { error = e.what(); }
                        ImGui::CloseCurrentPopup();
                    }
                ImGui::EndListBox();
            }
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (ImGui::BeginPopupModal("Save character", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            try
            {
                const auto directory = onitaiji::CharacterDirectory();
                const auto file = directory / (character.id + ".json");
                const bool exists = fs::exists(file);
                ImGui::Text("Save %s.json", character.id.c_str());
                ImGui::TextDisabled("OniTaiji loads this ID on scene entry.");
                if (exists) ImGui::TextUnformatted("The previous file will be backed up.");
                if (ImGui::Button(exists ? "Overwrite" : "Save"))
                {
                    SaveCharacter(directory, character, exists);
                    error.clear();
                    status = "Saved " + file.filename().string();
                    ImGui::CloseCurrentPopup();
                }
            }
            catch (const std::exception& e) { error = e.what(); ImGui::CloseCurrentPopup(); }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (error.empty() && !status.empty()) ImGui::TextDisabled("%s", status.c_str());
    }

    void Inspector()
    {
        auto& c = character;
        ImGui::TextDisabled("ONITAIJI   /   CHARACTER");
        ImGui::Separator();
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##model", c.model.c_str()))
        {
            for (const auto& path : models)
                if (ImGui::Selectable(path.c_str(), path == c.model)) Load(path);
            ImGui::EndCombo();
        }
        Files();
        if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
        if (!skin->GetMesh()) return;
        ImGui::TextDisabled("Changing model resets settings.");
        ImGui::Spacing();
        ImGui::InputText("ID", &c.id);
        ImGui::InputText("Name", &c.name);
        ImGui::SliderFloat("Scale", &c.scale, 0.1f, 6, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Yaw", &c.yaw, -180, 180, "%.0f", ImGuiSliderFlags_AlwaysClamp);
        skin->SetLocalScale(c.scale);
        skin->SetYawOffset(Math::ToRadians(c.yaw));

        ImGui::Spacing();
        ImGui::SeparatorText("Collider   /   X Y Z");
        Collider defaults;
        if (c.npc) defaults.scale = {0.7f, 1, 0.7f};
        ColliderEditor("Body", c.body, defaults);
        if (!c.npc) ColliderEditor("Attack", c.attack, Character{}.attack);
        ImGui::SeparatorText("Vision");
        ImGui::SliderFloat("FOV", &c.fov, 1, 180, "%.0f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Distance", &c.sight, 1, 50, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        if (c.npc)
        {
            ImGui::SeparatorText("NPC   /   Flee");
            const int last = int(skin->GetMesh()->GetAnimationClips().size()) - 1;
            ImGui::SliderInt("Idle clip", &c.idle, 0, last, "%d", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderInt("Flee clip", &c.flee, 0, last, "%d", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Speed", &c.speed, 0.1f, 12, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        }
        else
        {
            ImGui::SeparatorText("Enemy   /   Skirmisher");
            ImGui::SliderInt("HP", &c.hp, 1, 500, "%d", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderInt("Damage", &c.damage, 1, 100, "%d", ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::RadioButton("Chase on sight", !c.retaliate)) c.retaliate = false;
            if (ImGui::RadioButton("Flee until hit", c.retaliate)) c.retaliate = true;
            if (!c.retaliate)
                ImGui::SliderFloat("Wander", &c.wander, 0, 25, "%.1f", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Disengage", &c.disengage, 1, 100, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        }
        ImGui::Spacing();
        ImGui::Separator();
        if (!ValidId(c.id))
        {
            ImGui::TextWrapped("Start ID with a letter. Use A-Z, a-z, digits and single underscores.");
            return;
        }
        ImGui::Text("Make%s", c.id.c_str());
        if (ImGui::Button("Preview C++", ImVec2(-1, 34)))
        {
            copyStatus.clear();
            ImGui::OpenPopup("Generated C++");
        }
        CodePreview();
    }

    void CodePreview()
    {
        const auto size = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowSize({size.x * .83f, size.y * .83f});
        bool open = true;
        if (!ImGui::BeginPopupModal("Generated C++", &open)) return;
        auto code = Generate(character);
        if (ImGui::BeginTabBar("Snippets"))
        {
            auto tab = [&](const char* label, std::string& text)
            {
                if (!ImGui::BeginTabItem(label)) return;
                if (ImGui::IsItemActivated()) copyStatus.clear();
                if (ImGui::Button("Copy to clipboard"))
                    copyStatus = SDL_SetClipboardText(text.c_str()) ? std::string("Copied ") + label : SDL_GetError();
                ImGui::SameLine();
                if (ImGui::Button("Close")) ImGui::CloseCurrentPopup();
                ImGui::SameLine();
                ImGui::TextUnformatted(copyStatus.c_str());
                ImGui::InputTextMultiline("##cpp", &text, {-1, -1}, ImGuiInputTextFlags_ReadOnly);
                ImGui::EndTabItem();
            };
            tab("Header", code.header);
            tab("Source", code.source);
            tab("Registration", code.registration);
            ImGui::EndTabBar();
        }
        ImGui::EndPopup();
    }

    void Animations()
    {
        auto* player = skin->GetAnimPlayer();
        if (!player) return;
        ImGui::TextDisabled("GUIDES   /   PREVIEW ONLY");
        auto toggle = [](const char* label, bool& value, ImU32 color)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, color);
            ImGui::Checkbox(label, &value);
            ImGui::PopStyleColor();
        };
        toggle("Body", showBody, BodyColor);
        if (!character.npc)
        {
            ImGui::SameLine();
            toggle("Attack range", showAttack, AttackColor);
        }
        toggle("Sensor", showSensor, VisionColor);
        if (showSensor)
        {
            ImGui::SameLine();
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(NearColor), "Near  %.1f", NearRadius(character.sight));
        }
        if (ImGui::Checkbox("Top view  /  fit sensor", &top) && top) showSensor = true;
        ImGui::SeparatorText("Animation");
        ImGui::Separator();
        if (ImGui::Button(player->IsPaused() ? "Play" : "Pause")) player->Pause(!player->IsPaused());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-50);
        ImGui::SliderFloat("Rate", &rate, .1f, 2, "%.1fx", ImGuiSliderFlags_AlwaysClamp);
        player->SetPlayRate(rate);
        const auto& clips = skin->GetMesh()->GetAnimationClips();
        for (int i = 0; i < int(clips.size()); ++i)
        {
            std::string label = std::to_string(i) + "   " + clips[i].mName;
            if (ImGui::Selectable(label.c_str(), clip == i))
            {
                clip = i;
                player->Play(i, true);
                player->Pause(false);
            }
        }
        ImGui::SeparatorText("Camera");
        ImGui::BeginDisabled(top);
        ImGui::SliderFloat("Height", &height, -2, 8, "%.1f");
        ImGui::SliderFloat("Zoom", &distance, 2, 30, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        if (ImGui::Button("Reset view")) { height = 1.6f; distance = 8; angle = 0; }
        ImGui::EndDisabled();
    }

    void Viewport(const ImVec2& size, float width)
    {
        const auto& io = ImGui::GetIO();
        const auto& c = character;
        const auto projection = app.GetRenderer()->GetProjectionMatrix();
        Matrix4 view;
        if (top)
        {
            ImGui::TextUnformatted("Top view   /   +Z forward");
            // サイドパネルを除いた表示領域に、全方位の近距離判定も含めて収める。
            const float r = NearRadius(c.sight);
            const float extent = std::max(r, c.sight * std::sin(Math::ToRadians(c.fov * .5f)));
            const float dx = extent * projection.mat[0][0] * size.x / (size.x - 2 * width);
            const float dy = (c.sight + r) * .5f * projection.mat[1][1];
            const Vector3 target(0, 0, (c.sight - r) * .5f);
            const float above = std::max(meshBounds.max.y * c.scale + 2, 1.2f * std::max(dx, dy));
            view = Matrix4::CreateLookAt(target + Vector3(0, above, 0), target, Vector3::UnitZ);
        }
        else
        {
            ImGui::TextUnformatted("Drag to orbit   /   Scroll to zoom");
            ImGui::InvisibleButton("Orbit", ImGui::GetContentRegionAvail());
            if (ImGui::IsItemActive()) angle += io.MouseDelta.x * .01f;
            if (ImGui::IsItemHovered()) distance = std::clamp(distance - io.MouseWheel, 2.f, 30.f);
            const Vector3 at(0, height, 0);
            const Vector3 eye = at + Vector3(std::sin(angle) * distance, 0.5f, std::cos(angle) * distance);
            view = Matrix4::CreateLookAt(eye, at, Vector3::UnitY);
        }
        app.GetRenderer()->SetViewMatrix(view);
        if (!skin->GetMesh()) return;
        Guides guides{view, projection, size, ImGui::GetWindowDrawList()};
        if (showSensor) guides.Sensor(c.fov, c.sight, top);
        if (showBody) guides.Box(ColliderBounds(meshBounds, c.scale, c.body), BodyColor);
        if (showAttack && !c.npc) guides.Box(ColliderBounds(meshBounds, c.scale, c.attack), AttackColor);
    }

    void Draw()
    {
        const auto& io = ImGui::GetIO();
        const auto size = io.DisplaySize;
        const float width = std::min(310.f, size.x * .3f);
        constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize({width, size.y});
        if (ImGui::Begin("Character", nullptr, flags)) Inspector();
        ImGui::End();
        ImGui::SetNextWindowPos({size.x - width, 0});
        ImGui::SetNextWindowSize({width, size.y});
        if (ImGui::Begin("Playback", nullptr, flags)) Animations();
        ImGui::End();

        ImGui::SetNextWindowPos({width, 0});
        ImGui::SetNextWindowSize({size.x - 2 * width, size.y});
        if (ImGui::Begin("Viewport", nullptr, flags | ImGuiWindowFlags_NoBackground))
            Viewport(size, width);
        ImGui::End();
    }
};

Studio::Studio()
{
    GetAssetManager()->SetAssetsPath("Game/OniTaiji/Assets/");
}

Studio::~Studio() = default;
void Studio::InitGame()
{
    GetRenderer()->SetClearColor(Vector3(0.085f, 0.105f, 0.14f));
    auto lights = GetRenderer()->GetLightingManager();
    lights->SetAmbientColor(Vector3(0.55f, 0.56f, 0.6f));
    lights->SetDirectionalLight({
        .Position = Vector3{-4, 8, 5},
        .DiffuseColor = Vector3{0.65f, 0.62f, 0.58f},
        .SpecColor = Vector3{0.18f, 0.18f, 0.18f},
    });
    mWorkspace = std::make_unique<Workspace>(*this);
}

void Studio::ShutdownGame() { mWorkspace.reset(); }

} // namespace studio
