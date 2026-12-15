#pragma once

#include "KitCharacter/CharacterFactory.h"
#include <vector>

namespace character_designer {

enum class PlayerTestMode { Free, Dummy, Enemy };

class PlayerTest
{
public:
    PlayerTest(toy::Application& app, const toy::kit::character::Character& player,
               PlayerTestMode mode, const toy::kit::character::Character& target);
    ~PlayerTest();
    void ProcessInput(const toy::InputState& input) { mPlayer->ProcessInput(input); }
    void Update(float dt);
    void DrawStatus();
    toy::kit::Humanoid& Body() const { return mPlayer->GetBody(); }

private:
    toy::CameraManager& mCameras;
    toy::CameraComponent* mPrevious;
    std::unique_ptr<toy::kit::Agent<toy::kit::Humanoid>> mPlayer;
    std::vector<std::unique_ptr<toy::kit::Humanoid>> mDummies;
    std::unique_ptr<toy::kit::Agent<toy::kit::Humanoid>> mEnemy;
    int mHits = 0;
};

} // namespace character_designer
