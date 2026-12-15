#pragma once

#include "Engine/Developer/DebugStats.h"

#include <SDL3/SDL.h>
#include <vector>
#include <memory>
#include <string>

namespace toy {


class Application
{
public:
    Application();
    virtual ~Application();
    
    // アプリ全体の初期化（SDL, Renderer, 各Subsystem 初期化）
    bool Initialize();
    
    // メインループ（ProcessInput → UpdateFrame → Draw）
    void RunLoop();
    
    // 全解放
    void Shutdown();
    
    //-----------------------------------------
    // Actor 管理
    //-----------------------------------------
    void AddActor(std::unique_ptr<class Actor> a);
    
    template <typename T, typename... Args>
    T* CreateActor(Args&&... args)
    {
        auto actor = std::make_unique<T>(this, std::forward<Args>(args)...);
        T* rawPtr = actor.get();
        AddActor(std::move(actor));
        return rawPtr;
    }
    
    void DestroyActor(class Actor* actor);
    
    //-----------------------------------------
    // システム取得
    //-----------------------------------------
    class IRenderer*       GetRenderer()        const { return mRenderer.get(); }
    class PhysWorld*       GetPhysWorld()       const { return mPhysWorld.get(); }
    class AssetManager*    GetAssetManager()    const { return mAssetManager.get(); }
    class AssetManager*    GetSysAssetManager() const { return mSystemAssetManager.get(); }
    class SoundMixer*      GetSoundMixer()      const { return mSoundMixer.get(); }
    class InputSystem*     GetInputSystem()     const { return mInputSys.get(); }
    class TimeOfDaySystem* GetTimeOfDaySystem() const { return mTimeOfDaySys.get(); }
    class CameraManager*   GetCameraManager()   const { return mCameraManager.get(); }
    void SetSceneEnvironment(class SceneEnvironment* env);
    const SceneEnvironment* GetSceneEnvironment() const { return mSceneEnvironment; }
    class LightingEditor*  GetLightingEditor() const { return mLightingEditor.get(); }
    class DebugMonitor*    GetDebugMonitor()   const { return mDebugMonitor.get(); }
    class ImGuiSystem*     GetImGuiSystem()    const { return mImGuiSystem.get(); }
    class UIStack*         GetUIStack()         const { return mUIStack.get(); }
    
    float GetTimeSconds() const { return SDL_GetTicks() * 0.001f; }
    
    //-----------------------------------------
    // ウィンドウ操作
    //-----------------------------------------
    bool IsFullScreen() const { return mIsFullScreen; }
    void SetFullscreen(bool enable);
    void ToggleFullscreen();
    
    //-----------------------------------------
    // デバッグ情報
    //-----------------------------------------
    DebugStats&       GetDebugStats()        { return mDebugStats; }
    const DebugStats& GetDebugStats()  const { return mDebugStats; }
    // ProcessInput 内で扱ったキーは、このフレームの標準処理に渡さない。
    void ConsumeEnvironmentShortcut() { mEnvironmentShortcutConsumed = true; }
    bool UsesEditorWindow() const { return mDeveloperMode && mEditorWindow; }
    bool IsDeveloperMode()             const { return mDeveloperMode; }
    void SetDeveloperMode(bool enabled)      { mDeveloperMode = enabled; }
    bool GetVisibleDebugWire()         const { return mVisibleDebugWire; }
    void SetVisibleDebuWire(const bool b)    { mVisibleDebugWire = b; }
    
    SDL_Window* GetSDLWindow() const { return mWindow; }
    const SDL_GLContext GetGLContext() const { return mGLContext; }
    
protected:
    //-----------------------------------------
    // ゲーム側でオーバーライドするフック関数
    //-----------------------------------------
    virtual void UpdateGame(float deltaTime) { }
    // nullptr の場合は "ToyLib Game" を使用する。
    virtual const char* GetGameWindowTitle() const { return nullptr; }
    virtual bool UsesEnvironmentShortcut() const { return true; }
    virtual void InitGame() {}
    virtual void ShutdownGame() {}
    virtual void ProcessInput(const struct InputState& input) {}

    void InitAssetManager(const std::string& path);
    
private:
    //-----------------------------------------
    // 内部処理（ゲームループ関連）
    //-----------------------------------------
    void LoadData();
    void UnloadData();
    void ProcessInput();
    void UpdateFrame();
    void Draw();

    //-----------------------------------------
    // ウィンドウ／アプリ設定
    //-----------------------------------------
    std::string mSystemAssetPath  { "ToyLib/Assets/" };
    bool  mIsFullScreen           { false };  // フルスクリーン状態

    // 現在のウィンドウの「物理解像度」（描画用）
    int   mScreenWidth  { 1280 };
    int   mScreenHeight {  720 };

    SDL_Window* mWindow { nullptr };   // SDLウィンドウ
    SDL_GLContext mGLContext { nullptr }; // GLコンテキスト

    // ウィンドウモード時の「論理ウィンドウサイズ」（復帰用）
    int   mWindowedWidth  { 1600 };
    int   mWindowedHeight {  900 };

    // 設定ファイルで指定された「希望フルスクリーン解像度」
    // （mScreenWidth/Height はリサイズの度に上書きされるため別保持）
    int   mFullscreenWidth  { 0 };
    int   mFullscreenHeight { 0 };
    // true: mFullscreenWidth/Height に最も近いモードへ切り替える（排他フルスクリーン）
    // false: 常にOS/デスクトップ解像度のボーダレスフルスクリーンにする
    // ※ Windowsはこの値に関わらず常にfalse相当として扱われる
    //   （SetFullscreen()内の kAllowExclusiveResolution 参照）
    bool  mFullscreenUseSettingResolution { true };

    bool  mIsActive { false };
    bool  mIsPause  { false };
    Uint64 mTicksCount {};            // 前フレームの時刻（ns 単位）

    // ウィンドウ操作関連ヘルパー
    void HandleWindowResized();
    
    // アスペクト比固定関連
    float mTargetAspect { 16.0f / 9.0f };  // 幅 / 高さ
    bool  mLockAspect { true };            // アスペクトロック有効か
    bool  mIsAdjustingSize { false} ;      // 自前でサイズ変更中か（イベントループ防止）
    int   mFramesUntilResizable { 0 };     // 0 より大きい間はリサイズ不可（起動直後のみ）
    
    //-----------------------------------------
    // サブシステム
    //-----------------------------------------
    std::unique_ptr<class IRenderer>       mRenderer;
    std::unique_ptr<class InputSystem>     mInputSys;
    std::unique_ptr<class PhysWorld>       mPhysWorld;
    std::unique_ptr<class AssetManager>    mAssetManager;
    std::unique_ptr<class SoundMixer>      mSoundMixer;
    std::unique_ptr<class TimeOfDaySystem> mTimeOfDaySys;
    std::unique_ptr<class CameraManager>   mCameraManager;
    // UIScreen のデストラクタから参照されるため、mActors より先に宣言する（後に破棄される）
    std::unique_ptr<class ImGuiSystem>     mImGuiSystem;
    SceneEnvironment* mSceneEnvironment = nullptr; // InitGame 中はエディタが未生成
    std::unique_ptr<class LightingEditor>  mLightingEditor;
    std::unique_ptr<class DebugMonitor>    mDebugMonitor;
    std::unique_ptr<class UIStack>         mUIStack;

    std::unique_ptr<class AssetManager>    mSystemAssetManager; // システム用:非公開
    
    //-----------------------------------------
    // Actor 管理
    //-----------------------------------------
    std::vector<std::unique_ptr<class Actor>> mActors;
    std::vector<std::unique_ptr<class Actor>> mPendingActors;
    bool mIsUpdatingActors { false };
    
    //-----------------------------------------
    // デバッグ情報
    //-----------------------------------------
    DebugStats mDebugStats {};
    bool mEditorWindow { false };
    bool mEnvironmentShortcutConsumed = false;
    bool mDeveloperMode      { false };
    bool mVisibleDebugWire { false };
    
    //-----------------------------------------
    // 設定読み込み
    //-----------------------------------------
    bool LoadSettings(const std::string& defaultPath, const std::string& userPath);
    
    
    //-----------------------------------------
    // 設定読み込み
    //-----------------------------------------
    int mTargetFPS          { 60 };
};

} // namespace toy
