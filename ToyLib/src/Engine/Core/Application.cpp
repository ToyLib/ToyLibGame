#include "Engine/Runtime/Shortcuts.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/Actor.h"
#include "Render/IRenderer.h"
#include "Render/GL/GLRenderer.h"
#include "Render/VK/VKRenderer.h"
#include "Render/RenderBackendState.h"
#include "Engine/Runtime/InputSystem.h"
#include "Physics/PhysWorld.h"
#include "Asset/AssetManager.h"
#include "Audio/SoundMixer.h"
#include "Engine/Runtime/TimeOfDaySystem.h"
#include "Camera/CameraManager.h"
#include "UI/UIStack.h"
#include "UI/UIScreen.h"
#include "Engine/Developer/DebugMonitor.h"
#include "Engine/Developer/LightingEditor.h"
#include "Engine/Developer/ImGuiSystem.h"
#include "../ImeOverlay.h"
#include "Utils/MathUtil.h"
#include "Engine/Developer/DebugDrawActor.h"
#include "Engine/Developer/DebugDraw.h"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <iostream>
#include <algorithm>
#include <string>

namespace toy {

//=============================================================
// コンストラクタ／デストラクタ
//=============================================================

Application::Application()
    : mIsFullScreen(false)
    , mDeveloperMode(false)
{
    mInputSys      = std::make_unique<InputSystem>();
    mPhysWorld     = std::make_unique<PhysWorld>();
    mAssetManager  = std::make_unique<AssetManager>();
    mSoundMixer    = std::make_unique<SoundMixer>(mAssetManager.get());
    mTimeOfDaySys  = std::make_unique<TimeOfDaySystem>();
    mCameraManager = std::make_unique<CameraManager>();
    mImGuiSystem   = std::make_unique<ImGuiSystem>(*this);
    mUIStack       = std::make_unique<UIStack>();
    
    mSystemAssetManager = std::make_unique<AssetManager>();
    
    
}

Application::~Application()
{
    // 実処理は Shutdown() 側で行う前提
    //Shutdown();
}


//=============================================================
// 初期化／メインループ／終了処理
//=============================================================

bool Application::Initialize()
{
    //SDL_SetHint(SDL_HINT_VIDEO_WAYLAND_ALLOW_LIBDECOR, "0");
    ImeOverlay::SetHint();
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    {
        std::cerr << "[Application] SDL_Init failed: "
                  << SDL_GetError() << std::endl;
        return false;
    }

    if (!TTF_Init())
    {
        std::cerr << "[Application] TTF_Init failed: "
                  << SDL_GetError() << std::endl;
        return false;
    }

    LoadSettings("ToyLib/Settings/Application_Settings.json",
                 "Game/Settings/System/Application_Settings.json");
    if (mScreenWidth  <= 0)
    {
        mScreenWidth  = 1280;
    }
    if (mScreenHeight <= 0)
    {
        mScreenHeight = 720;
    }


    
    // 起動時の論理ウィンドウサイズ
    mWindowedWidth  = mScreenWidth;
    mWindowedHeight = mScreenHeight;

    // DPI スケールを見て実際のウィンドウサイズを決める
    float contentScale = 1.0f;
    if (SDL_DisplayID primary = SDL_GetPrimaryDisplay())
    {
        float s = SDL_GetDisplayContentScale(primary);
        if (s > 0.0f)
        {
            contentScale = s;
        }
    }

    const int windowW = static_cast<int>(mWindowedWidth  * contentScale);
    const int windowH = static_cast<int>(mWindowedHeight * contentScale);

    const auto* gameTitle = GetGameWindowTitle();
    std::string windowTitle = gameTitle ? gameTitle : "ToyLib Game";
    Uint32 windowFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;
    
    if (RenderBackendState::Get().IsVK())
    {
        mRenderer = std::make_unique<VKRenderer>();
        windowFlags = SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE;
        windowTitle += " (Vulkan)";
    }
    else
    {
        mRenderer = std::make_unique<GLRenderer>();
        windowFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;
        windowTitle += " (OpenGL)";

        //-------------------------------------------------------
        // OpenGL コンテキスト属性設定
        //   SDL_WINDOW_OPENGL 指定の SDL_CreateWindow はこの時点の
        //   属性でピクセルフォーマットを確定するため、必ず
        //   SDL_CreateWindow より前に呼ぶ必要がある
        //   (Windows/WGL環境で後段に置くとAMD等のドライバで
        //    コンテキスト生成に失敗/フリーズする)
        //-------------------------------------------------------
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);

        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

        SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);

        SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);
    }

#ifdef __linux__
    // COSMIC は新規のリサイズ可能ウィンドウを画面の一部のサイズまで縮めるため、
    // 固定サイズで作成して後からリサイズ可にする
    // （Plasma では後から切り替えると閉じるボタンが消えるので COSMIC のみ）
    const char* desktop = SDL_getenv("XDG_CURRENT_DESKTOP");
    if (desktop && SDL_strstr(desktop, "COSMIC"))
    {
        windowFlags &= ~static_cast<Uint32>(SDL_WINDOW_RESIZABLE);
        mFramesUntilResizable = 10;
    }
#endif

    mWindow = SDL_CreateWindow(
        windowTitle.c_str(),
        windowW,
        windowH,
        windowFlags
    );
    if (!mWindow)
    {
        std::cerr << "[Application] SDL_CreateWindow failed: "
                  << SDL_GetError() << std::endl;
        return false;
    }
    
    
    SDL_SetWindowPosition(mWindow, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

    std::cerr << "[Application] SDL_CreateWindow OK (backend="
              << (RenderBackendState::Get().IsVK() ? "VK" : "GL") << ")" << std::endl;

    // Renderer 初期化（）
    if (!mRenderer->Initialize(this))
    {
        std::cerr << "[Application] Renderer::Initialize failed." << std::endl;
        return false;
    }

    // 初期のウィンドウ物理解像度を取得し Renderer に通知
    HandleWindowResized();

    
    // 設定値からアスペクト比を決める
    // （実ウィンドウは OS 側で縮められることがあるので基準にしない）
    mTargetAspect = static_cast<float>(mWindowedWidth) / static_cast<float>(mWindowedHeight);
    
    // 入力システム初期化
    mInputSys->Initialize(mWindow);
    mInputSys->LoadButtonConfig("ToyLib/Settings/InputConfig.json",
                                 "Game/Settings/System/InputConfig.json");

    // 初回必要であれば起動時フルスクリーンに切り替え
    if (mIsFullScreen)
    {
        SetFullscreen(mIsFullScreen);
    }

    // システム用アセットマネージャ
    mSystemAssetManager->SetAssetsPath(mSystemAssetPath);
    
    // OpenAL 初期化（デバイス + コンテキスト）
    // ※ InitGame() 内でシーンの InitScene() が同期的に走り、
    //   その中で BGM/SE を再生するケースがあるため、必ず InitGame() より前に済ませる
    mSoundMixer->InitOpenAL();

    LoadData();
    InitGame();

    mIsActive   = true;
    mIsPause    = false;
    mTicksCount = SDL_GetTicksNS(); // ★ NS で統一
    
    if (mDeveloperMode)
    {
        mLightingEditor = std::make_unique<LightingEditor>(*this);
        mLightingEditor->SetEnvironment(mSceneEnvironment);
        mDebugMonitor = std::make_unique<DebugMonitor>(*this);
        CreateActor<toy::DebugDrawActor>();
        DebugDraw::Initialize();

    }
    return true;
}

void Application::RunLoop()
{
    while (mIsActive)
    {
        ProcessInput();
        UpdateFrame();
        mImGuiSystem->Render();
        {
            // 描画時間の計測開始
            Uint64 renderBegin = SDL_GetPerformanceCounter();
            Draw();
            // 計測終了
            Uint64 renderEnd = SDL_GetPerformanceCounter();
            // ns →msに変換（double→float）
            double renderMs = (renderEnd - renderBegin) * 1000.0
            / static_cast<double>(SDL_GetPerformanceFrequency());

            // ★Draw()の中にはGPU/Vsync待ち(fence待ち/画像取得/Presentやスワップ)
            //   が含まれており、これをRenderTimeMsに混ぜると実際の描画コストが
            //   見えなくなるため、レンダラー側で計測した待ち時間を差し引く。
            float waitMs = mRenderer ? mRenderer->GetFrameWaitTimeMs() : 0.0f;

            mDebugStats.RenderTimeMs = static_cast<float>(renderMs) - waitMs;
        }

        // ウィンドウが画面に出てからリサイズ可にする
        if (mFramesUntilResizable > 0 && --mFramesUntilResizable == 0)
        {
            SDL_SetWindowResizable(mWindow, true);
        }
    }
}

void Application::Draw()
{
    mRenderer->Draw(mImGuiSystem.get());
}

void Application::SetSceneEnvironment(SceneEnvironment* env)
{
    mSceneEnvironment = env;
    if (mLightingEditor) mLightingEditor->SetEnvironment(env);
}

void Application::Shutdown()
{
    if (mRenderer)
    {
        mRenderer->WaitIdle();
    }
    
    ShutdownGame();
    mLightingEditor.reset();
    mDebugMonitor.reset();
    mImGuiSystem->Shutdown();
    UnloadData();
    DebugDraw::Shutdown();

    mInputSys->Shutdown();
    mSoundMixer->ShutdownOpenAL();
    mRenderer->Shutdown();
    mRenderer.reset();

    // GL Context 破棄
    if (mGLContext)
    {
        SDL_GL_DestroyContext(mGLContext);
        mGLContext = nullptr;
    }

    if (mWindow)
    {
        SDL_DestroyWindow(mWindow);
        mWindow = nullptr;
    }
    
    TTF_Quit();
    SDL_Quit();
}


//=============================================================
// 入力処理
//=============================================================

void Application::ProcessInput()
{
    mImGuiSystem->PrepareInput();
    mInputSys->PrepareForUpdate();
    
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (IsQuitShortcut(event))
        {
            mIsActive = false;
            continue;
        }

        if (mImGuiSystem->ProcessEvent(event)) continue;
        mInputSys->ProcessEvent(event);
        switch (event.type)
        {
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                if (event.window.windowID == SDL_GetWindowID(mWindow)) mIsActive = false;
                break;
            case SDL_EVENT_QUIT:
                mIsActive = false;
                break;
            case SDL_EVENT_KEY_DOWN:
            {
                const SDL_KeyboardEvent& key = event.key;
                
                if ((key.scancode == SDL_SCANCODE_RETURN ||
                     key.scancode == SDL_SCANCODE_KP_ENTER) &&
                    (key.mod & SDL_KMOD_ALT) != 0)
                {
                    ToggleFullscreen();
                }
                break;
                
            }
            // -------------------------
            // ピクセルサイズ変更（HiDPI, モニタ移動など）
            // → Renderer に通知だけ
            // -------------------------
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                if (event.window.windowID == SDL_GetWindowID(mWindow))
                {
                    HandleWindowResized();
                }
                break;

            // -------------------------
            // 論理ウィンドウサイズ変更（ユーザーがリサイズした）
            // → アスペクト比を矯正
            // -------------------------
            case SDL_EVENT_WINDOW_RESIZED:
            {
                if (!mWindow)
                {
                    break;
                }
                if (event.window.windowID != SDL_GetWindowID(mWindow))
                {
                    break;
                }
                if (!mLockAspect)
                {
                    break;
                }
                if (mIsFullScreen)
                {
                    break; // 全画面時は OS 任せ
                }
                
                int w = event.window.data1;
                int h = event.window.data2;
                if (w <= 0 || h <= 0)
                {
                    break;
                }
                // 自分が SetWindowSize したときに来るイベントはスキップ
                if (mIsAdjustingSize)
                {
                    // 実際のピクセルサイズに合わせて Renderer を更新
                    HandleWindowResized();
                    mIsAdjustingSize = false;
                    break;
                }

                float aspect = static_cast<float>(w) / static_cast<float>(h);

                int newW = w;
                int newH = h;

                if (aspect > mTargetAspect)
                {
                    // 横長すぎ → 高さ優先で幅を調整
                    newH = h;
                    newW = static_cast<int>(newH * mTargetAspect + 0.5f);
                }
                else if (aspect < mTargetAspect)
                {
                    // 縦長すぎ → 幅優先で高さを調整
                    newW = w;
                    newH = static_cast<int>(newW / mTargetAspect + 0.5f);
                }

                // 既に目標アスペクトならそのまま反映
                if (newW == w && newH == h)
                {
                    HandleWindowResized();
                }
                else
                {
                    mIsAdjustingSize = true;
                    SDL_SetWindowSize(mWindow, newW, newH);
                    // 実際の Renderer 更新は、後で来る RESIZED/PIXEL_SIZE_CHANGED で HandleWindowResized() が呼ばれる
                }
                break;
            }
                
            default:

                break;
        }
    }
    
    mInputSys->Update(mImGuiSystem->HasEditorWindow() && SDL_GetKeyboardFocus() != mWindow);
    const InputState& state = mInputSys->GetState();
    
    mEnvironmentShortcutConsumed = false;

    if (state.Keyboard.GetKeyState(SDL_SCANCODE_P) == EHeld)
    {
        mIsPause = true;
    }
    else
    {
        mIsPause = false;
    }
    
    // UI（UIStack）→ 通常 Actor → ゲーム側フック の順
    // Modal な UI が開いていれば、通常 Actor には入力を流さない
    const bool uiCaptured = mUIStack->ProcessInput(state);
    // モーダル画面の表示中もデバッグキーを受け付ける。
    if (mDebugMonitor) mDebugMonitor->ProcessInput(state);
    for (auto& actor : mActors)
    {
        // UIScreen は UIStack 経由でのみ入力を受け取る
        if (dynamic_cast<UIScreen*>(actor.get()))
        {
            continue;
        }
        if (uiCaptured && !actor->GetAlwaysReceiveInput())
        {
            continue;
        }
        actor->ProcessInput(state);
    }
    
    // ゲーム側は GetUIStack()->IsInputCaptured() でゲームプレイ入力を止める
    ProcessInput(state);

    if (!mEnvironmentShortcutConsumed && mLightingEditor && UsesEnvironmentShortcut() &&
        state.Keyboard.GetKeyState(SDL_SCANCODE_F9) == EPressed)
        mLightingEditor->SetEnabled(!mLightingEditor->IsEnabled());
}


//=============================================================
// Actor 管理
//=============================================================

void Application::AddActor(std::unique_ptr<Actor> actor)
{
    if (mIsUpdatingActors)
    {
        mPendingActors.emplace_back(std::move(actor));
    }
    else
    {
        mActors.emplace_back(std::move(actor));
    }
}

void Application::DestroyActor(Actor* actor)
{
    if (actor)
    {
        actor->SetState(Actor::State::Dead);
    }
}


//=============================================================
// データロード／解放
//=============================================================

void Application::UnloadData()
{
    if (mAssetManager)
    {
        mAssetManager->UnloadData();
        mAssetManager.reset();
    }
    if (mSystemAssetManager)
    {
        mSystemAssetManager->UnloadData();
        mSystemAssetManager.reset();
    }
    mActors.clear();
    if (mRenderer)
    {
        mRenderer->UnloadData();
    }

}

void Application::LoadData()
{
    // 必要なら派生クラスで override
}


//=============================================================
// ゲームメインルーチン（1フレーム更新）
//=============================================================
void Application::UpdateFrame()
{

    Uint64 now = SDL_GetTicksNS();

    //==========================================================
    // FPS Limit
    //  mTargetFPS == 0 : Unlimited
    //==========================================================
    if (mTargetFPS > 0)
    {
        const Uint64 frameDurationNS =
            1'000'000'000ULL / static_cast<Uint64>(mTargetFPS);

        const Uint64 elapsedNS = now - mTicksCount;

        if (elapsedNS < frameDurationNS)
        {
            SDL_DelayPrecise(frameDurationNS - elapsedNS);
            now = SDL_GetTicksNS();
        }
    }

    const float frameSeconds =
        static_cast<float>(now - mTicksCount) / 1'000'000'000.0f;

    // 統計には実測時間を使い、ゲーム更新だけに上限を設ける。
    float deltaTime = frameSeconds;
    if (deltaTime > 0.025f)
    {
        deltaTime = 0.025f;
    }

    mTicksCount = now;
    
    
    if (mIsPause)
    {
        return;
    }

    const double perfFreq = static_cast<double>(SDL_GetPerformanceFrequency());

    auto ToMs = [perfFreq](Uint64 begin, Uint64 end) -> float
    {
        return static_cast<float>((end - begin) * 1000.0 / perfFreq);
    };

    Uint64 updateBegin = SDL_GetPerformanceCounter();

    // UI（PausesGame な UIScreen）によるゲームの一時停止
    //  - 止める：TimeOfDay / 物理 / 通常 Actor（Scene の Update は GameFlow 側で止める）
    //  - 動かす：UIScreen / SetUpdateWhilePaused の Actor / UpdateGame フック / サウンド
    const bool uiPaused = mUIStack->IsGamePaused();

    //==========================================================
    // TimeOfDay
    //==========================================================
    Uint64 todBegin = SDL_GetPerformanceCounter();
    if (!uiPaused)
    {
        mTimeOfDaySys->Update(deltaTime);
    }
    Uint64 todEnd = SDL_GetPerformanceCounter();
    mDebugStats.TimeOfDayTimeMs = ToMs(todBegin, todEnd);

    //==========================================================
    // Game固有更新
    //==========================================================
    Uint64 gameBegin = SDL_GetPerformanceCounter();
    UpdateGame(deltaTime);
    Uint64 gameEnd = SDL_GetPerformanceCounter();
    mDebugStats.UpdateGameTimeMs = ToMs(gameBegin, gameEnd);

    //==========================================================
    // Physics
    //==========================================================
    Uint64 physBegin = SDL_GetPerformanceCounter();
    if (!uiPaused)
    {
        mPhysWorld->Test();
    }
    Uint64 physEnd = SDL_GetPerformanceCounter();
    mDebugStats.PhysicsTimeMs = ToMs(physBegin, physEnd);

    //==========================================================
    // Actor Update
    //==========================================================
    Uint64 actorBegin = SDL_GetPerformanceCounter();

    mIsUpdatingActors = true;
    for (auto& a : mActors)
    {
        if (uiPaused && !a->GetUpdateWhilePaused() && !dynamic_cast<UIScreen*>(a.get()))
        {
            continue;
        }
        a->Update(deltaTime);
    }
    mIsUpdatingActors = false;

    Uint64 actorEnd = SDL_GetPerformanceCounter();
    mDebugStats.ActorUpdateTimeMs = ToMs(actorBegin, actorEnd);

    //==========================================================
    // Actor finalize
    //  - PendingActors 反映
    //  - Dead Actor 削除
    //==========================================================
    Uint64 finalizeBegin = SDL_GetPerformanceCounter();

    for (auto& p : mPendingActors)
    {
        p->ComputeWorldTransform();
        mActors.emplace_back(std::move(p));
    }
    mPendingActors.clear();

    mActors.erase(
        std::remove_if(
            mActors.begin(),
            mActors.end(),
            [](const std::unique_ptr<Actor>& actor)
            {
                return actor->GetState() == Actor::State::Dead;
            }
        ),
        mActors.end()
    );

    Uint64 finalizeEnd = SDL_GetPerformanceCounter();
    mDebugStats.ActorFinalizeTimeMs = ToMs(finalizeBegin, finalizeEnd);

    //==========================================================
    // Sound
    //==========================================================
    Uint64 soundBegin = SDL_GetPerformanceCounter();

    if (mSoundMixer)
    {
        Matrix4 inv = GetRenderer()->GetInvViewMatrix();
        mSoundMixer->Update(deltaTime, inv);
    }

    Uint64 soundEnd = SDL_GetPerformanceCounter();
    mDebugStats.SoundTimeMs = ToMs(soundBegin, soundEnd);

    //==========================================================
    // DebugStats 集計
    //==========================================================
    Uint64 statsBegin = SDL_GetPerformanceCounter();

    auto& stats = mDebugStats;
    stats.DeltaTimeMs      = frameSeconds * 1000.0f;
    stats.FPS              = frameSeconds > 0.0f ? 1.0f / frameSeconds : 0.0f;

    stats.ActorCount       = static_cast<int>(mActors.size());
    stats.ColliderCount    = mPhysWorld ? static_cast<int>(mPhysWorld->GetColliderCount()) : 0;
    stats.DrawCallCount    = mRenderer  ? mRenderer->GetDrawCallCount() : 0;
    stats.OffDrawCallCount = mRenderer  ? mRenderer->GetRTTDrawCallCount() : 0;
    stats.ScreenW          = mScreenWidth;
    stats.ScreenH          = mScreenHeight;

    Uint64 statsEnd = SDL_GetPerformanceCounter();
    mDebugStats.DebugStatsTimeMs = ToMs(statsBegin, statsEnd);

    Uint64 updateEnd = SDL_GetPerformanceCounter();
    mDebugStats.UpdateTotalTimeMs = ToMs(updateBegin, updateEnd);

    // 当フレームの集計が完了してから、UI ポーズ中も履歴を更新する。
    if (mDebugMonitor) mDebugMonitor->Update();
}


//=============================================================
// アセットディレクトリの設定
//=============================================================

void Application::InitAssetManager(const std::string& path)
{
    mAssetManager->SetAssetsPath(path);
}


//=============================================================
// スクリーン操作関連
//=============================================================

void Application::HandleWindowResized()
{
    if (!mWindow)
    {
        return;
    }
    int pixelW = 0;
    int pixelH = 0;
    SDL_GetWindowSizeInPixels(mWindow, &pixelW, &pixelH);

    mScreenWidth  = pixelW;
    mScreenHeight = pixelH;

    if (mRenderer)
    {
        mRenderer->OnWindowResized(pixelW, pixelH);
    }

    // UI ルート矩形が変わるので、アンカー配置を解決し直す
    for (auto* list : { &mActors, &mPendingActors })
    {
        for (auto& actor : *list)
        {
            if (auto* screen = dynamic_cast<UIScreen*>(actor.get()))
            {
                screen->ApplyLayout();
            }
        }
    }
    std::cerr << "[Application] Window Resiezed : Width = " << mScreenWidth << " : Height = " << mScreenHeight << std::endl;
    
}

void Application::SetFullscreen(bool enable)
{
    if (!mWindow)
        return;

    const bool isNowFullscreen =
        (SDL_GetWindowFlags(mWindow) & SDL_WINDOW_FULLSCREEN) != 0;

    if (isNowFullscreen == enable)
    {
        mIsFullScreen = enable; // 状態同期だけ
        return;
    }

    if (enable)
    {
        int w = 0, h = 0;
        SDL_GetWindowSize(mWindow, &w, &h);
        mWindowedWidth  = w;
        mWindowedHeight = h;

        // mFullscreenUseSettingResolution が false の場合は
        // 常に OS/デスクトップ解像度のボーダレスフルスクリーンにする。
        // true の場合は設定ファイルの解像度に最も近いディスプレイモードを試し、
        // 見つからない/変更できない環境（Waylandなど）では
        // nullptr 指定＝ボーダレスフルスクリーンにフォールバックする。
        //
        // Windowsは排他フルスクリーン解除時にOS側の解像度復元が
        // 正しく行われないことがある（SDL3側の既知の不安定挙動）ため、
        // 設定値に関わらず常にボーダレスフルスクリーンを使う。
#ifdef _WIN32
        constexpr bool kAllowExclusiveResolution = false;
#else
        constexpr bool kAllowExclusiveResolution = true;
#endif
        SDL_DisplayMode closest{};
        const SDL_DisplayID displayId = SDL_GetDisplayForWindow(mWindow);
        const bool foundMode =
            kAllowExclusiveResolution &&
            mFullscreenUseSettingResolution &&
            (displayId != 0) &&
            (mFullscreenWidth  > 0) &&
            (mFullscreenHeight > 0) &&
            SDL_GetClosestFullscreenDisplayMode(
                displayId, mFullscreenWidth, mFullscreenHeight,
                0.0f, false, &closest);

        if (!foundMode || !SDL_SetWindowFullscreenMode(mWindow, &closest))
        {
            SDL_SetWindowFullscreenMode(mWindow, nullptr);
        }
    }

    if (!SDL_SetWindowFullscreen(mWindow, enable))
    {
        std::cerr << "[Application] SDL_SetWindowFullscreen failed: "
                  << SDL_GetError() << std::endl;
        return;
    }

    // SDL_SetWindowFullscreen()はプラットフォームによって非同期のため、
    // 実際に遷移が完了するまでブロックして待つ
    // （待たずに進めると遷移前の情報を基にサイズ/位置を決めてしまう）
    SDL_SyncWindow(mWindow);

    mIsFullScreen = enable;

    if (!enable)
    {
        // 全画面用に固定していた解像度モード指定を解除しておく
        SDL_SetWindowFullscreenMode(mWindow, nullptr);

        if (mWindowedWidth > 0 && mWindowedHeight > 0)
        {
            // ここで発生する SDL_EVENT_WINDOW_RESIZED は自前の変更なので
            // アスペクト補正ロジックを再度走らせないようフラグを立てる
            mIsAdjustingSize = true;
            SDL_SetWindowSize(mWindow, mWindowedWidth, mWindowedHeight);
            SDL_SetWindowPosition(mWindow,
                SDL_WINDOWPOS_CENTERED,
                SDL_WINDOWPOS_CENTERED);
            // サイズ/位置変更の反映も待ってから最終状態を取得する
            SDL_SyncWindow(mWindow);
        }
    }

    HandleWindowResized();
}

void Application::ToggleFullscreen()
{
    SetFullscreen(!mIsFullScreen);
}

} // namespace toy
