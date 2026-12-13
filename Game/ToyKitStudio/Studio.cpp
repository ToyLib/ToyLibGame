#include "Entry.h"
#include "Factory.h"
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
    std::vector<std::string> models;
    std::string error;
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
        for (fs::directory_iterator it(root / "Monsters/Big", ec), end; !ec && it != end; it.increment(ec))
            if (it->path().extension() == ".gltf")
                models.push_back(it->path().lexically_relative(root).generic_string());
        std::sort(models.begin(), models.end());
        models.push_back("Field/noriko.glb");
        Load("Monsters/Big/Ninja.gltf");
        panel = app.GetImGuiSystem()->RegisterPanel([this] { Draw(); });
    }

    void Load(const std::string& path)
    {
        auto mesh = app.GetAssetManager()->GetMesh(path);
        if (!mesh || mesh->GetAnimationClips().size() < 2)
        {
            error = "Cannot load character: " + path;
            return;
        }
        error.clear();
        Character next;
        next.model = path;
        next.npc = path == "Field/noriko.glb";
        next.id = next.npc ? "Noriko" : fs::path(path).stem().string();
        next.name = next.id;
        if (next.npc)
        {
            next.scale = 3;
            next.sight = 10;
            mesh->SetCancelRootTranslation(true);
            mesh->SetCancelNodeName("Hip");
        }
        else if (next.id == "Bunny")
        {
            next.retaliate = true;
            next.disengage = 30;
        }

        app.GetRenderer()->WaitIdle();
        character = next;
        skin->SetMesh(mesh);
        clip = !next.npc && mesh->GetAnimationClips().size() > 3 ? 3 : 0;
        skin->GetAnimPlayer()->Play(clip, true);
        rate = 1;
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
        ImGui::TextDisabled("ANIMATION   /   PREVIEW ONLY");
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
        ImGui::SliderFloat("Height", &height, -2, 8, "%.1f");
        ImGui::SliderFloat("Zoom", &distance, 2, 30, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        if (ImGui::Button("Reset view")) { height = 1.6f; distance = 8; angle = 0; }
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
        {
            ImGui::TextUnformatted("Drag to orbit   /   Scroll to zoom");
            ImGui::InvisibleButton("Orbit", ImGui::GetContentRegionAvail());
            if (ImGui::IsItemActive()) angle += io.MouseDelta.x * .01f;
            if (ImGui::IsItemHovered()) distance = std::clamp(distance - io.MouseWheel, 2.f, 30.f);
        }
        ImGui::End();
        const Vector3 at(0, height, 0);
        const Vector3 eye = at + Vector3(std::sin(angle) * distance, 0.5f, std::cos(angle) * distance);
        app.GetRenderer()->SetViewMatrix(Matrix4::CreateLookAt(eye, at, Vector3::UnitY));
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
