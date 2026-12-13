#include "Engine/Debug/ImGuiSystem.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/Actor.h"
#include "Graphics/Sprite/SpriteComponent.h"
#include "Render/IRenderer.h"
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <algorithm>
#include <cstring>

namespace toy {
namespace {

// ランチャーや独自のコンテキストを持つツールと共存する。
struct ContextScope
{
    ImGuiContext* previous = ImGui::GetCurrentContext();
    ~ContextScope() { ImGui::SetCurrentContext(previous); }
};

} // namespace

void ImGuiSystem::ConfigureContext()
{
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.Fonts->AddFontDefaultVector();
    auto& style = ImGui::GetStyle();
    style.FontSizeBase = 16;
    style.WindowPadding = {14, 12};
    style.FramePadding = {8, 5};
    style.ItemSpacing = {6, 6};
    style.Colors[ImGuiCol_WindowBg] = {0.06f, 0.08f, 0.11f, 1};
    style.Colors[ImGuiCol_Header] = {0.12f, 0.22f, 0.29f, 1};
}

// 暫定の描画バックエンド。SDL のウィンドウ座標で描画し、GL / Vulkan 共通の
// UI スプライトとして合成する。ゲームの Actor 更新やポーズ状態には依存しない。
struct ImGuiSystem::Backend
{
    ImGuiContext* context = nullptr;
    SDL_Surface* surface = nullptr;
    SDL_Renderer* renderer = nullptr;
    bool platformReady = false;
    bool mouse = false;
    bool keyboard = false;
    Actor overlay;
    SpriteComponent* sprite;
    std::shared_ptr<Texture> texture = std::make_shared<Texture>();
    std::vector<unsigned char> previous;

    explicit Backend(Application& app) : overlay(&app)
    {
        sprite = overlay.CreateComponent<SpriteComponent>(1000000);
        sprite->SetVisible(false);
        ContextScope scope;
        context = ImGui::CreateContext();
        ImGui::SetCurrentContext(context);
        ImGuiSystem::ConfigureContext();
        platformReady = ImGui_ImplSDL3_InitForOther(app.GetSDLWindow());
    }

    ~Backend()
    {
        ContextScope scope;
        ImGui::SetCurrentContext(context);
        ReleaseSurface();
        if (platformReady) ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext(context);
    }

    void ReleaseSurface()
    {
        if (renderer)
        {
            ImGui_ImplSDLRenderer3_Shutdown();
            SDL_DestroyRenderer(renderer);
            renderer = nullptr;
        }
        if (surface) SDL_DestroySurface(surface);
        surface = nullptr;
        previous.clear();
    }

    bool Resize(int w, int h)
    {
        if (renderer && surface->w == w && surface->h == h) return true;
        ReleaseSurface();
        surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
        if (!surface) return false;
        auto* next = SDL_CreateSoftwareRenderer(surface);
        if (!next) return false;
        if (!ImGui_ImplSDLRenderer3_Init(next))
        {
            SDL_DestroyRenderer(next);
            return false;
        }
        renderer = next;
        return true;
    }

    void Present(const UIScaleInfo& ui)
    {
        auto* data = ImGui::GetDrawData();
        if (!data || !data->TotalVtxCount || ui.scale <= 0) return;
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(data, renderer);
        SDL_RenderPresent(renderer);

        // 内容が静止している間は GPU の画像を再作成しない。
        auto* pixels = static_cast<const unsigned char*>(surface->pixels);
        const size_t bytes = size_t(surface->w) * surface->h * 4;
        if (previous.size() != bytes || std::memcmp(previous.data(), pixels, bytes) != 0)
        {
            if (!texture->LoadFromMemory(pixels, surface->w, surface->h))
            {
                previous.clear();
                SDL_Log("ImGuiSystem: texture upload failed");
                return;
            }
            previous.assign(pixels, pixels + bytes);
            sprite->SetTexture(texture);
        }
        // SDL の入力と同じ原点・サイズになるように仮想 UI の余白と倍率を打ち消す。
        sprite->SetOffset(Vector3(-ui.offsetX / ui.scale, -ui.offsetY / ui.scale, 0));
        sprite->SetScale(ui.screenW / (surface->w * ui.scale), ui.screenH / (surface->h * ui.scale));
        sprite->SetVisible(true);
    }
};

ImGuiSystem::ImGuiSystem(Application& app) : mApp(app) {}
ImGuiSystem::~ImGuiSystem() = default;

ImGuiSystem::PanelHandle ImGuiSystem::RegisterPanel(DrawPanel draw)
{
    if (!draw) return {};
    auto handle = std::make_shared<const DrawPanel>(std::move(draw));
    mPanels.emplace_back(handle);
    return handle;
}

void ImGuiSystem::PrepareInput()
{
    std::erase_if(mPanels, [](const auto& panel) { return panel.expired(); });
    if (mPanels.empty())
    {
        mBackend.reset();
        return;
    }
    if (!mBackend) mBackend = std::make_unique<Backend>(mApp);
}

void ImGuiSystem::ProcessEvent(const SDL_Event& event)
{
    if (!mBackend || !mBackend->platformReady) return;
    ContextScope scope;
    ImGui::SetCurrentContext(mBackend->context);
    ImGui_ImplSDL3_ProcessEvent(&event);
}

void ImGuiSystem::Render()
{
    if (!mBackend) return;
    auto& backend = *mBackend;
    backend.sprite->SetVisible(false);
    backend.mouse = backend.keyboard = false;
    if (!backend.platformReady) return;

    ContextScope scope;
    ImGui::SetCurrentContext(backend.context);
    ImGui_ImplSDL3_NewFrame();
    auto& io = ImGui::GetIO();
    if (io.DisplaySize.x <= 0 || io.DisplaySize.y <= 0) return;
    if (!backend.Resize(int(io.DisplaySize.x), int(io.DisplaySize.y)))
    {
        SDL_Log("ImGuiSystem: %s", SDL_GetError());
        return;
    }
    io.DisplayFramebufferScale = {1, 1};
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui::NewFrame();

    // コールバック中に追加されたパネルは次フレームから。解除済みのものは呼ばない。
    const auto panels = mPanels;
    for (const auto& panel : panels)
        if (auto draw = panel.lock()) (*draw)();

    ImGui::Render();
    backend.mouse = io.WantCaptureMouse;
    backend.keyboard = io.WantCaptureKeyboard;
    backend.Present(mApp.GetRenderer()->GetUIScaleInfo());
}

bool ImGuiSystem::WantsMouse() const { return mBackend && mBackend->mouse; }
bool ImGuiSystem::WantsKeyboard() const { return mBackend && mBackend->keyboard; }

void ImGuiSystem::Shutdown()
{
    mPanels.clear();
    mBackend.reset();
}

} // namespace toy
