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
    Actor* screen = nullptr;
    RenderSurfaceComponent* plane = nullptr;
    bool fit = true;
    bool horizontal = false;
    float width = 10, height = 10;
    Actor* hero = nullptr;
    MountedCapture* mounted = nullptr;
    SkeletalMeshComponent* heroMesh = nullptr;
    std::vector<std::string> bones;
    int animation = -1, idle = -1;
    static constexpr float initialHeroYaw = 180.f; // 初期のプレビュー視点に背を向ける
    float heroYaw = initialHeroYaw;
    bool controlHero = false;
    NineSliceSpriteComponent* output = nullptr;
    WeatherManager weather;
    SceneEnvironment environment;
    EnvironmentDesc defaults;
    ImGuiSystem::PanelHandle controls;
    enum class Output { World, Sprite, Both };
    Output preview = Output::World;
    bool rebuild = false;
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
        preview = draft.surface ? Output::World : Output::Sprite;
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
        rebuild = true;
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
        for (const auto& [name, index] : mesh->BoneIndices()) bones.push_back(name);
        std::sort(bones.begin(), bones.end());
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
        const bool world = preview != Output::Sprite;
        if (fit && world)
        {
            yaw = 0;
            elevation = horizontal ? 45.f : 5.f;
        }
        const float a = Math::ToRadians(yaw), b = Math::ToRadians(elevation);
        const Vector3 target = world ? screen->GetPosition() : Vector3(0, 2, 0);
        const Vector3 dir(std::sin(a)*std::cos(b), std::sin(b), std::cos(a)*std::cos(b));
        if (fit && world)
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
                screen = app.GetActorManager()->Create<Actor>();
                plane = screen->CreateComponent<RenderSurfaceComponent>();
                Mesh("ToyKit/Terrain/Field.glb", Vector3::Zero);
                CreateHero();
                Mesh("ToyKit/Models/Field/Wizard.gltf", Vector3{3, 0, 5});
                Mesh("ToyKit/Models/Hero/hero_f.gltf", Vector3{0, 0, -4});
            }
        }
        if (!output || !hero) return;
        MoveHero(deltaTime);
        auto* renderer = app.GetRenderer();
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
            // 表示先の切り替えは保存設定や撮影用テクスチャに影響させない。
            auto settings = draft;
            settings.surface = false;
            const bool water = draft.mode == CaptureMode::Water;
            fit |= !mounted || horizontal != water || width != draft.width || height != draft.height;
            horizontal = water;
            width = draft.width;
            height = draft.height;
            screen->SetPosition(horizontal ? Vector3(0, .1f, 0) : Vector3(0, height / 2, 0));
            screen->SetRotation(horizontal ? Quaternion(Vector3::UnitX, Math::ToRadians(90.f))
                                           : Quaternion(Vector3::UnitY, Math::ToRadians(180.f)));
            mounted = AttachCapture(*camera, settings);
            mounted->Bind(hero->GetHandle());
            plane->SetTexture(mounted->GetColorTexture());
            plane->SetScale(width, height);
            plane->SetFlip(draft.flipX, draft.flipY);
            plane->SetSurfaceMode(draft.material);
            plane->SetOpacity(draft.opacity);
            output->SetTexture(mounted->GetColorTexture());
            output->SetOffset(Vector3{16, 16, 0});
            float scale = std::min(300.f / draft.camera.width, 220.f / draft.camera.height);
            output->SetSize(Vector2{scale * draft.camera.width, scale * draft.camera.height});
        }
        if (mounted) mounted->attachment = draft.attachment;
        View(*renderer);
        plane->SetVisible(preview != Output::Sprite);
        output->SetVisible(preview != Output::World);
    }

    void Attachment()
    {
        auto& a = draft.attachment;
        ImGui::SeparatorText("Attachment");
        int mode = int(a.mode);
        if (ImGui::Combo("Mount", &mode, "World\0Follow Actor\0Follow Bone\0Look At\0"))
        {
            a.mode = CaptureMount(mode);
            if (a.mode == CaptureMount::FollowBone && a.bone.empty()) a.bone = "skull";
            rebuild = true;
        }
        if (ImGui::Button("Player view"))
        {
            a = {};
            a.mode = CaptureMount::FollowActor;
            a.position = Vector3(0, 3, 0);
            a.rotation = Vector3(0, 180, 0);
            a.hideTarget = true;
            draft.surface = false;
            preview = Output::Sprite;
            controlHero = true;
            rebuild = true;
        }
        if (a.mode == CaptureMount::World) return;
        ImGui::TextDisabled("Preview: Hero / Set target in Scene Layout");
        if (a.mode == CaptureMount::FollowBone)
        {
            ImGui::InputText("Bone", &a.bone);
            if (ImGui::BeginCombo("Hero bones", a.bone.c_str()))
            {
                for (const auto& bone : bones)
                    if (ImGui::Selectable(bone.c_str(), a.bone == bone)) a.bone = bone;
                ImGui::EndCombo();
            }
            if (!std::binary_search(bones.begin(), bones.end(), a.bone))
                ImGui::TextColored({1,.6f,.3f,1}, "Bone unavailable on Hero");
        }
        ImGui::DragFloat3(a.mode == CaptureMount::LookAt ? "Aim offset" : "Position offset", &a.position.x, .02f);
        ImGui::DragFloat3("Rotation offset", &a.rotation.x, .5f);
        if (a.mode != CaptureMount::LookAt)
        {
            ImGui::Checkbox("Follow position", &a.followPosition);
            ImGui::Checkbox("Follow rotation", &a.followRotation);
        }
        ImGui::Checkbox("Follow scale", &a.followScale);
        ImGui::Checkbox("Hide target", &a.hideTarget);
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
        ImGui::InputText("ID", &draft.id);
        if (ImGui::Button(opened.empty() || opened.stem() != draft.id ? "Save As" : "Save")) Save();
        ImGui::SameLine();
        if (ImGui::Button("Apply preview")) rebuild = true;
        int display = int(preview);
        if (ImGui::Combo("Preview output", &display, "World (polygon)\0Sprite\0Both\0"))
        {
            preview = Output(display);
            fit = true;
        }
        ImGui::SetItemTooltip("プレビュー専用。保存する板ポリゴンの有無は World surface で設定します。");
        if (preview != Output::Sprite && ImGui::Button("Fit surface")) fit = true;
        ImGui::SeparatorText("Capture");
        int mode = int(draft.mode);
        if (ImGui::Combo("Preset", &mode, "Fixed\0Mirror\0Water\0"))
        {
            draft.mode = CaptureMode(mode);
            if (mode != 0) draft.attachment = {};
            draft.surface = mode != 0;
            preview = draft.surface ? Output::World : Output::Sprite;
            fit = true;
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
        if (draft.mode == CaptureMode::Fixed) Attachment();
        else
        {
            dimension("Capture width", draft.area.scWidth);
            dimension("Capture height", draft.area.scHeight);
        }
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
        if (heroMesh) HeroControls();
        ImGui::SliderFloat("Orbit", &yaw, -180, 180);
        ImGui::SliderFloat("Elevation", &elevation, 1, 89);
        ImGui::SliderFloat("Distance", &distance, .25f, std::max(80.f, 2.f * std::max(width, height)));
        if (draft.mode == CaptureMode::Fixed && (draft.attachment.mode == CaptureMount::World ||
            draft.attachment.mode == CaptureMount::LookAt || !draft.attachment.followPosition || !draft.attachment.followRotation))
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
