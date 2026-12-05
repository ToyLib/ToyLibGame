#include "TestRPG.h"
#include "Engine/Core/ApplicationEntry.h"
#include "ToyLib.h"
#include "Scenes/OutdoorScene.h"

namespace testrpg {

TestRPG::TestRPG()
    : toy::Application()
{
    GetAssetManager()->SetAssetsPath("Game/TestRPG/Assets/");
}


void TestRPG::InitGame()
{
    mGameFlow = std::make_unique<toy::kit::GameFlow>(this);
    mGameFlow->SetInitialScene(std::make_unique<OutdoorScene>());
}

void TestRPG::ProcessInput(const toy::InputState& input)
{
    if (mGameFlow)
    {
        mGameFlow->ProcessInput(input);
    }
}

void TestRPG::UpdateGame(float deltaTime)
{
    if (mGameFlow)
    {
        mGameFlow->Update(deltaTime);
    }
}

void TestRPG::ShutdownGame()
{
    if (mGameFlow)
    {
        mGameFlow->Shutdown();
        mGameFlow.reset();
    }
}

} // namespace testrpg
