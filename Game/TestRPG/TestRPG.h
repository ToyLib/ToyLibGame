#pragma once
#include "Engine/Core/Application.h"
#include "KitCore/GameFlow.h"

namespace testrpg {

//=============================================================================
// TestRPG
//  TestRPG ゲームアプリ。OniTaiji の GameApp と同じ GameFlow 方式を採用。
//  シーン管理は GameFlow → OutdoorScene (IScene) に委譲。
//=============================================================================

class TestRPG : public toy::Application
{
public:
    TestRPG();
protected:
    const char* GetGameWindowTitle() const override { return "TestRPG"; }
    void InitGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float deltaTime) override;
    void ShutdownGame() override;
private:
    std::unique_ptr<toy::kit::GameFlow> mGameFlow;
};

} // namespace testrpg
