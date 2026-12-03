#pragma once

#include "Flight.h"
#include "ToyGen/ToyGen.h"

namespace vectorwing {

class Game final : public toygen::App
{
protected:
    const char* GetGameWindowTitle() const override { return "Vector Wing"; }
    void InitGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float seconds) override;

private:
    void Refresh();

    Flight mFlight{std::random_device{}()};
    toygen::ObjectVisual mPlayer;
    std::array<toygen::ObjectVisual, Flight::EnemyCount> mEnemies{};
    std::array<toygen::ObjectVisual, Flight::ShotCount> mShots{};
    std::array<toygen::ObjectVisual, 48> mMarkers{};
    std::optional<toygen::OrbitCamera> mCamera;
    std::optional<toygen::HudText> mStatus;
    std::optional<toygen::HudText> mMessage;
    Vector2 mMove = Vector2::Zero;
    float mBank = 0.0f;
    bool mFire = false;
    bool mPaused = false;
};

} // namespace vectorwing
