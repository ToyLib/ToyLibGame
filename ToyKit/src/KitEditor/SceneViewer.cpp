#include "KitEditor/SceneViewer.h"
#include "KitCore/SceneDesc.h"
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

void ShowPosition(const char* type, size_t index, const Vector3& p)
{
    ImGui::TextDisabled("%02zu", index + 1);
    ImGui::SameLine(48);
    ImGui::TextUnformatted(type);
    ImGui::SameLine(215);
    ImGui::Text("%7.2f   %7.2f   %7.2f", p.x, p.y, p.z);
}

void ShowPlacement(const ScenePlacement& item, size_t index)
{
    ShowPosition(item.type.empty() ? "Player" : item.type.c_str(), index, item.position);
    const float yaw = 360.0f * std::atan2(item.rotation.y, item.rotation.w) / Math::Pi;
    if (ImGui::IsItemHovered())
    {
        ImGui::BeginTooltip();
        ImGui::Text("Yaw: %.1f deg", yaw);
        if (item.scale) ImGui::Text("Scale: %.2f", *item.scale);
        else ImGui::TextUnformatted("Scale: default");
        ImGui::EndTooltip();
    }
}

bool DrawLayout(const SceneDesc& scene)
{
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({Width, Height});
    ImGui::Begin("Scene Viewer", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextColored({0.40f, 0.86f, 0.80f, 1}, "SCENE VIEWER");
    ImGui::SameLine(180);
    ImGui::TextDisabled("PAUSED   /   READ ONLY");
    ImGui::SameLine(390);
    const bool resume = ImGui::Button("F10  Resume");
    ImGui::Separator();
    ImGui::TextDisabled("Source layout");
    ImGui::SameLine(215);
    ImGui::TextDisabled("     X         Y         Z");
    ImGui::BeginChild("Layout", {0, -32});
    if (scene.player) ShowPlacement(*scene.player, 0);
    const auto group = [](const char* label, const std::vector<ScenePlacement>& items, bool open)
    {
        const auto title = std::string(label) + "  (" + std::to_string(items.size()) + ")";
        if (ImGui::CollapsingHeader(title.c_str(), open ? ImGuiTreeNodeFlags_DefaultOpen : 0))
            for (size_t i = 0; i < items.size(); ++i) ShowPlacement(items[i], i);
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
                ShowPosition(spawner.type.c_str(), j, point.position);
                ImGui::TextDisabled("     Max %zu    Radius %.1f    Respawn %.1fs", point.maxAlive,
                                    point.radius, point.respawnDelaySec.value_or(spawner.respawnDelaySec));
            }
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::Separator();
    ImGui::TextDisabled("Before difficulty scaling  /  Hover XYZ for details");
    ImGui::End();
    return resume;
}

} // namespace

// ゲームの GL/Vulkan コンテキストには触れず、SDL のソフトウェア描画結果を
// 通常の UI スプライトとして重ねる。静止中は同じテクスチャを使い回す。
struct SceneViewer::Panel
{
    SDL_Surface* surface = SDL_CreateSurface(Width, Height, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer* renderer = surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
    ImGuiContext* context = nullptr;
    bool ready = false;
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
        const bool resume = DrawLayout(scene);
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
}

SceneViewer::~SceneViewer() = default;

void SceneViewer::Open(const SceneDesc& scene)
{
    if (mScene) return;
    if (!mPanel) mPanel = std::make_unique<Panel>();
    if (!mPanel->ready)
    {
        SDL_Log("Scene Viewer: %s", SDL_GetError());
        mPanel.reset();
        return;
    }
    mPanel->redrawFrames = 3;
    mScene = &scene;
    PushToUIStack();
}

void SceneViewer::Close()
{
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
    // 読み取り専用なので、操作がない間はソフトウェア描画も省く。
    // 入力後はスクロールやツールチップの確定まで数フレーム進める。
    const bool pressed = HasFocus() && mouse.GetButtonValue(SDL_BUTTON_LEFT);
    const float wheel = HasFocus() ? mouse.GetWheelDelta().y : 0.0f;
    if (pressed || wheel != 0 || cursor.x != mPanel->lastCursor.x || cursor.y != mPanel->lastCursor.y)
        mPanel->redrawFrames = 3;
    if (mPanel->redrawFrames == 0) return;
    --mPanel->redrawFrames;
    mPanel->lastCursor = cursor;
    if (mPanel->Draw(*mScene, deltaTime, cursor, pressed, wheel))
    {
        Close();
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
