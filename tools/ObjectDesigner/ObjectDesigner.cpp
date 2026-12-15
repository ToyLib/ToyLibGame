#include "Entry.h"
#include "Studio/Project.h"
#include "KitCharacter/CharacterFile.h"
#include "Studio/PreviewGuides.h"
#include "KitPrefab/StudioObject.h"
#include "ToyLib.h"
#include "Engine/Debug/ImGuiSystem.h"
#include "Graphics/Effect/ParticleComponent.h"
#include "Physics/BoundingVolumeComponent.h"
#include "Render/LightingManager.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <functional>

namespace object_designer {
namespace fs = std::filesystem;
using namespace toy;
using namespace toy::kit;
using studio::Utf8;
using studio::FindGames;
using studio::Project;

struct ObjectDesigner::Workspace
{
    ObjectDesigner& app;
    Project project;
    fs::path nextGame, opened;
    std::vector<fs::path> games;
    std::vector<std::string> definitions, models, textures, sounds;
    StudioObject draft;
    std::string baseline, saveId, status;
    std::function<void()> pending;
    bool failed = false, grid = true, guide = true;
    Actor* actor = nullptr;
    MeshComponent* mesh = nullptr;
    SoundComponent* audio = nullptr;
    std::vector<ParticleComponent*> effects;
    ParticleComponent* smoke = nullptr;
    Cube bounds{};
    Vector3 target = Vector3::Zero;
    float yaw = .55f, pitch = .3f, distance = 5;
    ImGuiSystem::PanelHandle panel, controls;

    explicit Workspace(ObjectDesigner& owner) : app(owner), games(FindGames())
    {
        if (games.size() == 1) nextGame = games.front();
        ShowControls();
        panel = app.GetImGuiSystem()->RegisterPanel([this] { Viewport(); });
    }

    void ShowControls()
    {
        controls = app.GetImGuiSystem()->RegisterEditorPanel("ToyKit Object Designer",
            [this] { Controls(); }, [this] { controls.reset(); });
    }

    void Refresh()
    {
        auto paths = project.Paths();
        definitions = paths.Files(StudioPaths::Objects, {".json"});
        models = paths.Meshes(StudioPaths::Objects);
        auto shared = paths.Meshes(StudioPaths::Models);
        models.insert(models.end(), shared.begin(), shared.end());
        textures = paths.Files(StudioPaths::Textures, {".png", ".jpg", ".jpeg", ".bmp"});
        sounds = paths.Files(StudioPaths::SE, {".wav"});
    }

    void Message(std::string message = {}, bool error = false)
    {
        status = std::move(message);
        failed = error;
    }

    void Fit()
    {
        if (!mesh || !mesh->GetMesh()) return;
        target = Vector3::Transform((bounds.min + bounds.max) * .5f + draft.offset, actor->GetWorldTransform());
        distance = std::max(.1f, (bounds.max - bounds.min).Length() * draft.scale * 1.65f);
    }

    void Transform()
    {
        actor->SetScale(draft.scale);
        actor->SetRotation(Quaternion::FromEulerDegrees(draft.rotation));
        draft.ApplyMesh(*mesh);
    }

    void RefreshEffects()
    {
        app.GetRenderer()->WaitIdle();
        size_t used = 0;
        for (const auto& ref : draft.particles)
        {
            auto* reuse = used < effects.size() ? effects[used] : nullptr;
            if (auto* effect = LoadParticle(app, ref.type).Attach(*actor, ref, reuse))
            {
                if (!reuse) effects.push_back(effect);
                ++used;
            }
        }
        while (effects.size() > used)
        {
            actor->RemoveComponent(effects.back());
            effects.pop_back();
        }
        smoke->Stop();
        smoke->SetVisible(!draft.smokeTexture.empty());
        draft.ApplySmoke(*smoke);
    }

    void Load(StudioObject value, const fs::path& file, bool replaceMesh = false)
    {
        auto asset = app.GetAssetManager()->GetMesh(value.model);
        if (!asset || asset->GetVertexArray().empty()) throw std::runtime_error("Cannot load mesh: " + value.model);
        app.GetRenderer()->WaitIdle();
        audio->Stop();
        mesh->SetMesh(asset);
        bounds = BoundingVolumeComponent::MeshBounds(asset->GetVertexArray());
        draft = std::move(value);
        Transform();
        RefreshEffects();
        Fit();
        if (!replaceMesh)
        {
            opened = file;
            baseline = ObjectJson(draft);
        }
        Message();
    }

    void New(const std::string& model)
    {
        StudioObject fresh;
        fresh.model = model;
        auto stem = fs::path(model).stem().string();
        if (character::ValidId(stem)) fresh.id = stem;
        Load(fresh, {});
    }

    void SwitchGame()
    {
        Project next{std::exchange(nextGame, {})};
        std::error_code ec;
        if (!next.Paths().EnsureDirectories(ec)) return Message(ec.message(), true);
        if (actor)
        {
            app.GetRenderer()->WaitIdle();
            audio->Stop();
            actor->DestroyActor();
            app.GetAssetManager()->UnloadData();
        }
        project = next;
        app.GetAssetManager()->SetAssetsPath(Utf8(project.Assets()) + "/");
        actor = app.CreateActor<Actor>();
        mesh = actor->CreateComponent<MeshComponent>();
        audio = actor->CreateComponent<SoundComponent>();
        effects.clear();
        smoke = actor->CreateComponent<ParticleComponent>();
        smoke->SetVisible(false);
        draft = {};
        opened.clear();
        baseline = ObjectJson(draft);
        Message();
        Refresh();
        if (!definitions.empty())
        {
            auto file = project.Assets() / definitions.front();
            Load(ReadObject(file), file);
        }
        else if (!models.empty()) New(models.front());
    }

    bool Dirty() const { return actor && ObjectJson(draft) != baseline; }

    void Save(const std::string& id, bool copy)
    {
        if (!character::ValidId(id)) throw std::runtime_error("Use letters, digits and _ starting with a letter.");
        Refresh();
        auto file = copy || opened.empty() ? project.Paths().Directory(StudioPaths::Objects) / (id + ".json") : opened;
        for (const auto& path : definitions)
            if (fs::path(path).stem() == id && (copy || project.Assets() / path != opened))
                throw std::runtime_error("ID already exists. Choose a different ID.");
        for (const auto& path : {draft.model, draft.sound, draft.smokeTexture})
            if (!path.empty() && !fs::is_regular_file(project.Assets() / path))
                throw std::runtime_error("Missing asset: " + path);
        auto value = draft;
        value.id = id;
        SaveObject(file, value, copy || opened.empty() ? "" : baseline);
        opened = file;
        draft = value;
        baseline = ObjectJson(draft);
        Refresh();
        Message("Saved  •  Layout > + Static > Object/" + id);
    }

    template<class F> void Try(F fn)
    {
        try { fn(); }
        catch (const std::exception& e) { Message(e.what(), true); }
    }

    void Change(std::function<void()> action)
    {
        if (Dirty()) pending = std::move(action);
        else Try(action);
    }

    void Files()
    {
        if (ImGui::BeginCombo("Game", project.game.empty() ? "Select game..." : Utf8(project.game.filename()).c_str()))
        {
            if (ImGui::IsWindowAppearing()) games = FindGames();
            for (const auto& game : games)
                if (ImGui::Selectable(Utf8(game.filename()).c_str(), game == project.game) && game != project.game)
                    Change([this, game] { nextGame = game; });
            ImGui::EndCombo();
        }
        if (!actor)
        {
            ImGui::TextWrapped("Create Game/<name>/Assets/Studio and reopen the Game list.");
            return;
        }
        if (ImGui::BeginCombo("Object", opened.empty() ? "New object" : draft.id.c_str()))
        {
            if (ImGui::IsWindowAppearing()) Refresh();
            if (definitions.empty()) ImGui::TextDisabled("No saved objects");
            for (const auto& path : definitions)
            {
                const auto file = project.Assets() / path;
                if (ImGui::Selectable(path.c_str(), opened == file))
                    Change([this, file] { Load(ReadObject(file), file); });
            }
            ImGui::EndCombo();
        }
        if (ImGui::Button("New")) ImGui::OpenPopup("Choose mesh");
        if (ImGui::BeginPopup("Choose mesh"))
        {
            if (ImGui::IsWindowAppearing()) Refresh();
            if (models.empty()) ImGui::TextDisabled("Add meshes to Studio/Objects or Studio/Models");
            for (const auto& path : models)
                if (ImGui::Selectable(path.c_str())) Change([this, path] { New(path); });
            ImGui::EndPopup();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!mesh->GetMesh());
        if (ImGui::Button("Save")) Try([&] { Save(draft.id, false); });
        ImGui::SetItemTooltip("Studio/Objects/<ID>.json (backup before overwrite)");
        ImGui::SameLine();
        if (ImGui::Button("Save As..."))
        {
            saveId.clear();
            Message();
            ImGui::OpenPopup("Save As");
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(opened.empty());
        if (ImGui::Button("Reload")) Change([this] { Load(ReadObject(opened), opened); });
        ImGui::EndDisabled();
        if (ImGui::BeginPopupModal("Save As", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::InputText("New ID", &saveId);
            ImGui::Text("Studio/Objects/%s.json", saveId.c_str());
            if (failed) ImGui::TextWrapped("%s", status.c_str());
            if (ImGui::Button("Create")) Try([&] { Save(saveId, true); ImGui::CloseCurrentPopup(); });
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (pending && !ImGui::IsPopupOpen("Unsaved changes")) ImGui::OpenPopup("Unsaved changes");
        if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted("Discard unsaved edits?");
            if (ImGui::Button("Discard"))
            {
                ImGui::CloseCurrentPopup();
                Try(std::exchange(pending, {}));
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) { pending = {}; ImGui::CloseCurrentPopup(); }
            ImGui::EndPopup();
        }
        ImGui::BeginDisabled(!opened.empty());
        ImGui::InputText("ID", &draft.id);
        ImGui::EndDisabled();
        if (opened.empty() && !character::ValidId(draft.id)) ImGui::TextDisabled("ID: letters, digits and _ starting with a letter");
        if (Dirty()) ImGui::TextColored({1,.8f,.35f,1}, "Unsaved changes");
    }

    bool Pick(const char* label, const std::vector<std::string>& items, std::string& current, bool optional)
    {
        bool changed = false;
        if (ImGui::BeginCombo(label, current.empty() ? "None" : current.c_str()))
        {
            if (ImGui::IsWindowAppearing()) Refresh();
            if (optional && ImGui::Selectable("None", current.empty())) { current.clear(); changed = true; }
            for (const auto& path : items)
                if (ImGui::Selectable(path.c_str(), path == current)) { current = path; changed = true; }
            ImGui::EndCombo();
        }
        return changed;
    }

    void Inspector()
    {
        ImGui::SeparatorText("Mesh");
        auto value = draft;
        if (Pick("Model", models, value.model, false))
            Try([&] { Load(value, opened, true); });
        if (!mesh->GetMesh()) return;
        auto xyz = [](const char* label, Vector3& v, float speed, bool positive = false) {
            float data[]{v.x, v.y, v.z};
            if (!ImGui::DragFloat3(label, data, speed, positive ? .001f : 0, positive ? 10000.f : 0,
                                   "%.3f", positive ? ImGuiSliderFlags_AlwaysClamp : 0)) return false;
            v = Vector3(data[0], data[1], data[2]);
            return true;
        };
        ImGui::DragFloat("Scale", &draft.scale, .001f, .0001f, 10000, "%.4f", ImGuiSliderFlags_AlwaysClamp);
        xyz("Rotation (deg)", draft.rotation, .5f);
        xyz("Mesh offset", draft.offset, .01f);
        ImGui::Checkbox("Toon", &draft.toon);
        ImGui::SameLine();
        ImGui::Checkbox("Shadow", &draft.shadow);
        if (ImGui::CollapsingHeader("Outline"))
        {
            auto& line = draft.outline;
            ImGui::DragFloat("Factor", &line.factor, .001f, 1, 2, "%.3f", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SetItemTooltip("1 disables the outline.");
            auto color = [](const char* label, Vector3& v) {
                float rgb[]{v.x, v.y, v.z};
                if (ImGui::ColorEdit3(label, rgb)) v = Vector3(rgb[0], rgb[1], rgb[2]);
            };
            color("Start color", line.start);
            ImGui::DragFloat("Cycle (sec)", &line.cycleSec, .01f, 0, 60, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SetItemTooltip("0 keeps the start color.");
            if (line.cycleSec > 0) color("End color", line.end);
        }
        Transform();
        if (ImGui::CollapsingHeader("Box collider", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::Checkbox("Wall", &draft.wall); ImGui::SameLine();
            ImGui::Checkbox("Ground", &draft.ground); ImGui::SameLine();
            ImGui::Checkbox("Ceiling", &draft.ceiling);
            ImGui::Checkbox("Gravity", &draft.gravity);
            ImGui::SetItemTooltip("Settle on the ground in game. Preview stays at the origin.");
            if (!(draft.wall || draft.ground || draft.ceiling || draft.gravity)) ImGui::TextDisabled("Display only");
            xyz("Box offset", draft.boxOffset, .01f);
            xyz("Box scale", draft.boxScale, .01f, true);
            if (ImGui::Button("Fit to mesh")) { draft.boxOffset = Vector3::Zero; draft.boxScale = Vector3::One; }
            ImGui::SameLine();
            ImGui::Checkbox("Show box", &guide);
        }
        if (ImGui::CollapsingHeader("Spatial sound"))
        {
            if (Pick("WAV", sounds, draft.sound, true)) audio->Stop();
            if (ImGui::SliderFloat("Volume", &draft.volume, 0, 1))
            {
                audio->SetVolume(draft.volume);
            }
            if (ImGui::Checkbox("Loop", &draft.loop)) audio->SetLoop(draft.loop);
            ImGui::BeginDisabled(draft.sound.empty());
            if (ImGui::Button("Preview"))
            {
                audio->Stop();
                audio->SetSound(draft.sound);
                audio->SetVolume(draft.volume);
                audio->SetLoop(draft.loop);
                audio->Play();
                if (!audio->IsPlaying()) Message("Cannot preview WAV. Check the file and audio device.", true);
            }
            ImGui::SameLine();
            if (ImGui::Button("Stop")) audio->Stop();
            ImGui::EndDisabled();
        }
        if (EditParticles(app, draft.particles, false)) RefreshEffects();
        if (!draft.smokeTexture.empty() && ImGui::CollapsingHeader("Legacy smoke"))
        {
            bool changed = Pick("Texture", textures, draft.smokeTexture, true);
            changed |= xyz("Emitter", draft.emitter, .01f);
            ImGui::SetItemTooltip("World units, independent of mesh scale.");
            changed |= ImGui::DragInt("Max particles", &draft.maxParticles, 1, 1, 65536, "%d", ImGuiSliderFlags_AlwaysClamp);
            changed |= ImGui::DragFloat("Life (sec)", &draft.life, .01f, .01f, 60, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            changed |= ImGui::DragFloat("Ramp (sec)", &draft.ramp, .01f, 0, 60, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            changed |= ImGui::DragFloat("Size", &draft.size, .01f, .01f, 100, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            changed |= ImGui::DragFloat("Rate / sec", &draft.rate, .5f, .1f, 500, "%.1f", ImGuiSliderFlags_AlwaysClamp);
            changed |= ImGui::DragFloat("Lift", &draft.lift, .05f);
            if (changed) RefreshEffects();
        }
    }

    float Width() const
    {
        return std::min(450.f, ImGui::GetIO().DisplaySize.x * .49f);
    }

    void Controls()
    {
        if (!app.GetImGuiSystem()->HasEditorWindow())
        {
            const auto size = ImGui::GetIO().DisplaySize;
            ImGui::SetNextWindowPos({size.x - Width(), 0});
            ImGui::SetNextWindowSize({Width(), size.y});
        }
        if (ImGui::Begin("Object Designer", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                         ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
        {
            ImGui::TextColored({.4f,.86f,.8f,1}, "OBJECT DESIGNER");
            ImGui::SetNextItemWidth(-90);
            Files();
            if (!status.empty())
            {
                ImGui::PushStyleColor(ImGuiCol_Text, failed ? ImVec4(1,.55f,.4f,1) : ImVec4(.4f,.9f,.7f,1));
                ImGui::TextWrapped("%s", status.c_str());
                ImGui::PopStyleColor();
            }
            if (actor) Inspector();
        }
        ImGui::End();
    }

    void Viewport()
    {
        const auto& io = ImGui::GetIO();
        const auto size = io.DisplaySize;
        if (size.x <= 0 || size.y <= 0) return;
        const float width = controls && !app.GetImGuiSystem()->HasEditorWindow() ? Width() : 0;
        ImGui::SetNextWindowPos({0,0});
        ImGui::SetNextWindowSize({size.x - width, size.y});
        if (ImGui::Begin("Object preview", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings))
        {
            if (!controls && ImGui::Button("Controls")) ShowControls();
            if (ImGui::Button("Frame mesh")) Fit();
            ImGui::SameLine();
            ImGui::Checkbox("Grid", &grid);
            ImGui::SameLine();
            ImGui::TextDisabled("Drag to orbit  /  Scroll to zoom");
            auto area = ImGui::GetContentRegionAvail();
            ImGui::InvisibleButton("Orbit", {std::max(1.f, area.x), std::max(1.f, area.y)});
            if (ImGui::IsItemActive())
            {
                yaw += io.MouseDelta.x * .01f;
                pitch = std::clamp(pitch + io.MouseDelta.y * .01f, -1.54f, 1.54f);
            }
            if (ImGui::IsItemHovered()) distance = std::max(.05f, distance * std::pow(.85f, io.MouseWheel));
            const Vector3 dir(std::sin(yaw)*std::cos(pitch), std::sin(pitch), std::cos(yaw)*std::cos(pitch));
            auto view = Matrix4::CreateLookAt(target + dir * distance, target, Vector3::UnitY);
            auto* renderer = app.GetRenderer();
            renderer->SetViewMatrix(view);
            auto proj = renderer->GetProjectionMatrix();
            proj.mat[2][0] = -width / size.x;
            renderer->SetProjectionMatrix(proj);
            studio::PreviewGuides world{view, proj, size, ImGui::GetWindowDrawList()};
            if (grid) { world.Grid(std::min(50.f, distance)); world.Axes(); }
            if (mesh && mesh->GetMesh() && guide)
            {
                studio::PreviewGuides local{actor->GetWorldTransform() * view, proj, size, world.draw};
                local.Box(draft.Bounds(bounds), draft.wall || draft.ground || draft.ceiling || draft.gravity ?
                          IM_COL32(85,226,255,230) : IM_COL32(190,200,210,90));
            }
        }
        ImGui::End();
    }
};

ObjectDesigner::ObjectDesigner() = default;
ObjectDesigner::~ObjectDesigner() = default;

void ObjectDesigner::InitGame()
{
    GetRenderer()->SetClearColor(Vector3(.07f, .095f, .13f));
    GetRenderer()->GetLightingManager()->SetAmbientColor(Vector3(.65f,.65f,.65f));
    GetRenderer()->GetLightingManager()->SetDirectionalLight({
        .Position = Vector3(-4,8,5), .DiffuseColor = Vector3(.65f,.62f,.58f), .SpecColor = Vector3(.2f,.2f,.2f)});
    mWorkspace = std::make_unique<Workspace>(*this);
}

void ObjectDesigner::UpdateGame(float)
{
    if (!mWorkspace->nextGame.empty()) mWorkspace->Try([this] { mWorkspace->SwitchGame(); });
}

void ObjectDesigner::ShutdownGame() { mWorkspace.reset(); }
} // namespace object_designer
