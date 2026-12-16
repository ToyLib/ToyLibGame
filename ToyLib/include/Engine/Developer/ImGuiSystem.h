#pragma once

#include "Render/IRenderOverlay.h"
#include <SDL3/SDL_events.h>
#include <functional>
#include <memory>
#include <vector>
#include <string>

namespace toy {

class Application;

//=============================================================================
// ImGuiSystem
//  ゲーム画面では登録順に全パネルを描画し、外部ウィンドウでは選択中のツールだけを描画する。
//  登録はメインスレッドで行う。最後の PanelHandle を手放すと登録が解除される。
//=============================================================================
class ImGuiSystem : public IRenderOverlay
{
public:
    using DrawPanel = std::function<void()>;
    using PanelHandle = std::shared_ptr<const DrawPanel>;

    explicit ImGuiSystem(Application& app);
    ~ImGuiSystem() override;

    // 最初のパネルを描画する前に、標準フォントにない文字用のフォントを指定する。
    void SetPanelFallbackFont(const std::string& path) { mPanelFallbackFont = path; }
    [[nodiscard]] PanelHandle RegisterPanel(DrawPanel draw);

    // 全ツールで共有する外部ウィンドウのタイトル。空文字列で既定値に戻す。
    void SetEditorWindowTitle(const std::string& title);

    // draw と close は両方必須。外部ウィンドウの終了要求時に登録中の各ツールの close を呼ぶ。
    // ゲーム画面に表示する場合は draw のみを使う。ハンドルの破棄では close は呼ばれない。
    [[nodiscard]] PanelHandle RegisterEditorPanel(std::string title, DrawPanel draw, DrawPanel close);
    bool HasEditorWindow() const { return bool(mEditor); }

    // 直前のフレームで ImGui が必要とした入力。ゲームの停止・入力制御は呼び出し側が決める。
    bool WantsMouse() const;
    bool WantsKeyboard() const;

    // 現在の ImGui コンテキストにゲーム内ツール共通のフォントと配色を設定する。
    static void ConfigureContext(const std::string& font = {});

private:
    friend class Application;
    void Submit() override;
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
    std::string mEditorWindowTitle { "Editor" };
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
