#include "KitEditor/SceneViewer.h"
#include "KitCore/SceneDesc.h"
#include "KitCore/IScene.h"
#include <cstdio>
#include "Engine/Core/Application.h"
#include "Engine/Runtime/InputSystem.h"
#include "Graphics/Sprite/SpriteComponent.h"
#include "Asset/Material/Texture.h"
#include "Render/IRenderer.h"
#include <imgui.h>
#include <imgui_impl_sdlrenderer3.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace toy::kit {
namespace {

constexpr int Width = 510;
constexpr int Height = 660;

// ランチャーなど、ほかの ImGui コンテキストを上書きしない。
struct ContextScope
{
    ImGuiContext* previous = ImGui::GetCurrentContext();
    ~ContextScope() { ImGui::SetCurrentContext(previous); }
};

// 編集値とプレイ中の座標は分ける。重力などで JSON から移動済みの個体も
// キャンセル時には Viewer を開いた時点の位置に戻す。
struct Session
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
        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize({Width, Height});
        ImGui::Begin("Scene Viewer", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextColored({0.40f, 0.86f, 0.80f, 1}, "SCENE VIEWER");
        ImGui::SameLine(160);
        ImGui::TextDisabled("PAUSED  /  %zu edits", edits.size());
        ImGui::SameLine(365);
        bool resume = ImGui::Button(edits.empty() ? "F10  Resume" : "F10  Discard");
        ImGui::Separator();
        ImGui::TextDisabled("     Source layout          X        Y        Z");
        ImGui::BeginChild("Layout", {0, -185});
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
            ImGui::SameLine(410);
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
                ImGui::SetNextItemWidth(76);
                ImGui::DragFloat("##axis", &xyz[i], 0.1f, 0, 0, "%.2f", ImGuiSliderFlags_NoInput);
                ImGui::SameLine();
                if (ImGui::Button("+")) xyz[i] += 0.1f;
                if (before != xyz[i]) xyz[i] = float(std::round(double(xyz[i]) * 100.0) / 100.0);
                ImGui::PopID();
            }
            Vector3 next(xyz[0], xyz[1], xyz[2]);
            if (next != p) Move(next);
            ImGui::SetNextItemWidth(150);
            ImGui::SliderFloat("Orbit", &angle, -180, 180, "%.0f");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(150);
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
        return resume;
    }
};

} // namespace

// ゲームの GL/Vulkan コンテキストには触れず、SDL のソフトウェア描画結果を
// 通常の UI スプライトとして重ねる。静止中は同じテクスチャを使い回す。
struct SceneViewer::Panel
{
    SDL_Surface* surface = SDL_CreateSurface(Width, Height, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer* renderer = surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
    ImGuiContext* context = nullptr;
    bool ready = false;
    Session session;
    Vector2 lastCursor = Vector2::Zero;
    int redrawFrames = 0;
    std::vector<unsigned char> previousPixels;
    std::shared_ptr<toy::Texture> texture = std::make_shared<toy::Texture>();

    Panel()
    {
        if (!renderer) return;
        ContextScope scope;
        context = ImGui::CreateContext();
        ImGui::SetCurrentContext(context);
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.DisplaySize = {Width, Height};
        io.Fonts->AddFontDefaultVector();
        auto& style = ImGui::GetStyle();
        style.FontSizeBase = 16;
        style.WindowPadding = {14, 12};
        style.FramePadding = {8, 5};
        style.ItemSpacing = {6, 6};
        style.Colors[ImGuiCol_WindowBg] = {0.06f, 0.08f, 0.11f, 1};
        style.Colors[ImGuiCol_Header] = {0.12f, 0.22f, 0.29f, 1};
        ready = ImGui_ImplSDLRenderer3_Init(renderer);
    }

    ~Panel()
    {
        ContextScope scope;
        if (context)
        {
            ImGui::SetCurrentContext(context);
            if (ready) ImGui_ImplSDLRenderer3_Shutdown();
            ImGui::DestroyContext(context);
        }
        if (renderer) SDL_DestroyRenderer(renderer);
        if (surface) SDL_DestroySurface(surface);
    }

    bool Draw(const SceneDesc& scene, float dt, Vector2 cursor, bool pressed, float wheel)
    {
        ContextScope scope;
        ImGui::SetCurrentContext(context);
        auto& io = ImGui::GetIO();
        io.DeltaTime = std::max(dt, 0.001f);
        io.AddMousePosEvent(cursor.x, cursor.y);
        io.AddMouseButtonEvent(0, pressed);
        if (wheel != 0) io.AddMouseWheelEvent(0, wheel);
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui::NewFrame();
        const bool resume = session.Layout(scene);
        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 15, 20, 28, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
        return resume;
    }
};

SceneViewer::SceneViewer(toy::Application* app) : UIScreen(app)
{
    SetPausesGame(true);
    SetModal(true);
    mSprite = CreateComponent<toy::SpriteComponent>(12000);
    mSprite->SetVisible(false);
    mMarker = CreateComponent<toy::SpriteComponent>(11999);
    mMarker->SetIsTopLeft(false);
    mMarker->SetVisible(false);
}

SceneViewer::~SceneViewer() = default;

void SceneViewer::Open(IScene& owner)
{
    if (mScene) return;
    if (!mPanel) mPanel = std::make_unique<Panel>();
    if (!mPanel->ready)
    {
        SDL_Log("Scene Viewer: %s", SDL_GetError());
        mPanel.reset();
        return;
    }
    mScene = owner.GetSceneDesc();
    if (!mScene) return;
    mPanel->session.owner = &owner;
    mPanel->session.view = GetApp()->GetRenderer()->GetViewMatrix();
    mPanel->redrawFrames = 3;
    if (!mMarkerTexture)
    {
        // 注視点を示すリング。地形に埋まった出現地点でも見失わない。
        unsigned char rgba[41 * 41 * 4]{};
        for (int i = 0; i < 41 * 41; ++i)
        {
            int x = i % 41 - 20, y = i / 41 - 20;
            int r = x*x + y*y;
            if (r > 9 && (r < 225 || r > 289)) continue;
            rgba[4*i] = 255;
            rgba[4*i+1] = 205;
            rgba[4*i+2] = 60;
            rgba[4*i+3] = 255;
        }
        mMarkerTexture = std::make_shared<toy::Texture>();
        if (mMarkerTexture->LoadFromMemory(rgba, 41, 41)) mMarker->SetTexture(mMarkerTexture);
        else mMarkerTexture.reset();
    }
    PushToUIStack();
}

void SceneViewer::Close()
{
    if (!mScene) return;
    auto& session = mPanel->session;
    for (const auto& [key, pos] : session.originals)
        if (auto* target = session.owner->FindPreviewTarget(*key)) target->set(pos);
    GetApp()->GetRenderer()->SetViewMatrix(session.view);
    mMarker->SetVisible(false);
    session = Session{};
    mScene = nullptr;
    mSprite->SetVisible(false);
    RemoveFromUIStack();
}

void SceneViewer::UpdateActor(float deltaTime)
{
    if (!mScene) return;
    auto* app = GetApp();
    const auto ui = app->GetRenderer()->GetUIScaleInfo();
    const float zoom = std::min({1.0f, ui.virtualW / (Width + 24), ui.virtualH / (Height + 24)});
    const Vector3 origin(12, 12, 0);
    SetPosition(origin);
    mSprite->SetScale(zoom, zoom);

    // マウスとスプライトを同じ論理座標に揃える（HiDPI・ウィンドウサイズ変更対応）。
    int w = 0, h = 0;
    SDL_GetWindowSize(app->GetSDLWindow(), &w, &h);
    const auto& mouse = app->GetInputSystem()->GetState().Mouse;
    const auto px = ui.WindowToPixels(mouse.GetPosition(), Vector2(float(w), float(h)));
    const auto pos = px ? ui.PixelsToUI(*px) : std::nullopt;
    Vector2 cursor(-1, -1);
    if (pos && HasFocus()) cursor = Vector2((pos->x - origin.x) / zoom, (pos->y - origin.y) / zoom);
    // パネルの操作がない間はソフトウェア描画を省く。
    // 入力後はスクロールやツールチップの確定まで数フレーム進める。
    const bool pressed = HasFocus() && mouse.GetButtonValue(SDL_BUTTON_LEFT);
    const float wheel = HasFocus() ? mouse.GetWheelDelta().y : 0.0f;
    if (pressed || wheel != 0 || cursor.x != mPanel->lastCursor.x || cursor.y != mPanel->lastCursor.y)
        mPanel->redrawFrames = 3;
    auto& session = mPanel->session;
    if (session.selected)
    {
        const auto target = session.Value(*session.selected);
        const float a = Math::ToRadians(session.angle);
        const auto eye = target + Vector3(std::sin(a), 0.6f, std::cos(a)) * session.distance;
        app->GetRenderer()->SetViewMatrix(Matrix4::CreateLookAt(eye, target, Vector3::UnitY));
        mMarker->SetOffset(Vector3(ui.virtualW * 0.5f, ui.virtualH * 0.5f, 0) - origin);
        mMarker->SetVisible(mMarkerTexture != nullptr);
    }
    if (mPanel->redrawFrames == 0) return;
    --mPanel->redrawFrames;
    mPanel->lastCursor = cursor;
    if (mPanel->Draw(*mScene, deltaTime, cursor, pressed, wheel))
    {
        auto* owner = session.owner;
        auto reload = std::move(session.reload);
        Close();
        if (reload) owner->ReloadFromEditor(std::move(reload));
        return;
    }

    const auto* pixels = static_cast<const unsigned char*>(mPanel->surface->pixels);
    const size_t bytes = Width * Height * 4;
    auto& previous = mPanel->previousPixels;
    if (previous.empty() || std::memcmp(pixels, previous.data(), bytes) != 0)
    {
        if (!mPanel->texture->LoadFromMemory(pixels, Width, Height))
        {
            SDL_Log("Scene Viewer: texture upload failed");
            Close();
            return;
        }
        previous.assign(pixels, pixels + bytes);
        mSprite->SetTexture(mPanel->texture);
    }
    mSprite->SetVisible(true);
}

} // namespace toy::kit
