#pragma once

#include <SDL3/SDL_events.h>
#include <functional>
#include <memory>
#include <vector>

namespace toy {

class Application;

// ゲーム内の開発用パネルを登録順に同じ ImGui フレームで描画する。
// パネルはメインスレッド上で登録し、所有者がハンドルを破棄すると自動で解除される。
class ImGuiSystem
{
public:
    using DrawPanel = std::function<void()>;
    using PanelHandle = std::shared_ptr<const DrawPanel>;

    explicit ImGuiSystem(Application& app);
    ~ImGuiSystem();

    [[nodiscard]] PanelHandle RegisterPanel(DrawPanel draw);

    // 直前のフレームで ImGui が必要とした入力。ゲームの停止・入力制御は呼び出し側が決める。
    bool WantsMouse() const;
    bool WantsKeyboard() const;

    // 現在の ImGui コンテキストにゲーム内ツール共通のフォントと配色を設定する。
    static void ConfigureContext();

private:
    friend class Application;
    friend class IRenderer;
    void Submit();
    void PrepareInput();
    void ProcessEvent(const SDL_Event& event);
    void Render();
    void Shutdown();

    struct Backend;
    Application& mApp;
    std::vector<std::weak_ptr<const DrawPanel>> mPanels;
    std::unique_ptr<Backend> mBackend;
};

} // namespace toy
