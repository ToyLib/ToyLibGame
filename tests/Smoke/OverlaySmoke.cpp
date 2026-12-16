// 実ウィンドウでメイン画面と Scene Editor の併用、再作成、終了を検証する。
#include "TestSupport.h"
#include "KitCore/GameFlow.h"
#include "KitDeveloper/DebugMonitor.h"
#include "KitStudio/StudioPaths.h"
#include "Render/RenderBackendState.h"
#include "Render/VK/VKRenderer.h"
#include <imgui.h>
#include <iostream>

namespace {
struct OverlaySmoke final : toy::Application
{
    toy::kit::GameFlow flow{this};
    toy::ImGuiSystem::PanelHandle panel;
    int frame = 0;
    int draws = 0;
    uint64_t generation = 0;

    OverlaySmoke()
    {
        toy::ImGuiSystem::Attach(*this);
        toy::kit::StudioPaths::MountProject(*GetAssetManager(), "Game/OniTaiji");
    }

    void InitGame() override
    {
        CHECK(IsDeveloperMode());
        CHECK(flow.RegisterScene<toy::kit::IScene>("Room"));
        CHECK(flow.SetInitialScene("Room"));
        flow.Update(2.f);
        if (auto* vk = dynamic_cast<toy::VKRenderer*>(GetRenderer()))
            generation = vk->GetOverlayDevice().generation;
    }

    void ToggleVolume()
    {
        SDL_Event key{};
        key.type = SDL_EVENT_KEY_DOWN;
        key.key.windowID = SDL_GetWindowID(GetSDLWindow());
        key.key.scancode = SDL_SCANCODE_F12;
        CHECK(SDL_PushEvent(&key));
    }

    void UpdateGame(float dt) override
    {
        flow.Update(dt);
        auto* gui = toy::ImGuiSystem::Get(*this);
        CHECK(gui && gui->GetDebugMonitor());
        auto* monitor = gui->GetDebugMonitor();
        switch (frame++)
        {
        case 0:
            monitor->SetEnabled(true);
            panel = gui->RegisterPanel([this] {
                CHECK(ImGui::GetIO().BackendRendererUserData);
                ImGui::Begin("Overlay smoke");
                ImGui::Text("Frame %d", frame);
                ImGui::End();
                ++draws;
            });
            flow.ToggleSceneSelector();
            CHECK(flow.IsSceneSelectorOpen());
            ToggleVolume();
            break;
        case 3:
            CHECK(draws > 0 && monitor->IsEnabled());
            flow.ToggleSceneSelector();
            flow.ToggleSceneEditor();
            CHECK(flow.IsSceneEditorOpen());
            break;
        case 6:
            CHECK(gui->HasEditorWindow() == UsesEditorWindow());
            CHECK(SDL_SetWindowSize(GetSDLWindow(), 960, 540));
            break;
        case 10:
            CHECK(SDL_SetWindowSize(GetSDLWindow(), 1024, 576));
            break;
        case 18:
            if (auto* vk = dynamic_cast<toy::VKRenderer*>(GetRenderer()))
                CHECK(vk->GetOverlayDevice().generation > generation);
            flow.ToggleSceneEditor();
            CHECK(!flow.IsSceneEditorOpen());
            panel.reset();
            monitor->SetEnabled(false);
            ToggleVolume();
            break;
        case 22:
            CHECK(!gui->HasEditorWindow());
            monitor->SetEnabled(true);
            break;
        case 26:
        {
            SDL_Event quit{};
            quit.type = SDL_EVENT_QUIT;
            CHECK(SDL_PushEvent(&quit));
            break;
        }
        }
    }

    void ShutdownGame() override { flow.Shutdown(); }
};
}

int main(int argc, char** argv)
{
    if (argc > 1) toy::RenderBackendState::Get().Set(toy::ParseRenderBackend(argv[1]));
    OverlaySmoke app;
    if (!app.Initialize()) return 1;
    app.RunLoop();
    app.Shutdown();
    CHECK(app.frame >= 27 && app.draws >= 12);
    std::cout << "OverlaySmoke passed (" << (app.UsesEditorWindow() ? "window" : "overlay") << ")\n";
}
