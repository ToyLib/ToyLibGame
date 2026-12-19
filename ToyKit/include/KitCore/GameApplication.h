#pragma once

#include "Engine/Core/Application.h"
#include "KitCore/GameFlow.h"

namespace toy::kit {

// Game/<project> の Assets と Studio を使用するシーンベースのゲーム。
class GameApplication : public toy::Application
{
protected:
    explicit GameApplication(const std::string& project, std::string title = {});

    // エンジン初期化後にシーンとメニューを登録し、最初のシーンの登録 ID を返す。
    // Studio/GameFlow.json があればそちらを優先。空文字を返すとファイル必須。
    // 例：flow.RegisterScene<RunScene>(); で登録し、RunScene::SceneID を返す。
    // 初期シーンを生成できない場合は InitGame が std::runtime_error を送出する。
    virtual std::string ConfigureGame(GameFlow& flow) = 0;

    const char* GetGameWindowTitle() const override { return mTitle.c_str(); }
    void InitGame() final;
    void ProcessInput(const InputState& input) final;
    void ProcessCapturedInput(const InputState& input) final { mFlow.ProcessInput(input); }
    void UpdateGame(float dt) final;
    void ShutdownGame() final;

private:
    std::string mTitle;
    GameFlow mFlow;
};

} // namespace toy::kit
