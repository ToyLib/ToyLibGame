#include "Entry.h"
#include "Common/Project.h"
#include "KitEditor/EditorPanel.h"
#include "KitEditor/Environment/LightingEditor.h"
#include "KitScene/SceneEnvironment.h"
#include "Environment/WeatherManager.h"
#include "KitObject/SceneCaptureData.h"
#include "ToyLib.h"
#include "Graphics/Sprite/NineSliceSpriteComponent.h"
#include "Render/LightingManager.h"
#include <imgui.h>
#include <imgui_stdlib.h>

namespace scene_capture_editor {
using namespace toy;
using namespace toy::kit;
namespace fs = std::filesystem;

struct SceneCaptureEditor::Workspace
{
    SceneCaptureEditor& app;
    std::vector<fs::path> games = studio::FindGames();
    studio::Project project;
    std::vector<std::string> files;
    SceneCaptureData draft;
    std::string original, status;
    fs::path opened, nextGame;
    Actor* camera = nullptr;
    NineSliceSpriteComponent* output = nullptr;
    WeatherManager weather;
    SceneEnvironment environment;
    EnvironmentDesc defaults;
    ImGuiSystem::PanelHandle controls;
    bool rebuild = false, showOutput = true;
    float yaw = 12, elevation = 15, distance = 18;
    Vector3 fixedPosition{0, 3, 10}, fixedRotation{0, 0, 0};

    explicit Workspace(SceneCaptureEditor& owner) : app(owner), environment(owner, weather, "")
    {
        auto* sky = app.GetActorManager()->Create<Actor>();
        weather.SetWeatherDome(sky->CreateComponent<WeatherDomeComponent>());
        weather.SetWeatherOverlay(sky->CreateComponent<WeatherOverlayComponent>());
        defaults = environment.Settings();
        defaults.sky = SkyType::Weather;
        defaults.weather = WeatherType::CLEAR;
        defaults.running = false;
        defaults.hour = 12;
        defaults.minute = 0;
        defaults.overlay = true;
        ResetEnvironment();
        controls = RegisterStudioPanel(*ImGuiSystem::Get(app), "SceneCapture Editor",
            [this] { Panel(); }, [this] { controls.reset(); });
        if (!games.empty()) nextGame = games.front();
    }

    void ResetEnvironment()
    {
        environment.Settings() = defaults;
        environment.Apply(true);
    }

    void Mesh(const char* path, Vector3 position)
    {
        auto mesh = app.GetAssetManager()->GetMesh(path);
        if (!mesh) throw std::runtime_error(std::string("Missing preview mesh: ") + path);
        auto* actor = app.GetActorManager()->Create<Actor>();
        actor->SetPosition(position);
        actor->CreateComponent<MeshComponent>()->SetMesh(mesh);
    }

    void Refresh() { files = project.Paths().Files(StudioPaths::Captures, {".json"}); }

    void Load(const fs::path& path)
    {
        draft = path.empty() ? SceneCaptureData{} : ReadCapture(path);
        opened = path;
        original = CaptureJson(draft);
        status.clear();
        rebuild = true;
    }

    void Save()
    {
        try { SaveFile(); }
        catch (const std::exception& e) { status = e.what(); }
    }

    void SaveFile()
    {
        if (!StudioPaths::ValidId(draft.id)) throw std::runtime_error("Invalid capture ID");
        auto file = opened.stem() == draft.id ? opened :
            project.Paths().Directory(StudioPaths::Captures) / (draft.id + ".json");
        Refresh();
        for (const auto& existing : files)
            if (fs::path(existing).stem() == draft.id && project.Paths().Resolve(existing) != file)
                throw std::runtime_error("Capture ID already exists");
        fs::create_directories(file.parent_path());
        SaveCapture(file, draft, file == opened ? original : "");
        Load(file);
        Refresh();
        status = "Saved " + draft.id;
    }

    void Update(float deltaTime)
    {
        environment.Update(deltaTime);
        weather.Update(deltaTime);
        if (!nextGame.empty())
        {
            project = studio::Project{std::exchange(nextGame, {})};
            project.Mount(*app.GetAssetManager());
            Refresh();
            Load({});
            if (!output)
            {
                output = app.GetActorManager()->Create<Actor>()->CreateComponent<NineSliceSpriteComponent>();
                Mesh("ToyKit/Terrain/Field.glb", Vector3::Zero);
                Mesh("ToyKit/Models/Hero/hero_m.gltf", Vector3{-3, 0, 4});
                Mesh("ToyKit/Models/Field/Wizard.gltf", Vector3{3, 0, 5});
                Mesh("ToyKit/Models/Hero/hero_f.gltf", Vector3{0, 0, -4});
            }
        }
        if (!output) return;
        auto* renderer = app.GetRenderer();
        const float a = Math::ToRadians(yaw), b = Math::ToRadians(elevation);
        const Vector3 target(0, 2, 0);
        Vector3 dir(std::sin(a)*std::cos(b), std::sin(b), std::cos(a)*std::cos(b));
        renderer->SetViewMatrix(Matrix4::CreateLookAt(target + dir * distance, target, Vector3::UnitY));
        if (rebuild)
        {
            rebuild = false;
            renderer->WaitIdle();
            if (camera) camera->DestroyActor();
            camera = app.GetActorManager()->Create<Actor>();
            if (draft.mode == CaptureMode::Fixed)
            {
                camera->SetPosition(fixedPosition);
                camera->SetRotation(Quaternion::FromEulerDegrees(fixedRotation));
            }
            else if (draft.mode == CaptureMode::Water)
            {
                camera->SetPosition(Vector3{0, .1f, 0});
                camera->SetRotation(Quaternion(Vector3::UnitX, Math::ToRadians(90.f)));
            }
            else camera->SetPosition(Vector3{0, draft.height / 2, 0});
            auto* capture = AttachCapture(*camera, draft);
            output->SetTexture(capture->GetColorTexture());
            output->SetOffset(Vector3{16, 16, 0});
            float scale = std::min(300.f / draft.camera.width, 220.f / draft.camera.height);
            output->SetSize(Vector2{scale * draft.camera.width, scale * draft.camera.height});
        }
        output->SetVisible(showOutput);
    }

    void Inspector()
    {
        ImGui::InputText("ID", &draft.id);
        if (ImGui::Button(opened.empty() || opened.stem() != draft.id ? "Save As" : "Save")) Save();
        ImGui::SameLine();
        if (ImGui::Button("Apply preview")) rebuild = true;
        ImGui::SeparatorText("Capture");
        int mode = int(draft.mode);
        if (ImGui::Combo("Preset", &mode, "Fixed\0Mirror\0Water\0"))
        {
            draft.mode = CaptureMode(mode);
            draft.surface = mode != 0;
            draft.material = mode == 0 ? SurfaceMode::Monitor : mode == 1 ? SurfaceMode::Mirror : SurfaceMode::Water;
            draft.opacity = mode == 2 ? .7f : 1.f;
            draft.flipX = mode != 0;
            rebuild = true;
        }
        constexpr auto clamp = ImGuiSliderFlags_AlwaysClamp;
        auto& c = draft.camera;
        ImGui::DragInt("Pixel width", &c.width, 1, 1, 4096, "%d", clamp);
        ImGui::DragInt("Pixel height", &c.height, 1, 1, 4096, "%d", clamp);
        ImGui::DragFloat("Update Hz (0 = all)", &c.updateHz, 1, 0, 240, "%.1f", clamp);
        ImGui::DragFloat("FOV", &c.fov, 1, 1, 179, "%.1f", clamp);
        auto dimension = [](const char* label, float& v) {
            ImGui::DragFloat(label, &v, .1f, .01f, 10000, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        };
        dimension("Capture width", draft.area.scWidth);
        dimension("Capture height", draft.area.scHeight);
        ImGui::SeparatorText("World surface");
        ImGui::Checkbox("Enabled", &draft.surface);
        if (draft.surface)
        {
            int material = int(draft.material);
            if (ImGui::Combo("Material", &material, "Plain\0Monitor\0Mirror\0Water\0"))
                draft.material = SurfaceMode(material);
            dimension("Width", draft.width);
            dimension("Height", draft.height);
            ImGui::SliderFloat("Opacity", &draft.opacity, 0, 1, "%.2f", clamp);
            ImGui::Checkbox("Flip X", &draft.flipX);
            ImGui::SameLine();
            ImGui::Checkbox("Flip Y", &draft.flipY);
        }
        ImGui::SeparatorText("Preview only");
        ImGui::Checkbox("Show capture output", &showOutput);
        ImGui::SliderFloat("Orbit", &yaw, -180, 180);
        ImGui::SliderFloat("Elevation", &elevation, 1, 89);
        ImGui::SliderFloat("Distance", &distance, 1, 80);
        if (draft.mode == CaptureMode::Fixed)
        {
            ImGui::DragFloat3("Camera position", &fixedPosition.x, .1f);
            ImGui::DragFloat3("Camera angles", &fixedRotation.x, 1);
        }
    }

    void Panel()
    {
        if (!ImGuiSystem::Get(app)->HasEditorWindow())
        {
            auto size = ImGui::GetIO().DisplaySize;
            float width = std::min(440.f, size.x * .48f);
            ImGui::SetNextWindowPos({size.x - width, 0});
            ImGui::SetNextWindowSize({width, size.y});
        }
        if (ImGui::Begin("SceneCapture Editor", nullptr, ImGuiWindowFlags_NoSavedSettings))
        {
            try
            {
                bool dirty = !original.empty() && CaptureJson(draft) != original;
                if (dirty && ImGui::Button("Discard changes")) Load(opened);
                ImGui::BeginDisabled(dirty);
                if (ImGui::BeginCombo("Game", studio::Utf8(project.game.filename()).c_str()))
                {
                    for (const auto& game : games)
                        if (ImGui::Selectable(studio::Utf8(game.filename()).c_str())) nextGame = game;
                    ImGui::EndCombo();
                }
                std::string choice;
                if (ImGui::BeginCombo("Capture", opened.empty() ? "New" : draft.id.c_str()))
                {
                    for (const auto& file : files)
                        if (ImGui::Selectable(file.c_str())) choice = file;
                    ImGui::EndCombo();
                }
                bool fresh = ImGui::Button("New");
                ImGui::EndDisabled();
                if (fresh) Load({});
                if (!choice.empty()) Load(project.Paths().Resolve(choice));
                if (!output) ImGui::TextWrapped("Select a Studio project.");
                else if (ImGui::BeginTabBar("Preview settings"))
                {
                    if (ImGui::BeginTabItem("Capture"))
                    {
                        Inspector();
                        ImGui::EndTabItem();
                    }
                    if (ImGui::BeginTabItem("Environment"))
                    {
                        ImGui::TextDisabled("Preview only / not saved");
                        if (ImGui::Button("Reset environment")) ResetEnvironment();
                        LightingEditor::DrawPreview(app, environment);
                        ImGui::EndTabItem();
                    }
                    ImGui::EndTabBar();
                }
            }
            catch (const std::exception& e) { status = e.what(); }
            ImGui::TextWrapped("%s", status.c_str());
        }
        ImGui::End();
    }
};

SceneCaptureEditor::SceneCaptureEditor() = default;
SceneCaptureEditor::~SceneCaptureEditor() = default;

void SceneCaptureEditor::InitGame()
{
    GetRenderer()->SetClearColor(Vector3(.07f, .095f, .13f));
    GetRenderer()->GetLightingManager()->SetAmbientColor(Vector3(.65f,.65f,.65f));
    GetRenderer()->GetLightingManager()->SetDirectionalLight({
        .Position = Vector3(-4,8,5), .DiffuseColor = Vector3(.65f,.62f,.58f), .SpecColor = Vector3(.2f,.2f,.2f)});
    mWorkspace = std::make_unique<Workspace>(*this);
}

void SceneCaptureEditor::UpdateGame(float deltaTime)
{
    try { mWorkspace->Update(deltaTime); }
    catch (const std::exception& e) { mWorkspace->status = e.what(); }
}

void SceneCaptureEditor::ShutdownGame() { mWorkspace.reset(); }
} // namespace scene_capture_editor
