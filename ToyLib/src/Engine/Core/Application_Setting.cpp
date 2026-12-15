#include "Engine/Core/Application.h"
#include "Engine/Core/ApplicationSettings.h"
#include "Utils/JsonHelper.h"
#include "Render/RenderBackendState.h"
#include "Audio/SoundMixer.h"
#include <iostream>

namespace toy {

//=============================================================
// Application::LoadSettings
//   - デフォルトのウィンドウサイズ
//=============================================================
bool Application::LoadSettings(const std::string& defaultPath, const std::string& userPath)
{
    //---------------------------------------------------------
    // デフォルト設定を読み込み、実行環境ごとの設定ファイル(userPath)で上書き。
    // userPath が無ければデフォルト値で新規生成する。
    //---------------------------------------------------------
    nlohmann::json data;
    // 既定設定とユーザー設定の両方で旧キーを移行し、形式の違いが上書き順に影響しないようにする。
    if (!JsonHelper::LoadWithUserOverride(defaultPath, userPath, data, true, NormalizeApplicationSettings))
    {
        std::cerr << "Failed to open Application settings file: "
                  << defaultPath.c_str() << std::endl;
        return false;
    }

    //---------------------------------------------------------
    // アセットパス
    //   "asset_path": "ToyLib/Assets/"
    //---------------------------------------------------------
    JsonHelper::GetString(data, "asset_path", mSystemAssetPath);
    
    //---------------------------------------------------------
    // アセットパス
    //   "renderer_backend": "GL" "VK"
    //---------------------------------------------------------
    if (RenderBackendState::Get().Type() == RenderBackendType::Unknown)
    {
        std::string backend;
        JsonHelper::GetString(data, "renderer_backend", backend);
        RenderBackendState::Get().Set(ParseRenderBackend(backend));
    }

    //---------------------------------------------------------
    // ウィンドウサイズ、
    //   "screen": {
    //       "screen_width":    1280
    //       "screen_height":  768
    //  }
    //---------------------------------------------------------
    if (data.contains("screen"))
    {
        JsonHelper::GetInt(data["screen"], "screen_width",  mScreenWidth);
        JsonHelper::GetInt(data["screen"], "screen_height", mScreenHeight);
        JsonHelper::GetBool(data["screen"], "fullscreen", mIsFullScreen);
        JsonHelper::GetBool(data["screen"], "fullscreen_use_setting_resolution",
                             mFullscreenUseSettingResolution);

        // フルスクリーン時に狙う解像度も同じ設定値を使う
        mFullscreenWidth  = mScreenWidth;
        mFullscreenHeight = mScreenHeight;
    }
    
    //---------------------------------------------------------
    // ターゲットFPS
    //   "target_fps": 60 (0=Unlimited)
    //---------------------------------------------------------
    JsonHelper::GetInt(data, "target_fps", mTargetFPS);

    //---------------------------------------------------------
    // サウンド
    //   "sound": {
    //       "master_volume": 1.0,
    //       "bgm_volume": 1.0
    //   }
    //---------------------------------------------------------
    if (data.contains("sound"))
    {
        float masterVolume = mSoundMixer->GetMasterVolume();
        JsonHelper::GetFloat(data["sound"], "master_volume", masterVolume);
        mSoundMixer->SetMasterVolume(masterVolume);

        float bgmVolume = mSoundMixer->GetBgmVolume();
        JsonHelper::GetFloat(data["sound"], "bgm_volume", bgmVolume);
        mSoundMixer->SetBgmVolume(bgmVolume);
    }

    //---------------------------------------------------------
    // Developer Mode
    //   developerMode.editorWindow は未指定なら従来のゲーム画面内表示。
    //---------------------------------------------------------
    JsonHelper::GetBool(data["developerMode"], "enabled", mDeveloperMode);
    JsonHelper::GetBool(data["developerMode"], "editorWindow", mEditorWindow);

    
    std::cerr << "Loaded Application settings from "
              << defaultPath.c_str() << " (override: " << userPath.c_str() << ")" << std::endl;
    return true;
}

} // namespace toy
