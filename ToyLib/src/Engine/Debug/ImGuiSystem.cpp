#include "Engine/Debug/ImGuiSystem.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <algorithm>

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

struct ImGuiSystem::Backend
{
    IRenderer& renderer;
    ImGuiContext* context = nullptr;
    bool platformReady = false;
    bool ready = false;
    bool mouse = false;
    bool keyboard = false;

    explicit Backend(Application& app) : renderer(*app.GetRenderer())
    {
        ContextScope scope;
        context = ImGui::CreateContext();
        ImGui::SetCurrentContext(context);
        ImGuiSystem::ConfigureContext();
        platformReady = ImGui_ImplSDL3_InitForOther(app.GetSDLWindow());
        ready = platformReady && renderer.InitImGui();
        if (!ready) SDL_Log("ImGuiSystem: backend initialization failed: %s", SDL_GetError());
    }

    ~Backend()
    {
        ContextScope scope;
        ImGui::SetCurrentContext(context);
        if (ready) renderer.ShutdownImGui();
        if (platformReady) ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext(context);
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
    backend.mouse = backend.keyboard = false;
    if (!backend.ready) return;

    ContextScope scope;
    ImGui::SetCurrentContext(backend.context);
    backend.renderer.BeginImGuiFrame();
    ImGui_ImplSDL3_NewFrame();
    auto& io = ImGui::GetIO();
    // HiDPI の倍率は SDL3 バックエンドが設定する。
    ImGui::NewFrame();

    // コールバック中に追加されたパネルは次フレームから。解除済みのものは呼ばない。
    const auto panels = mPanels;
    for (const auto& panel : panels)
        if (auto draw = panel.lock()) (*draw)();

    ImGui::Render();
    backend.mouse = io.WantCaptureMouse;
    backend.keyboard = io.WantCaptureKeyboard;
}

// カメラ変更などをゲーム描画前に確定し、描画コマンドだけを最終パスで発行する。
void ImGuiSystem::Submit()
{
    if (!mBackend || !mBackend->ready) return;
    ContextScope scope;
    ImGui::SetCurrentContext(mBackend->context);
    auto* data = ImGui::GetDrawData();
    if (data && data->TotalVtxCount) mBackend->renderer.DrawImGui();
}

bool ImGuiSystem::WantsMouse() const { return mBackend && mBackend->mouse; }
bool ImGuiSystem::WantsKeyboard() const { return mBackend && mBackend->keyboard; }

void ImGuiSystem::Shutdown()
{
    mPanels.clear();
    mBackend.reset();
}

} // namespace toy
