#include "Entry.h"
#include "Common/Project.h"
#include "KitEditor/EditorPanel.h"
#include "KitEditor/Environment/LightingEditor.h"
#include "KitScene/SceneEnvironment.h"
#include "Environment/WeatherManager.h"
#include "KitObject/SceneCaptureData.h"
#include "ToyLib.h"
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
    Actor* screen = nullptr;
    RenderSurfaceComponent* plane = nullptr;
    bool fit = true;
    bool horizontal = false;
    float width = 10, height = 10;
    Actor* hero = nullptr;
    MountedCapture* mounted = nullptr;
    SkeletalMeshComponent* heroMesh = nullptr;
    int animation = -1, idle = -1;
    static constexpr float initialHeroYaw = 180.f; // 初期のプレビュー視点に背を向ける
    float heroYaw = initialHeroYaw;
    bool controlHero = false;
    WeatherManager weather;
    SceneEnvironment environment;
    EnvironmentDesc defaults;
    ImGuiSystem::PanelHandle controls;
    bool flat = false;
    int pixelsX = 0, pixelsY = 0;
    bool rebuild = false, refreshFrame = false;
    float panelFraction = 0;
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
        flat = !draft.surface;
        fit = true;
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
        opened = file;
        original = CaptureJson(draft);
        Refresh();
        status = "Saved " + draft.id;
    }

    void CreateHero()
    {
        auto mesh = app.GetAssetManager()->GetMesh("ToyKit/Models/Hero/hero_m.gltf");
        if (!mesh) throw std::runtime_error("Missing preview Hero");
        hero = app.GetActorManager()->Create<Actor>();
        hero->SetPosition(Vector3(-3, 0, 4));
        heroMesh = hero->CreateComponent<SkeletalMeshComponent>();
        heroMesh->SetMesh(mesh);
        // 標準 Toby と同じ補正でモデルの正面を Actor の +Z に合わせる。
        heroMesh->SetYawOffset(Math::ToRadians(180.f));
        const auto& clips = mesh->GetAnimationClips();
        for (size_t i = 0; i < clips.size(); ++i)
            if (clips[i].mName.ends_with("standSS")) idle = int(i);
        PlayIdle();
    }

    void PlayIdle()
    {
        animation = idle;
        if (idle >= 0) heroMesh->SetAnimID(idle, true);
    }

    void MoveHero(float dt)
    {
        const auto& input = app.GetInputSystem()->GetState();
        Vector3 move = Vector3::Zero;
        if (controlHero && SDL_GetKeyboardFocus() == app.GetSDLWindow())
        {
            const auto& k = input.Keyboard;
            move.z = k.GetKeyValue(SDL_SCANCODE_W) - k.GetKeyValue(SDL_SCANCODE_S);
            move.x = k.GetKeyValue(SDL_SCANCODE_D) - k.GetKeyValue(SDL_SCANCODE_A);
            if (input.Mouse.GetButtonValue(SDL_BUTTON_RIGHT))
                heroYaw += input.Mouse.GetDelta().x * .35f;
        }
        hero->SetRotation(Quaternion(Vector3::UnitY, Math::ToRadians(heroYaw)));
        if (move.LengthSq() > 0)
            hero->SetPosition(hero->GetPosition() + Vector3::Transform(Vector3::Normalize(move),
                hero->GetRotation()) * (dt * 5.f));
    }

    void View(IRenderer& renderer)
    {
        const Vector3 target = horizontal ? Vector3(0, .1f, 0) : Vector3(0, height / 2, 0);
        if (fit)
        {
            yaw = 0;
            elevation = horizontal ? 45.f : 5.f;
        }
        const float a = Math::ToRadians(yaw), b = Math::ToRadians(elevation);
        const Vector3 dir(std::sin(a)*std::cos(b), std::sin(b), std::cos(a)*std::cos(b));
        if (fit)
        {
            // 手前の辺までの奥行きを加え、四隅に余白を確保する。
            const auto proj = renderer.GetProjectionMatrix();
            const float vertical = horizontal ? std::sin(b) : std::cos(b);
            const float depth = horizontal ? std::cos(b) : std::sin(b);
            distance = .5f * height * depth + 1.15f * .5f *
                std::max(width * std::abs(proj.mat[0][0]), height * vertical * std::abs(proj.mat[1][1]));
            distance = std::max(.25f, distance);
            fit = false;
        }
        renderer.SetViewMatrix(Matrix4::CreateLookAt(target + dir * distance, target, Vector3::UnitY));
        renderer.SetMainViewOnly(flat ? plane : nullptr);
        draft.ApplySurface(*plane);
        if (flat)
        {
            // 主画面のみに正対した面を置き、撮影用の視点とシーンは 3D 表示時と共有する。
            const auto view = renderer.GetInvViewMatrix();
            const auto proj = renderer.GetProjectionMatrix();
            const float aspect = float(pixelsX) / pixelsY;
            const float h = 1.8f / std::max(std::abs(proj.mat[1][1]),
                aspect * std::abs(proj.mat[0][0]) / (1.f - panelFraction));
            screen->SetPosition(view.GetTranslation() + view.GetZAxis() -
                view.GetXAxis() * (panelFraction / proj.mat[0][0]));
            screen->SetRotation(Quaternion::CreateFromMatrix(view));
            plane->SetScale(h * aspect, h);
        }
        else
        {
            screen->SetPosition(target);
            screen->SetRotation(horizontal ? Quaternion(Vector3::UnitX, Math::ToRadians(90.f))
                                           : Quaternion(Vector3::UnitY, Math::ToRadians(180.f)));
        }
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
            if (!screen)
            {
                screen = app.GetActorManager()->Create<Actor>();
                plane = screen->CreateComponent<RenderSurfaceComponent>();
                Mesh("ToyKit/Terrain/Field.glb", Vector3::Zero);
                CreateHero();
                Mesh("ToyKit/Models/Field/Wizard.gltf", Vector3{3, 0, 5});
                Mesh("ToyKit/Models/Hero/hero_f.gltf", Vector3{0, 0, -4});
            }
        }
        if (!screen || !hero) return;
        MoveHero(deltaTime);
        auto* renderer = app.GetRenderer();
        const auto& c = draft.camera;
        const bool water = draft.mode == CaptureMode::Water;
        fit |= horizontal != water || width != draft.width || height != draft.height;
        horizontal = water;
        width = draft.width;
        height = draft.height;
        if (rebuild || pixelsX != c.width || pixelsY != c.height)
        {
            rebuild = false;
            refreshFrame = true;
            if (camera)
            {
                renderer->WaitIdle();
                camera->DestroyActor();
            }
            camera = app.GetActorManager()->Create<Actor>();
            camera->SetPosition(fixedPosition);
            camera->SetRotation(Quaternion::FromEulerDegrees(fixedRotation));
            auto settings = draft;
            settings.surface = false;
            mounted = AttachCapture(*camera, settings);
            mounted->Bind(hero->GetHandle());
            plane->SetTexture(mounted->GetColorTexture());
            pixelsX = c.width;
            pixelsY = c.height;
        }
        // 低い更新頻度でも編集したフレームは即時に撮影する。
        mounted->SetLens(c.fov, std::exchange(refreshFrame, false) ? 0.f : c.updateHz);
        mounted->SetCaptureMode(draft.mode);
        mounted->SetSurfaceInfo(draft.area);
        if (draft.attachment.mode == CaptureMount::World)
        {
            if (draft.mode == CaptureMode::Fixed)
            {
                camera->SetPosition(fixedPosition);
                camera->SetRotation(Quaternion::FromEulerDegrees(fixedRotation));
            }
            else
            {
                camera->SetPosition(water ? Vector3(0, .1f, 0) : Vector3(0, height / 2, 0));
                camera->SetRotation(water ? Quaternion(Vector3::UnitX, Math::ToRadians(90.f)) : Quaternion::Identity);
            }
        }
        View(*renderer);
    }

    void HeroControls()
    {
        ImGui::SeparatorText("Preview Hero");
        ImGui::Checkbox("WASD + right drag to turn", &controlHero);
        ImGui::SetItemTooltip("メイン画面をクリックして操作します。");
        auto position = hero->GetPosition();
        if (ImGui::DragFloat3("Hero position", &position.x, .05f)) hero->SetPosition(position);
        ImGui::DragFloat("Hero yaw", &heroYaw, .5f);
        float scale = hero->GetScale();
        if (ImGui::DragFloat("Hero scale", &scale, .01f, .01f, 10, "%.2f", ImGuiSliderFlags_AlwaysClamp))
            hero->SetScale(scale);
        const auto& clips = heroMesh->GetMesh()->GetAnimationClips();
        auto label = [&](int index) { return index == idle ? "Idle (standSS)" : clips[index].mName.c_str(); };
        if (ImGui::BeginCombo("Animation", animation >= 0 ? label(animation) : "Bind pose"))
        {
            for (size_t i = 0; i < clips.size(); ++i)
                if (ImGui::Selectable(label(int(i)), animation == int(i)))
                {
                    animation = int(i);
                    heroMesh->SetAnimID(animation, true);
                }
            ImGui::EndCombo();
        }
        if (ImGui::Button("Reset Hero"))
        {
            hero->SetPosition(Vector3(-3, 0, 4));
            hero->SetScale(1);
            heroYaw = initialHeroYaw;
            PlayIdle();
        }
    }

    void Inspector()
    {
        ImGui::SetNextItemWidth(-105);
        ImGui::InputText("##ID", &draft.id);
        ImGui::SetItemTooltip("Asset ID");
        ImGui::SameLine();
        if (ImGui::Button(opened.empty() || opened.stem() != draft.id ? "Save As" : "Save", {-1, 0})) Save();
        if (!status.empty() && (!status.starts_with("Saved ") || original == CaptureJson(draft)))
            ImGui::TextWrapped("%s", status.c_str());

        ImGui::SeparatorText("Preview");
        if (ImGui::RadioButton("2D", flat)) flat = true;
        ImGui::SameLine();
        if (ImGui::RadioButton("3D", !flat)) { flat = false; fit = true; }
        if (!flat)
        {
            ImGui::SameLine();
            if (ImGui::SmallButton("Fit")) fit = true;
        }

        constexpr auto clamp = ImGuiSliderFlags_AlwaysClamp;
        constexpr auto open = ImGuiTreeNodeFlags_DefaultOpen;
        auto& c = draft.camera;
        const bool attached = draft.attachment.mode != CaptureMount::World;
        if (ImGui::CollapsingHeader("Capture", open))
        {
            int mode = int(draft.mode);
            ImGui::BeginDisabled(attached);
            if (ImGui::Combo("Mode##capture", &mode, "Fixed\0Mirror\0Water\0"))
            {
                draft.mode = CaptureMode(mode);
                refreshFrame = true;
            }
            ImGui::EndDisabled();
            if (attached) ImGui::TextDisabled("Fixed camera / existing attachment");
            int size[] = {c.width, c.height};
            if (ImGui::DragInt2("Resolution", size, 1, 1, 4096, "%d", clamp))
            {
                c.width = size[0];
                c.height = size[1];
            }
            if (draft.mode == CaptureMode::Mirror)
                refreshFrame |= ImGui::DragFloat("Mirror span", &draft.area.scHeight, .1f, .01f, 10000, "%.2f", clamp);
            else
                refreshFrame |= ImGui::SliderFloat("FOV", &c.fov, 1, 179, "%.1f", clamp);
            refreshFrame |= ImGui::DragFloat("Update Hz", &c.updateHz, 1, 0, 240, "%.1f", clamp);
            ImGui::SetItemTooltip("0 で毎フレーム更新");
        }
        if (ImGui::CollapsingHeader("Surface", open))
        {
            int material = int(draft.material);
            if (ImGui::Combo("Mode##surface", &material, "Plain\0Monitor\0Mirror\0Water\0"))
                draft.material = SurfaceMode(material);
            if (!flat)
            {
                float size[] = {draft.width, draft.height};
                if (ImGui::DragFloat2("Size", size, .1f, .01f, 10000, "%.2f", clamp))
                {
                    draft.width = size[0];
                    draft.height = size[1];
                }
            }
            ImGui::SliderFloat("Opacity", &draft.opacity, 0, 1, "%.2f", clamp);
            ImGui::ColorEdit3("Tint", &draft.tint.x, ImGuiColorEditFlags_Float);
            if (draft.material == SurfaceMode::Monitor)
                ImGui::SliderFloat("Scanlines", &draft.scanlineStrength, 0, 1, "%.2f", clamp);
            ImGui::Checkbox("Flip X", &draft.flipX);
            ImGui::SameLine();
            ImGui::Checkbox("Flip Y", &draft.flipY);
        }
        if (ImGui::CollapsingHeader("Environment"))
        {
            ImGui::PushID("Environment");
            if (ImGui::Button("Reset environment")) ResetEnvironment();
            LightingEditor::DrawPreview(app, environment);
            ImGui::PopID();
        }
        if (ImGui::CollapsingHeader("Preview Scene"))
        {
            ImGui::TextDisabled("Preview only / not saved");
            if (draft.mode == CaptureMode::Fixed && !attached)
            {
                refreshFrame |= ImGui::DragFloat3("Camera position", &fixedPosition.x, .1f);
                refreshFrame |= ImGui::DragFloat3("Camera angles", &fixedRotation.x, 1);
            }
            if (!flat || draft.mode != CaptureMode::Fixed)
            {
                ImGui::SliderFloat("Orbit", &yaw, -85, 85);
                ImGui::SliderFloat("Elevation", &elevation, 1, 89);
                ImGui::SliderFloat("Distance", &distance, .25f, std::max(80.f, 2.f * std::max(width, height)));
            }
            if (heroMesh) HeroControls();
        }
    }

    void Panel()
    {
        panelFraction = 0;
        if (!ImGuiSystem::Get(app)->HasEditorWindow())
        {
            auto size = ImGui::GetIO().DisplaySize;
            float width = std::min(440.f, size.x * .48f);
            if (size.x > 0) panelFraction = width / size.x;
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
                if (ImGui::BeginCombo("Asset", opened.empty() ? "New" : draft.id.c_str()))
                {
                    for (const auto& file : files)
                        if (ImGui::Selectable(file.c_str())) choice = file;
                    ImGui::EndCombo();
                }
                bool fresh = ImGui::Button("New");
                ImGui::EndDisabled();
                if (fresh) Load({});
                if (!choice.empty()) Load(project.Paths().Resolve(choice));
                if (screen) Inspector();
                else ImGui::TextWrapped("Select a Studio project.");
            }
            catch (const std::exception& e) { status = e.what(); ImGui::TextWrapped("%s", status.c_str()); }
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
