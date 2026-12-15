#pragma once

#include <SDL3/SDL_events.h>
#include <functional>
#include <memory>
#include <vector>
#include <string>

namespace toy {

class Application;

//=============================================================================
// ImGuiSystem
//  開発用パネルを登録順に同じ ImGui フレームで描画する。
//  登録はメインスレッドで行う。返されたハンドルを破棄するとパネルの登録も解除される。
//=============================================================================
class ImGuiSystem
{
public:
    using DrawPanel = std::function<void()>;
    using PanelHandle = std::shared_ptr<const DrawPanel>;

    explicit ImGuiSystem(Application& app);
    ~ImGuiSystem();

    // 最初のパネルを描画する前に、標準フォントにない文字用のフォントを指定する。
    void SetPanelFallbackFont(const std::string& path) { mPanelFallbackFont = path; }
    [[nodiscard]] PanelHandle RegisterPanel(DrawPanel draw);

    // 外部ウィンドウを閉じたときは各ツール自身にプレビュー解除等を任せる。
    [[nodiscard]] PanelHandle RegisterEditorPanel(std::string title, DrawPanel draw, DrawPanel close);
    bool HasEditorWindow() const { return bool(mEditor); }

    // 直前のフレームで ImGui が必要とした入力。ゲームの停止・入力制御は呼び出し側が決める。
    bool WantsMouse() const;
    bool WantsKeyboard() const;

    // 現在の ImGui コンテキストにゲーム内ツール共通のフォントと配色を設定する。
    static void ConfigureContext(const std::string& font = {});

private:
    friend class Application;
    friend class IRenderer;
    void Submit();
    void PrepareInput();
    bool ProcessEvent(const SDL_Event& event);
    void Render();
    void Shutdown();

    struct EditorPanel
    {
        std::string title;
        std::weak_ptr<const DrawPanel> draw;
        DrawPanel close;
    };
    struct EditorWindow;
    std::unique_ptr<EditorWindow> mEditor;
    std::vector<EditorPanel> mTools;
    std::weak_ptr<const DrawPanel> mActiveTool;
    bool mFallback { false };
    void RenderEditor();
    bool mVolumeOpen { false };
    void RenderVolume();

    struct Backend;
    Application& mApp;
    std::vector<std::weak_ptr<const DrawPanel>> mPanels;
    std::string mPanelFallbackFont;
    std::unique_ptr<Backend> mBackend;
};

} // namespace toy
